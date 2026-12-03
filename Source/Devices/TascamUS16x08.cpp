#include "DeviceProfile.h"

namespace diligence
{

/*
    TASCAM US-16x08 — d'après la documentation publique TASCAM (manuel de
    référence + Settings Panel). Les points marqués [HYPOTHÈSE] sont à vérifier
    sur le matériel de Tom.

    Matériel :
      - 8 entrées micro XLR (1-8) avec préamplis, fantôme 48 V par groupes
        (commutateurs physiques, non pilotables par logiciel).
      - 8 entrées ligne TRS (9-16) ; les entrées 9-10 acceptent aussi une
        source haute impédance (instrument) [HYPOTHÈSE : sélection en façade].
      - 8 sorties ligne TRS (1-8) + sortie casque [HYPOTHÈSE : le casque
        reprend les sorties 1-2].
      - MIDI IN / OUT DIN.
      - 44,1 / 48 / 88,2 / 96 kHz, 24 bits.

    Logiciel TASCAM (Settings Panel / DSP Mixer) reproduit ici en logiciel :
      - par canal : phase, EQ 4 bandes (Low shelf, Low-Mid, High-Mid, High
        shelf), compresseur (seuil, ratio, attaque, release, gain), pan,
        mute, solo, fader, link stéréo par paire ;
      - bus Master stéréo avec fader ;
      - routage des sorties ligne (Master ou retours ordinateur) ;
      - réglages de fréquence d'échantillonnage et de taille de buffer.
*/
const DeviceProfile& getTascamUS16x08Profile()
{
    static const DeviceProfile profile = []
    {
        DeviceProfile p;
        p.id = "tascam-us16x08";
        p.displayName = "TASCAM US-16x08";
        p.asioNameHints = { "US-16x08", "US-16X08", "TASCAM" };

        for (int i = 1; i <= 8; ++i)
            p.inputs.add ({ "Mic " + juce::String (i), "XLR", true });

        for (int i = 9; i <= 16; ++i)
            p.inputs.add ({ "Line " + juce::String (i), (i <= 10 ? "TRS / Hi-Z" : "TRS"), false });

        for (int i = 1; i <= 8; ++i)
            p.outputs.add ({ "Out " + juce::String (i), "TRS" });

        p.supportedSampleRates = { 44100.0, 48000.0, 88200.0, 96000.0 };
        p.suggestedBufferSizes = { 32, 64, 128, 256, 512 };

        p.hasMidiPorts = true;
        p.midiPortNameHint = "US-16x08";
        p.defaultMasterOutputLeft = 0;

        p.notes = {
            fr ("Gain des préamplis et fantôme 48 V : réglages physiques en façade (non pilotables)."),
            fr ("EQ / compresseur / mixage : calculés par Diligence (DSP logiciel), pas par le DSP interne de la Tascam."),
            fr ("Le DSP Mixer interne doit rester neutre (EQ / comp coupés) pour éviter un double traitement."),
            fr ("Fréquence et buffer : réglés ici ou en cliquant sur les pastilles du haut. "
                "[HYPOTHÈSE] Si le pilote impose sa taille, « Panneau du pilote » l'ouvre depuis Diligence."),
            fr ("[HYPOTHÈSE] Nom du pilote ASIO contenant « US-16x08 » : à confirmer sur votre PC.")
        };
        return p;
    }();

    return profile;
}

DeviceProfile makeGenericProfile (int numIns, int numOuts)
{
    DeviceProfile p;
    p.id = "generic";
    p.status = "generic";
    p.displayName = fr ("Interface générique");

    for (int i = 1; i <= numIns; ++i)
        p.inputs.add ({ "In " + juce::String (i), {}, false });

    for (int i = 1; i <= numOuts; ++i)
        p.outputs.add ({ "Out " + juce::String (i), {} });

    p.supportedSampleRates = { 44100.0, 48000.0, 96000.0 };
    p.suggestedBufferSizes = { 64, 128, 256, 512 };
    return p;
}

} // namespace diligence
