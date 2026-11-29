#pragma once

#include "Text.h"
#include <atomic>
#include <memory>
#include <vector>
#include <unordered_map>

namespace diligence
{

/** Type de paramètre : détermine l'affichage et le comportement MIDI. */
enum class ParamKind
{
    Continuous, // fader, gain, fréquence…
    Toggle      // mute, solo, phase, on/off
};

/**
    Un paramètre automatisable (UI, MIDI, session).

    La valeur est stockée dans un std::atomic<float> : le thread audio la lit,
    l'UI et le thread MIDI l'écrivent, sans verrou.
*/
class Parameter
{
public:
    Parameter (juce::String idIn, juce::String nameIn, juce::NormalisableRange<float> rangeIn,
               float defaultValueIn, ParamKind kindIn, juce::String unitIn = {})
        : id (std::move (idIn)), name (std::move (nameIn)), unit (std::move (unitIn)),
          range (rangeIn), defaultValue (defaultValueIn), kind (kindIn), value (defaultValueIn)
    {
    }

    const juce::String id;
    const juce::String name;
    const juce::String unit;
    const juce::NormalisableRange<float> range;
    const float defaultValue;
    const ParamKind kind;

    float get() const noexcept                { return value.load (std::memory_order_relaxed); }
    bool  isOn() const noexcept               { return get() >= 0.5f; }
    void  set (float v) noexcept              { value.store (range.snapToLegalValue (v), std::memory_order_relaxed); }
    float getNormalised() const noexcept      { return range.convertTo0to1 (get()); }
    void  setNormalised (float n) noexcept    { set (range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))); }
    void  toggle() noexcept                   { set (isOn() ? 0.0f : 1.0f); }
    void  reset() noexcept                    { set (defaultValue); }

    juce::String getDisplayText() const
    {
        if (kind == ParamKind::Toggle)
            return isOn() ? "On" : "Off";

        const auto v = get();
        if (unit == "dB" && v <= range.start + 0.001f && range.start <= -90.0f)
            return "-inf dB";

        const int decimals = std::abs (v) >= 100.0f ? 0 : (std::abs (v) >= 10.0f ? 1 : 2);
        return juce::String (v, decimals) + (unit.isNotEmpty() ? " " + unit : juce::String());
    }

private:
    std::atomic<float> value;

    JUCE_DECLARE_NON_COPYABLE (Parameter)
};

/**
    Registre de tous les paramètres de l'application.
    Créé une fois au démarrage (pas d'ajout pendant que l'audio tourne).
*/
class ParameterStore
{
public:
    Parameter& add (juce::String id, juce::String name, juce::NormalisableRange<float> range,
                    float def, ParamKind kind, juce::String unit = {})
    {
        jassert (byId.find (id) == byId.end());
        params.push_back (std::make_unique<Parameter> (id, std::move (name), range, def, kind, std::move (unit)));
        auto* p = params.back().get();
        byId[id] = p;
        return *p;
    }

    Parameter* find (const juce::String& id) const
    {
        auto it = byId.find (id);
        return it != byId.end() ? it->second : nullptr;
    }

    Parameter& get (const juce::String& id) const
    {
        auto* p = find (id);
        jassert (p != nullptr);
        return *p;
    }

    const std::vector<std::unique_ptr<Parameter>>& all() const noexcept { return params; }

    juce::var toVar() const
    {
        auto* obj = new juce::DynamicObject();
        for (auto& p : params)
            obj->setProperty (p->id, p->get());
        return juce::var (obj);
    }

    void fromVar (const juce::var& v)
    {
        if (auto* obj = v.getDynamicObject())
            for (auto& prop : obj->getProperties())
                if (auto* p = find (prop.name.toString()))
                    p->set ((float) prop.value);
    }

private:
    struct StringHash { size_t operator() (const juce::String& s) const noexcept { return (size_t) s.hash(); } };

    std::vector<std::unique_ptr<Parameter>> params;
    std::unordered_map<juce::String, Parameter*, StringHash> byId;
};

/** Plage logarithmique pratique pour les fréquences / temps. */
inline juce::NormalisableRange<float> logRange (float minV, float maxV)
{
    juce::NormalisableRange<float> r (minV, maxV);
    r.setSkewForCentre (std::sqrt (minV * maxV));
    return r;
}

/** Plage de fader : -96 dB (= -inf) à +6 dB, courbe proche d'une console. */
inline juce::NormalisableRange<float> faderRange()
{
    juce::NormalisableRange<float> r (-96.0f, 6.0f, 0.1f);
    r.setSkewForCentre (-18.0f);
    return r;
}

inline juce::NormalisableRange<float> toggleRange() { return { 0.0f, 1.0f, 1.0f }; }

} // namespace diligence
