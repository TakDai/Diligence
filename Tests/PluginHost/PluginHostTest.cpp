// Test de l'hébergement VST3 : recherche, chargement, traitement mono / stéréo, sauvegarde de l'état.
// Usage : DiligencePluginHostTest <dossier contenant DiligenceTestGain.vst3>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../Source/Dsp/PluginUnit.h"
#include <iostream>

using namespace diligence;

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok   " : "  ECHEC ") << what << "\n";
    failures += ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2)
        return 2;

    PluginHost host;
    host.setSearchFolders ({ juce::String (argv[1]) });
    host.list.clear();
    const int found = host.scan ({});
    check (found >= 1, "recherche : " + juce::String (found) + " plugin(s)");

    juce::PluginDescription desc;
    for (auto& d : host.list.getTypes())
        if (d.name == "DiligenceTestGain")
            desc = d;
    check (desc.name == "DiligenceTestGain", "plugin de test trouve");

    juce::String err;
    auto unit = host.create (desc, 48000.0, 2048, err);
    check (unit != nullptr, "instance creee " + err);
    if (unit == nullptr)
        return 1;
    unit->prepare (48000.0, 2048);

    constexpr int n = 256;
    std::vector<float> l (n, 0.5f), r (n, 0.25f);
    float* stereo[2] = { l.data(), r.data() };
    unit->process (stereo, 2, n);
    const float g = juce::Decibels::decibelsToGain (-6.0f);
    check (std::abs (l[n - 1] - 0.5f * g) < 1.0e-4f && std::abs (r[n - 1] - 0.25f * g) < 1.0e-4f, "stereo : -6 dB sur chaque cote");

    std::vector<float> m (n, 0.5f);
    float* mono[1] = { m.data() };
    unit->process (mono, 1, n);
    check (std::abs (m[n - 1] - 0.5f * g) < 1.0e-4f, "voie mono dans un plugin stereo");

    unit->setBypassed (true);
    check (unit->isBypassed(), "bypass");

    // état : on change le gain, on sauve, on recrée, on restaure
    unit->getInstance().getParameters()[0]->setValueNotifyingHost (0.5f);   // plage -24..+24 dB : 0,5 = 0 dB
    const auto state = unit->getStateBase64();
    auto unit2 = host.create (*PluginHost::descriptionFromXml (desc.createXml()->toString()), 48000.0, 2048, err);
    unit2->setStateBase64 (state);
    unit2->prepare (48000.0, 2048);
    std::vector<float> m2 (n, 0.5f);
    float* mono2[1] = { m2.data() };
    unit2->process (mono2, 1, n);
    check (std::abs (m2[n - 1] - 0.5f) < 1.0e-3f, "etat restaure (gain 0 dB) : " + juce::String (m2[n - 1]));

    unit.reset();
    unit2.reset();
    std::cout << (failures == 0 ? "\nHEBERGEMENT VST3 OK\n" : "\nECHECS : " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}
