#include "MidiMapper.h"

namespace diligence
{

MidiMapper::MidiMapper (ParameterStore& s) : store (s) {}

void MidiMapper::startLearning (const juce::String& paramId) { const juce::ScopedLock sl (lock); learningParamId = paramId; }
void MidiMapper::cancelLearning()                            { const juce::ScopedLock sl (lock); learningParamId.clear(); }
bool MidiMapper::isLearning() const                          { const juce::ScopedLock sl (lock); return learningParamId.isNotEmpty(); }
juce::String MidiMapper::getLearningParamId() const          { const juce::ScopedLock sl (lock); return learningParamId; }
juce::String MidiMapper::getLastMessageDescription() const   { const juce::ScopedLock sl (lock); return lastMessage; }

void MidiMapper::addMapping (const Mapping& m)
{
    const juce::ScopedLock sl (lock);
    // un contrôle physique ne pilote qu'un seul paramètre : on remplace l'ancien lien
    for (int i = mappings.size(); --i >= 0;)
        if (mappings[i].type == m.type && mappings[i].channel == m.channel && mappings[i].number == m.number)
            mappings.remove (i);
    mappings.add (m);
}

void MidiMapper::removeMappingsFor (const juce::String& paramId)
{
    const juce::ScopedLock sl (lock);
    for (int i = mappings.size(); --i >= 0;)
        if (mappings[i].paramId == paramId)
            mappings.remove (i);
}

void MidiMapper::clearMappings()                         { const juce::ScopedLock sl (lock); mappings.clear(); }
juce::Array<MidiMapper::Mapping> MidiMapper::getMappings() const { const juce::ScopedLock sl (lock); return mappings; }

juce::String MidiMapper::describe (const Mapping& m)
{
    juce::String s;
    switch (m.type)
    {
        case MessageType::CC:        s = "CC " + juce::String (m.number); break;
        case MessageType::Note:      s = "Note " + juce::MidiMessage::getMidiNoteName (m.number, true, true, 3); break;
        case MessageType::PitchBend: s = "Pitch Bend"; break;
    }
    s << " (canal " << (m.channel == 0 ? juce::String ("tous") : juce::String (m.channel)) << ")";
    return s;
}

juce::String MidiMapper::describeMappingFor (const juce::String& paramId) const
{
    const juce::ScopedLock sl (lock);
    juce::StringArray parts;
    for (auto& m : mappings)
        if (m.paramId == paramId)
            parts.add (describe (m));
    return parts.joinIntoString (", ");
}

bool MidiMapper::matches (const Mapping& m, MessageType type, int channel, int number)
{
    return m.type == type
        && (m.channel == 0 || m.channel == channel)
        && (type == MessageType::PitchBend || m.number == number);
}

void MidiMapper::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    handleMessage (message);
}

void MidiMapper::handleMessage (const juce::MidiMessage& msg)
{
    MessageType type;
    int number = 0, value = 0;
    bool isPress = false, is14bit = false;

    if (msg.isController())         { type = MessageType::CC; number = msg.getControllerNumber(); value = msg.getControllerValue(); isPress = value >= 64; }
    else if (msg.isNoteOn())        { type = MessageType::Note; number = msg.getNoteNumber(); value = msg.getVelocity(); isPress = true; }
    else if (msg.isNoteOff())       { type = MessageType::Note; number = msg.getNoteNumber(); value = 0; isPress = false; }
    else if (msg.isPitchWheel())    { type = MessageType::PitchBend; value = msg.getPitchWheelValue(); is14bit = true; }
    else return;

    const int channel = msg.getChannel();

    juce::Array<Mapping> toApply;
    {
        const juce::ScopedLock sl (lock);
        lastMessage = msg.getDescription();

        if (learningParamId.isNotEmpty())
        {
            // Pour un Note Off pendant l'apprentissage, on attend le Note On.
            if (type == MessageType::Note && ! isPress)
                return;

            Mapping m;
            m.type = type;
            m.channel = channel;
            m.number = number;
            m.paramId = learningParamId;

            if (auto* p = store.find (learningParamId); p != nullptr && p->kind == ParamKind::Toggle)
                m.mode = Mode::Toggle;

            learningParamId.clear();

            for (int i = mappings.size(); --i >= 0;)
                if (mappings[i].type == m.type && mappings[i].channel == m.channel && mappings[i].number == m.number)
                    mappings.remove (i);
            mappings.add (m);

            if (onLearned)
                juce::MessageManager::callAsync ([this, m] { if (onLearned) onLearned (m); });
            return;
        }

        for (auto& m : mappings)
            if (matches (m, type, channel, number))
                toApply.add (m);
    }

    for (auto& m : toApply)
        if (auto* p = store.find (m.paramId))
            apply (m, *p, value, isPress, is14bit);
}

void MidiMapper::apply (const Mapping& m, Parameter& p, int value, bool isPress, bool is14bit)
{
    const float maxValue = is14bit ? 16383.0f : 127.0f;
    const float span = m.maxNorm - m.minNorm;

    switch (m.mode)
    {
        case Mode::Absolute:
            if (p.kind == ParamKind::Toggle)
                p.set (isPress ? 1.0f : 0.0f);
            else
                p.setNormalised (m.minNorm + span * ((float) value / maxValue));
            break;

        case Mode::RelativeTwosComp:
        case Mode::RelativeOffset64:
        {
            int delta = 0;
            if (m.mode == Mode::RelativeTwosComp) delta = value < 64 ? value : value - 128;
            else                                  delta = value - 64;

            const float step = 1.0f / 200.0f;   // ~200 crans pour parcourir la course
            const float n = juce::jlimit (m.minNorm, m.maxNorm, p.getNormalised() + (float) delta * step);
            p.setNormalised (n);
            break;
        }

        case Mode::Toggle:
            if (isPress)
                p.toggle();
            break;

        case Mode::Momentary:
            p.set (isPress ? 1.0f : 0.0f);
            break;
    }
}

//==============================================================================
juce::var MidiMapper::toVar() const
{
    const juce::ScopedLock sl (lock);
    juce::Array<juce::var> list;
    for (auto& m : mappings)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("type", (int) m.type);
        o->setProperty ("channel", m.channel);
        o->setProperty ("number", m.number);
        o->setProperty ("param", m.paramId);
        o->setProperty ("mode", (int) m.mode);
        o->setProperty ("min", m.minNorm);
        o->setProperty ("max", m.maxNorm);
        list.add (juce::var (o));
    }
    return list;
}

void MidiMapper::fromVar (const juce::var& v)
{
    if (! v.isArray())
        return;

    const juce::ScopedLock sl (lock);
    mappings.clear();
    for (auto& item : *v.getArray())
    {
        Mapping m;
        m.type = (MessageType) (int) item["type"];
        m.channel = item["channel"];
        m.number = item["number"];
        m.paramId = item["param"].toString();
        m.mode = (Mode) (int) item["mode"];
        m.minNorm = item.hasProperty ("min") ? (float) item["min"] : 0.0f;
        m.maxNorm = item.hasProperty ("max") ? (float) item["max"] : 1.0f;
        if (store.find (m.paramId) != nullptr)
            mappings.add (m);
    }
}

} // namespace diligence
