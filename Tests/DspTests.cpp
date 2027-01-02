/*
    Tests automatiques du cœur DSP / routage / MIDI (sans interface audio).
    Lancement : DiligenceTests.exe  (code de retour 0 = tout est OK)
*/

#include "../Source/Bridge/MatrixEngine.h"
#include "../Source/Bridge/MatrixModel.h"
#include "../Source/Bridge/Vban.h"
#include "../Source/Bridge/AsioShare.h"
#include "../Source/Bridge/DawBridge.h"
#include <iostream>
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Source/Dsp/Biquad.h"
#include "../Source/Dsp/Compressor.h"
#include "../Source/Dsp/ChannelStrip.h"
#include "../Source/Dsp/FxUnit.h"
#include "../Source/Routing/RoutingMatrix.h"
#include "../Source/Midi/MidiMapper.h"
#include "../Source/Audio/AudioEngine.h"
#include "../Source/Devices/DeviceProfile.h"
#include "../Source/Bridge/ClockBridge.h"
#include "../Source/Devices/DriverProbe.h"

using namespace diligence;

static double toDb (double g) { return 20.0 * std::log10 (g); }

class BiquadTests : public juce::UnitTest
{
public:
    BiquadTests() : juce::UnitTest ("Biquad / EQ", "DSP") {}

    void runTest() override
    {
        const double sr = 48000.0;
        Biquad b;

        beginTest (fr ("Peak +6 dB à 1 kHz"));
        b.design (Biquad::Type::Peak, sr, 1000.0, 1.0, 6.0);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (1000.0, sr)), 6.0, 0.05);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (50.0, sr)), 0.0, 0.2);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (20000.0, sr)), 0.0, 0.3);

        beginTest (fr ("Low shelf -12 dB à 100 Hz"));
        b.design (Biquad::Type::LowShelf, sr, 100.0, 0.707, -12.0);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (20.0, sr)), -12.0, 0.6);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (5000.0, sr)), 0.0, 0.1);

        beginTest (fr ("High shelf +9 dB à 8 kHz"));
        b.design (Biquad::Type::HighShelf, sr, 8000.0, 0.707, 9.0);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (20000.0, sr)), 9.0, 0.8);
        expectWithinAbsoluteError (toDb (b.magnitudeAt (200.0, sr)), 0.0, 0.1);

        beginTest (fr ("Filtre stable sur un signal (pas de NaN, gain mesuré = théorique)"));
        b.reset();
        b.design (Biquad::Type::Peak, sr, 1000.0, 2.0, 12.0);
        double peak = 0.0;
        for (int i = 0; i < 48000; ++i)
        {
            const float y = b.process ((float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr));
            expect (std::isfinite (y));
            if (i > 24000) peak = juce::jmax (peak, (double) std::abs (y));
        }
        expectWithinAbsoluteError (toDb (peak), 12.0, 0.1);
    }
};

class CompressorTests : public juce::UnitTest
{
public:
    CompressorTests() : juce::UnitTest ("Compresseur", "DSP") {}

    void runTest() override
    {
        Compressor c;
        c.prepare (48000.0);
        Compressor::Settings s;
        s.thresholdDb = -20.0f; s.ratio = 4.0f; s.attackMs = 1.0f; s.releaseMs = 50.0f; s.makeupDb = 0.0f; s.kneeDb = 0.0f;
        c.update (s);

        beginTest ("Courbe statique");
        expectWithinAbsoluteError (c.computeReductionDb (-30.0f), 0.0f, 1.0e-4f);
        expectWithinAbsoluteError (c.computeReductionDb (0.0f), -15.0f, 1.0e-3f);    // 20 dB au-dessus /4 → -15 dB
        expectWithinAbsoluteError (c.computeReductionDb (-10.0f), -7.5f, 1.0e-3f);

        beginTest (fr ("Régime établi sur un signal à 0 dBFS"));
        float out = 0.0f;
        for (int i = 0; i < 48000; ++i)
            out = c.process (1.0f);
        expectWithinAbsoluteError (toDb (out), -15.0, 0.1);

        beginTest (fr ("Release : retour à 0 dB de réduction"));
        for (int i = 0; i < 48000; ++i)
            c.process (0.001f);   // -60 dBFS
        expectGreaterThan (c.getReductionDb(), -0.1f);

        beginTest ("Ratio 1:1 = transparent");
        s.ratio = 1.0f; c.update (s); c.reset();
        for (int i = 0; i < 1000; ++i)
            out = c.process (0.9f);
        expectWithinAbsoluteError (out, 0.9f, 1.0e-4f);
    }
};

class RoutingTests : public juce::UnitTest
{
public:
    RoutingTests() : juce::UnitTest ("Matrice de routage", "Routage") {}

    void runTest() override
    {
        RoutingMatrix m;
        float a[4] = { 1, 1, 1, 1 }, b[4] = { 2, 2, 2, 2 };
        float o0[4], o1[4];
        const float* srcs[] = { a, b };
        float* dsts[] = { o0, o1 };

        beginTest (fr ("Somme pondérée"));
        m.setGain (0, 0, 1.0f);
        m.setGain (1, 0, 0.5f);
        m.setGain (1, 1, 1.0f);
        m.process (srcs, 2, dsts, 2, 4);
        expectEquals (o0[3], 2.0f);
        expectEquals (o1[0], 2.0f);

        beginTest (fr ("Sérialisation"));
        auto v = m.toVar();
        RoutingMatrix m2;
        m2.fromVar (v);
        expectEquals (m2.getGain (1, 0), 0.5f);
        expect (! m2.isConnected (0, 1));
    }
};

class MidiTests : public juce::UnitTest
{
public:
    MidiTests() : juce::UnitTest ("Mappage MIDI", "MIDI") {}

    void runTest() override
    {
        ParameterStore store;
        auto& fader = store.add ("ch01.fader", "Fader", faderRange(), 0.0f, ParamKind::Continuous, "dB");
        auto& mute = store.add ("ch01.mute", "Mute", toggleRange(), 0.0f, ParamKind::Toggle);
        auto& pan = store.add ("ch01.pan", "Pan", { -1.0f, 1.0f }, 0.0f, ParamKind::Continuous);
        MidiMapper midi (store);

        beginTest ("MIDI Learn sur un CC puis pilotage absolu");
        midi.startLearning ("ch01.fader");
        midi.handleMessage (juce::MidiMessage::controllerEvent (1, 7, 10));   // apprentissage
        expect (! midi.isLearning());
        midi.handleMessage (juce::MidiMessage::controllerEvent (1, 7, 127));
        expectWithinAbsoluteError (fader.get(), 6.0f, 0.01f);
        midi.handleMessage (juce::MidiMessage::controllerEvent (1, 7, 0));
        expectWithinAbsoluteError (fader.get(), -96.0f, 0.01f);
        midi.handleMessage (juce::MidiMessage::controllerEvent (2, 7, 127));  // autre canal : ignoré
        expectWithinAbsoluteError (fader.get(), -96.0f, 0.01f);

        beginTest (fr ("Note → bascule du mute"));
        midi.startLearning ("ch01.mute");
        midi.handleMessage (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 100));
        expect (! mute.isOn());           // l'appui d'apprentissage ne bascule pas
        midi.handleMessage (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 100));
        expect (mute.isOn());
        midi.handleMessage (juce::MidiMessage::noteOff (10, 36));
        expect (mute.isOn());
        midi.handleMessage (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 100));
        expect (! mute.isOn());

        beginTest ("Encodeur relatif");
        MidiMapper::Mapping m;
        m.type = MidiMapper::MessageType::CC; m.channel = 1; m.number = 20;
        m.paramId = "ch01.pan"; m.mode = MidiMapper::Mode::RelativeTwosComp;
        midi.addMapping (m);
        for (int i = 0; i < 20; ++i)
            midi.handleMessage (juce::MidiMessage::controllerEvent (1, 20, 1));     // +1 x 20
        expectWithinAbsoluteError (pan.getNormalised(), 0.6f, 0.001f);
        midi.handleMessage (juce::MidiMessage::controllerEvent (1, 20, 127));       // -1
        expectWithinAbsoluteError (pan.getNormalised(), 0.595f, 0.001f);

        beginTest (fr ("Sérialisation des liens"));
        ParameterStore store2;
        store2.add ("ch01.fader", "Fader", faderRange(), 0.0f, ParamKind::Continuous, "dB");
        store2.add ("ch01.mute", "Mute", toggleRange(), 0.0f, ParamKind::Toggle);
        store2.add ("ch01.pan", "Pan", { -1.0f, 1.0f }, 0.0f, ParamKind::Continuous);
        MidiMapper midi2 (store2);
        midi2.fromVar (juce::JSON::parse (juce::JSON::toString (midi.toVar())));
        expectEquals (midi2.getMappings().size(), 3);
    }
};

class EngineTests : public juce::UnitTest
{
public:
    EngineTests() : juce::UnitTest ("Moteur audio (profil US-16x08)", "Moteur") {}

    void runTest() override
    {
        ParameterStore store;
        RoutingMatrix matrix;
        const auto& profile = getTascamUS16x08Profile();
        AudioEngine engine (store, matrix, profile);

        juce::BigInteger ins, outs;
        ins.setRange (0, 16, true);
        outs.setRange (0, 8, true);
        engine.prepare (48000.0, 64, ins, outs, {});

        constexpr int n = 64;
        juce::AudioBuffer<float> in (16, n), out (8, n);

        auto run = [&]
        {
            for (int k = 0; k < 20; ++k)   // plusieurs blocs : les rampes de gain se stabilisent
                engine.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 16, out.getArrayOfWritePointers(), 8, n, {});
        };

        beginTest (fr ("Profil : 16 tranches, 64 bus, 16 entrées et 16 sorties externes, 194 sources, 168 destinations"));
        expectEquals (engine.getNumChannels(), 16);
        expectEquals (engine.getNumSources(), 194);
        expectEquals (engine.sourceForStrip (15), 193);
        expectEquals (engine.getNumOutputs(), 8);
        expectEquals (engine.getNumDestinations(), 168);
        expectEquals (engine.destForOutput (7), 167);
        expect (! engine.isRoutable (engine.sourceForBus (63, 1), engine.destForBus (0, 0)));
        expect (engine.isRoutable (engine.sourceForExtIn (7, 1), engine.destForExtOut (7, 1)));

        beginTest (fr ("Canal 1 au centre → Master → Out 1-2 à -3 dB"));
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (0), 0.5f, n);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f * 0.7071f, 1.0e-3f);
        expectWithinAbsoluteError (out.getSample (1, n - 1), 0.5f * 0.7071f, 1.0e-3f);
        expectEquals (out.getSample (2, n - 1), 0.0f);

        beginTest (fr ("Pan à gauche"));
        store.get ("ch01.pan").set (-1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f, 1.0e-3f);
        expectWithinAbsoluteError (out.getSample (1, n - 1), 0.0f, 1.0e-3f);

        beginTest ("Mute et solo");
        store.get ("ch01.mute").set (1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.0f, 1.0e-6f);
        store.get ("ch02.solo").set (1.0f);   // un autre canal en solo → canal 1 coupé
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.0f, 1.0e-6f);

        beginTest (fr ("Monitoring très basse latence (Pré-FX, DIM -15 dB, Mute)"));
        engine.setMonitorOutputPair (1);      // Out 3-4 (indices 2 et 3)
        store.get ("ch01.monitor").set (1.0f);
        store.get ("monitor.preFx").set (1.0f);
        store.get ("monitor.gain").set (0.0f);
        store.get ("monitor.dim").set (0.0f);
        store.get ("monitor.mute").set (0.0f);
        run();
        // Même si ch01 est muté et ch02 en solo, le retour casque Pré-FX reçoit le signal brut directement
        expectWithinAbsoluteError (out.getSample (2, n - 1), 0.5f, 1.0e-3f);
        expectWithinAbsoluteError (out.getSample (3, n - 1), 0.5f, 1.0e-3f);
        // Volume individuel du monitor de la voie 1 (-6 dB ≈ 0.5012)
        store.get ("ch01.monitor.level").set (-6.0f);
        run();
        expectWithinAbsoluteError (out.getSample (2, n - 1), 0.5f * juce::Decibels::decibelsToGain (-6.0f), 2.0e-3f);
        store.get ("ch01.monitor.level").set (-96.0f);   // -inf : silence sur cette voie
        run();
        expectWithinAbsoluteError (out.getSample (2, n - 1), 0.0f, 1.0e-6f);
        store.get ("ch01.monitor.level").set (0.0f);
        run();
        store.get ("monitor.dim").set (1.0f);   // -15 dB (~0.1778)
        run();
        expectWithinAbsoluteError (out.getSample (2, n - 1), 0.5f * 0.1778279f, 2.0e-3f);
        store.get ("monitor.mute").set (1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (2, n - 1), 0.0f, 1.0e-6f);
        store.get ("ch01.monitor").set (0.0f);
        store.get ("monitor.dim").set (0.0f);
        store.get ("monitor.mute").set (0.0f);
        store.get ("ch01.mute").set (0.0f);
        store.get ("ch02.solo").set (0.0f);
        engine.setMonitorOutputPair (0);
        store.get ("ch02.solo").set (0.0f);

        beginTest (fr ("Phase inversée"));
        store.get ("ch01.phase").set (1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), -0.5f, 1.0e-3f);
        store.get ("ch01.phase").set (0.0f);

        beginTest (fr ("Routage direct : entrée brute 3 → Out 5"));
        matrix.setGain (engine.sourceForInput (2), engine.destForOutput (4), 1.0f);
        juce::FloatVectorOperations::fill (in.getWritePointer (2), 0.25f, n);
        run();
        expectWithinAbsoluteError (out.getSample (4, n - 1), 0.25f, 1.0e-6f);

        beginTest (fr ("Fader master à -inf"));
        store.get ("master.fader").set (-96.0f);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.0f, 1.0e-6f);
        expectWithinAbsoluteError (out.getSample (4, n - 1), 0.25f, 1.0e-6f);   // le direct n'est pas affecté
        store.get ("master.fader").set (0.0f);

        beginTest (fr ("Link stéréo 1-2 : le canal 2 suit les réglages du canal 1"));
        store.get ("ch01.pan").set (0.0f);
        store.get ("ch01.link").set (1.0f);
        store.get ("ch01.fader").set (-6.0f);
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (1), 0.5f, n);   // signal sur le canal 2 seulement
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.0f, 1.0e-4f);
        expectWithinAbsoluteError (out.getSample (1, n - 1), 0.5f * juce::Decibels::decibelsToGain (-6.0f), 1.0e-3f);

        beginTest (fr ("Bus : entrée directe 3 -> Bus 2 -> Out 7-8, fader et mute du bus"));
        store.get ("ch01.link").set (0.0f);
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (2), 0.25f, n);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (1, 0), 1.0f);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (1, 1), 0.5f);
        matrix.setGain (engine.sourceForBus (1, 0), engine.destForOutput (6), 1.0f);
        matrix.setGain (engine.sourceForBus (1, 1), engine.destForOutput (7), 1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.25f, 1.0e-5f);
        expectWithinAbsoluteError (out.getSample (7, n - 1), 0.125f, 1.0e-5f);
        engine.getBusFader (1).set (-6.0f);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.25f * juce::Decibels::decibelsToGain (-6.0f), 1.0e-4f);
        engine.getBusMute (1).set (1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.0f, 1.0e-6f);
        expect (! engine.isRoutable (engine.sourceForBus (0, 0), engine.destForBus (1, 0)));

        beginTest (fr ("Appli captée -> VB-Cable via les ponts d'horloge"));
        {
            ClockBridge appBridge, cableBridge;
            appBridge.prepare (48000.0, 48000.0, 2048, 256);
            cableBridge.prepare (48000.0, 48000.0, 2048, 256);
            engine.setExtInBridge (0, &appBridge, "Discord");
            engine.setExtOutBridge (0, &cableBridge, "VB-Cable");
            matrix.setGain (engine.sourceForExtIn (0, 0), engine.destForExtOut (0, 0), 1.0f);
            expectEquals (engine.getSourceName (engine.sourceForExtIn (0, 0)), juce::String ("Discord L"));

            std::vector<float> l ((size_t) n, 0.3f);
            for (int k = 0; k < 200; ++k)   // un bloc poussé par l'appli pour un bloc traité par l'ASIO
            {
                appBridge.push (l.data(), l.data(), n);
                engine.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 16, out.getArrayOfWritePointers(), 8, n, {});
            }
            for (int k = 0; k < 4; ++k)   // le lecteur VB-Cable doit attendre l'amorçage de son pont
                cableBridge.pull (std::vector<float> ((size_t) n).data(), std::vector<float> ((size_t) n).data(), n);
            std::vector<float> outL ((size_t) n), outR ((size_t) n);
            cableBridge.pull (outL.data(), outR.data(), n);
            expectWithinAbsoluteError (outL[(size_t) n - 1], 0.3f, 1.0e-3f);
            expectWithinAbsoluteError (outR[(size_t) n - 1], 0.0f, 1.0e-6f);

            engine.setExtInBridge (0, nullptr, {});
            engine.setExtOutBridge (0, nullptr, {});
        }

        beginTest ("Taille de bloc plus grande que le buffer interne");
        juce::AudioBuffer<float> bigIn (16, 5000), bigOut (8, 5000);
        bigIn.clear();
        engine.audioDeviceIOCallbackWithContext (bigIn.getArrayOfReadPointers(), 16, bigOut.getArrayOfWritePointers(), 8, 5000, {});
        expect (true);
    }
};

class FxChainTests : public juce::UnitTest
{
public:
    FxChainTests() : juce::UnitTest (fr ("Chaînes d'effets (FX)"), "Moteur") {}

    void runTest() override
    {
        ParameterStore store;
        RoutingMatrix matrix;
        AudioEngine engine (store, matrix, getTascamUS16x08Profile());
        juce::BigInteger ins, outs;
        ins.setRange (0, 16, true);
        outs.setRange (0, 8, true);
        engine.prepare (48000.0, 64, ins, outs, {});

        constexpr int n = 64;
        juce::AudioBuffer<float> in (16, n), out (8, n);
        auto run = [&]
        {
            for (int k = 0; k < 60; ++k)
                engine.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 16, out.getArrayOfWritePointers(), 8, n, {});
        };
        constexpr float centre = 0.70710678f;

        beginTest (fr ("Voie sans effet : son inchangé"));
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (0), 0.5f, n);
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f * centre, 1.0e-3f);

        beginTest (fr ("EQ dans la chaîne : grave +6 dB sur du continu"));
        auto eq = std::make_shared<EqUnit> (engine.getChannelParams (0));
        store.get ("ch01.eq.low.gain").set (6.0f);
        store.get ("ch01.eq.low.freq").set (1600.0f);
        eq->setBypassed (false);
        engine.prepareFx (*eq);
        engine.setFxRack (0, { eq });
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f * centre * juce::Decibels::decibelsToGain (6.0f), 5.0e-3f);

        beginTest (fr ("Bypass = bouton EQ éteint"));
        eq->setBypassed (true);
        expect (! store.get ("ch01.eq.on").isOn());
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f * centre, 1.0e-3f);

        beginTest (fr ("Compresseur après l'EQ, puis chaîne retirée"));
        eq->setBypassed (false);
        auto comp = std::make_shared<CompUnit> (engine.getChannelParams (0));
        store.get ("ch01.comp.threshold").set (-20.0f);
        store.get ("ch01.comp.ratio").set (20.0f);
        comp->setBypassed (false);
        engine.prepareFx (*comp);
        engine.setFxRack (0, { eq, comp });
        run();
        // 0,5 + 6 dB ≈ 0 dBFS -> au-dessus du seuil de 20 dB, ratio 20 -> ≈ -19 dB
        const float compressed = out.getSample (0, n - 1) / centre;
        expect (compressed < 0.15f && compressed > 0.09f, "niveau compresse : " + juce::String (compressed));
        expect (comp->getReductionDb() < -15.0f);
        engine.setFxRack (0, {});
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.5f * centre, 1.0e-3f);

        beginTest (fr ("Paire liée : la chaîne de la voie 1 traite les deux côtés (compression liée)"));
        store.get ("ch01.link").set (1.0f);
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (1), 0.5f, n);   // son sur la voie 2 seulement
        auto linkedComp = std::make_shared<CompUnit> (engine.getChannelParams (0));
        engine.prepareFx (*linkedComp);
        engine.setFxRack (0, { linkedComp });
        run();
        expectWithinAbsoluteError (out.getSample (0, n - 1), 0.0f, 1.0e-5f);
        expect (out.getSample (1, n - 1) < 0.15f, "voie 2 compressee : " + juce::String (out.getSample (1, n - 1)));
        engine.setFxRack (0, {});
        store.get ("ch01.link").set (0.0f);

        beginTest (fr ("Chaîne d'un groupe (bus 2, stéréo)"));
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (2), 0.25f, n);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (1, 0), 1.0f);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (1, 1), 1.0f);
        matrix.setGain (engine.sourceForBus (1, 0), engine.destForOutput (6), 1.0f);
        matrix.setGain (engine.sourceForBus (1, 1), engine.destForOutput (7), 1.0f);
        auto busEq = std::make_shared<EqUnit> (engine.getBusFxParams (1));
        store.get ("bus2.eq.low.gain").set (-6.0f);
        store.get ("bus2.eq.low.freq").set (1600.0f);
        busEq->setBypassed (false);
        engine.prepareFx (*busEq);
        engine.setFxRack (AudioEngine::fxTargetForBus (1), { busEq });
        run();
        const float expected = 0.25f * juce::Decibels::decibelsToGain (-6.0f);
        expectWithinAbsoluteError (out.getSample (6, n - 1), expected, 3.0e-3f);
        expectWithinAbsoluteError (out.getSample (7, n - 1), expected, 3.0e-3f);

        beginTest (fr ("Envoi « sans effets » d'un groupe : le son d'avant sa chaîne"));
        matrix.setDry (engine.sourceForBus (1, 0), engine.destForOutput (6), true);
        matrix.setDry (engine.sourceForBus (1, 1), engine.destForOutput (7), true);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.25f, 1.0e-3f);
        expectWithinAbsoluteError (out.getSample (7, n - 1), 0.25f, 1.0e-3f);
        expect (matrix.toVar().toString().contains ("dry") || juce::JSON::toString (matrix.toVar()).contains ("\"dry\""));
        matrix.setGain (engine.sourceForBus (1, 0), engine.destForOutput (6), 0.0f);
        expect (! matrix.isDry (engine.sourceForBus (1, 0), engine.destForOutput (6)), "point retire : redevient avec effets");
        matrix.setGain (engine.sourceForBus (1, 0), engine.destForOutput (6), 1.0f);
        matrix.setDry (engine.sourceForBus (1, 1), engine.destForOutput (7), false);
        engine.setFxRack (AudioEngine::fxTargetForBus (1), {});

        beginTest (fr ("Envoi mono d'un groupe : (G+D)/2 des deux côtés"));
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (1, 1), 0.0f);   // le groupe n'a que sa gauche
        matrix.setMono (engine.sourceForBus (1, 0), engine.destForOutput (6), true);
        matrix.setMono (engine.sourceForBus (1, 1), engine.destForOutput (7), true);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.125f, 1.0e-4f);
        expectWithinAbsoluteError (out.getSample (7, n - 1), 0.125f, 1.0e-4f);
        expect (juce::JSON::toString (matrix.toVar()).contains ("\"mono\""));
        matrix.setMono (engine.sourceForBus (1, 0), engine.destForOutput (6), false);
        matrix.setMono (engine.sourceForBus (1, 1), engine.destForOutput (7), false);

        beginTest (fr ("Voie mono + plugin stéréo : la droite du plugin est gardée ; envoi sans effets"));
        {
            struct WidenFx : FxUnit   // « plugin » de test : gauche x1, droite x(-1)
            {
                Kind getKind() const noexcept override { return Kind::Plugin; }
                juce::String getName() const override { return "Widen"; }
                void prepare (double, int) override {}
                void process (float* const* c, int num, int ns) noexcept override
                {
                    if (num > 1 && c[1] != nullptr)
                        juce::FloatVectorOperations::multiply (c[1], -1.0f, ns);
                }
                bool isBypassed() const noexcept override { return false; }
                void setBypassed (bool) override {}
            };
            matrix.clear();
            in.clear();
            juce::FloatVectorOperations::fill (in.getWritePointer (3), 0.5f, n);   // voie 4
            matrix.setGain (engine.sourceForStrip (3), engine.destForOutput (4), 1.0f);   // Out 5 (gauche)
            matrix.setGain (engine.sourceForStrip (3), engine.destForOutput (5), 1.0f);   // Out 6 (droite)
            engine.setFxRack (3, { std::make_shared<WidenFx>() });
            run();
            expectWithinAbsoluteError (out.getSample (4, n - 1), 0.5f, 1.0e-4f);
            expectWithinAbsoluteError (out.getSample (5, n - 1), -0.5f, 1.0e-4f);
            matrix.setDry (engine.sourceForStrip (3), engine.destForOutput (5), true);
            run();
            expectWithinAbsoluteError (out.getSample (5, n - 1), 0.5f, 1.0e-4f);   // sans effets : le son d'origine
            matrix.setDry (engine.sourceForStrip (3), engine.destForOutput (5), false);
            matrix.setMono (engine.sourceForStrip (3), engine.destForOutput (4), true);
            matrix.setMono (engine.sourceForStrip (3), engine.destForOutput (5), true);
            run();
            expectWithinAbsoluteError (out.getSample (4, n - 1), 0.0f, 1.0e-4f);   // envoi mono : (G+D)/2
            expectWithinAbsoluteError (out.getSample (5, n - 1), 0.0f, 1.0e-4f);
            matrix.setMono (engine.sourceForStrip (3), engine.destForOutput (4), false);
            matrix.setMono (engine.sourceForStrip (3), engine.destForOutput (5), false);
            store.get ("ch04.fx.mono").set (1.0f);   // effets de la voie en mono
            run();
            expectWithinAbsoluteError (out.getSample (4, n - 1), 0.0f, 1.0e-4f);
            expectWithinAbsoluteError (out.getSample (5, n - 1), 0.0f, 1.0e-4f);
            store.get ("ch04.fx.mono").set (0.0f);
            engine.setFxRack (3, {});
            matrix.clear();
        }

        beginTest (fr ("Mic 1 + plugin -> groupe -> Out 1-2 et sortie Windows : l'effet des deux côtés"));
        {
            struct HalfFx : FxUnit   // « plugin » de test : divise chaque côté par 2
            {
                Kind getKind() const noexcept override { return Kind::Plugin; }
                juce::String getName() const override { return "Half"; }
                void prepare (double, int) override {}
                void process (float* const* c, int num, int ns) noexcept override
                {
                    for (int k = 0; k < num; ++k)
                        if (c[k] != nullptr)
                            juce::FloatVectorOperations::multiply (c[k], 0.5f, ns);
                }
                bool isBypassed() const noexcept override { return false; }
                void setBypassed (bool) override {}
            };
            for (int pass = 0; pass < 2; ++pass)   // 0 : effet sur la voie ; 1 : effet sur le groupe
            {
                matrix.clear();
                in.clear();
                juce::FloatVectorOperations::fill (in.getWritePointer (0), 0.5f, n);
                matrix.setGain (engine.sourceForStrip (0), engine.destForBus (0, 0), 1.0f);
                matrix.setGain (engine.sourceForStrip (0), engine.destForBus (0, 1), 1.0f);
                matrix.setGain (engine.sourceForBus (0, 0), engine.destForOutput (0), 1.0f);
                matrix.setGain (engine.sourceForBus (0, 1), engine.destForOutput (1), 1.0f);
                if (pass == 0) engine.setFxRack (0, { std::make_shared<HalfFx>() });
                else           engine.setFxRack (AudioEngine::fxTargetForBus (0), { std::make_shared<HalfFx>() });
                run();
                expectWithinAbsoluteError (out.getSample (0, n - 1), 0.25f, 1.0e-4f);
                expectWithinAbsoluteError (out.getSample (1, n - 1), 0.25f, 1.0e-4f);
                if (pass == 0)   // effet appliqué dans le patch : IN 1 -> Out 3-4, brut puis « avec les effets de la voie »
                {
                    matrix.setGain (engine.sourceForInput (0), engine.destForOutput (2), 1.0f);
                    matrix.setGain (engine.sourceForInput (0), engine.destForOutput (3), 1.0f);
                    run();
                    expectWithinAbsoluteError (out.getSample (2, n - 1), 0.5f, 1.0e-4f);
                    matrix.setFx (engine.sourceForInput (0), engine.destForOutput (2), true);
                    matrix.setFx (engine.sourceForInput (0), engine.destForOutput (3), true);
                    store.get ("ch01.fader").set (-20.0f);   // avant fader : le fader de la voie n'y touche pas
                    run();
                    expectWithinAbsoluteError (out.getSample (2, n - 1), 0.25f, 1.0e-4f);
                    expectWithinAbsoluteError (out.getSample (3, n - 1), 0.25f, 1.0e-4f);
                    store.get ("ch01.fader").set (0.0f);
                    expect (matrix.toVar().toString().isNotEmpty());
                    expect (juce::JSON::toString (matrix.toVar()).contains ("\"fx\""));
                }
                engine.setFxRack (pass == 0 ? 0 : AudioEngine::fxTargetForBus (0), {});
            }
            matrix.clear();
        }

        beginTest (fr ("Envoi sélectif vers OBS (aucune attribution automatique)"));
        {
            std::vector<char> shm (busshare::totalBytes, 0);
            auto* hdr = reinterpret_cast<busshare::Header*> (shm.data());
            hdr->magic = busshare::magic;
            hdr->version = busshare::version;
            hdr->numBuses = busshare::maxBuses;
            hdr->capacity = busshare::capacity;
            engine.setBusShare (hdr);

            matrix.clear();
            in.clear();
            juce::FloatVectorOperations::fill (in.getWritePointer (0), 0.5f, n);
            matrix.setGain (engine.sourceForStrip (0), engine.destForBus (0, 0), 1.0f);
            matrix.setGain (engine.sourceForStrip (0), engine.destForBus (0, 1), 1.0f);

            // Par défaut : aucun bus n'est envoyé vers OBS
            expect (! engine.isBusSentToObs (0));
            run();
            expectEquals ((int) hdr->buses[0].active.load(), 0);
            expectEquals ((int) hdr->buses[0].writePos.load(), 0);

            // Activation explicite du bus 0 vers OBS
            engine.setBusSendToObs (0, true);
            expect (engine.isBusSentToObs (0));
            run();
            expectEquals ((int) hdr->buses[0].active.load(), 1);
            expect (hdr->buses[0].writePos.load() >= (uint64_t) n);

            // Coupure de l'envoi vers OBS
            engine.setBusSendToObs (0, false);
            run();
            expectEquals ((int) hdr->buses[0].active.load(), 0);

            engine.setBusShare (nullptr);
            matrix.clear();
        }

        beginTest (fr ("Plugin qui ne traite que la gauche (réducteur de bruit) : la droite reprend la gauche traitée"));
        {
            float inL[4] = { 0.5f, -0.5f, 0.25f, 0.1f }, inR[4] = { 0.5f, -0.5f, 0.25f, 0.1f };
            float outL[4] = { 0.1f, -0.1f, 0.0f, 0.0f }, outR[4] = { 0.5f, -0.5f, 0.25f, 0.1f };   // droite brute
            expect (fixIgnoredRight (inL, inR, outL, outR, 4));
            expectEquals (outR[0], 0.1f);
            float outR2[4] = {};   // droite muette
            expect (fixIgnoredRight (inL, inR, outL, outR2, 4));
            expectEquals (outR2[1], -0.1f);
            float stR[4] = { 0.2f, 0.2f, 0.2f, 0.2f }, outR3[4] = { 0.2f, 0.2f, 0.2f, 0.2f };   // vraie stéréo : on ne touche à rien
            expect (! fixIgnoredRight (inL, stR, outL, outR3, 4));
            float okR[4] = { 0.1f, -0.1f, 0.0f, 0.0f };   // plugin qui traite bien les deux côtés
            expect (! fixIgnoredRight (inL, inR, outL, okR, 4));
        }

        beginTest ("Groupe vers groupe : bus 5 -> bus 4 -> Out 7-8 (ordre inverse des index)");
        matrix.clear();
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (2), 0.25f, n);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (4, 0), 1.0f);
        matrix.setGain (engine.sourceForInput (2), engine.destForBus (4, 1), 1.0f);
        matrix.setGain (engine.sourceForBus (4, 0), engine.destForBus (3, 0), 1.0f);
        matrix.setGain (engine.sourceForBus (4, 1), engine.destForBus (3, 1), 1.0f);
        matrix.setGain (engine.sourceForBus (3, 0), engine.destForOutput (6), 1.0f);
        matrix.setGain (engine.sourceForBus (3, 1), engine.destForOutput (7), 1.0f);
        run();
        expectWithinAbsoluteError (out.getSample (6, n - 1), 0.25f, 1.0e-4f);
        expectWithinAbsoluteError (out.getSample (7, n - 1), 0.25f, 1.0e-4f);
    }
};

class ClockBridgeTests : public juce::UnitTest
{
public:
    ClockBridgeTests() : juce::UnitTest (fr ("Pont d'horloges (VB-Cable / applis)"), "Routage") {}

    /** Simule un écrivain et un lecteur à des horloges légèrement différentes pendant `seconds`. */
    void simulate (double writerRate, double readerRate, int writerBlock, int readerBlock, double seconds,
                   int& underrunsAfterStart, double& maxFreqError, int& minFill, int& maxFill,
                   double announcedWriterRate = 0.0)
    {
        ClockBridge bridge;
        const int target = writerBlock * 2 + readerBlock * 2 + 128;
        bridge.prepare (48000.0, 48000.0, juce::jmax (writerBlock, readerBlock, 2048), target);
        if (announcedWriterRate > 0.0)
            bridge.setWriterRate (announcedWriterRate);   // comme un flux VBAN qui annonce sa fréquence après coup

        std::vector<float> wl ((size_t) writerBlock), rl ((size_t) readerBlock), rr ((size_t) readerBlock);
        double tw = 0.0, tr = 0.0, phase = 0.0;
        const double freq = 1000.0;
        long long written = 0, read = 0;
        int underrunsAtStart = -1;
        minFill = 1 << 30; maxFill = 0;
        maxFreqError = 0.0;
        float prev = 0.0f;
        int crossings = 0;
        long long crossingStart = -1, crossingEnd = 0;

        while (tw < seconds || tr < seconds)
        {
            if (tw <= tr)
            {
                for (auto& x : wl) { x = (float) std::sin (phase); phase += 2.0 * juce::MathConstants<double>::pi * freq / writerRate; }
                bridge.push (wl.data(), wl.data(), writerBlock);
                written += writerBlock;
                tw += writerBlock / writerRate;
            }
            else
            {
                bridge.pull (rl.data(), rr.data(), readerBlock);
                read += readerBlock;
                tr += readerBlock / readerRate;

                if (tr > 2.0)   // après la phase d'amorçage et de convergence
                {
                    if (underrunsAtStart < 0) underrunsAtStart = bridge.getUnderruns();
                    minFill = juce::jmin (minFill, bridge.getFill());
                    maxFill = juce::jmax (maxFill, bridge.getFill());
                    for (int i = 0; i < readerBlock; ++i)
                    {
                        if (prev < 0.0f && rl[(size_t) i] >= 0.0f)
                        {
                            if (crossingStart < 0) crossingStart = read - readerBlock + i;
                            else { ++crossings; crossingEnd = read - readerBlock + i; }
                        }
                        prev = rl[(size_t) i];
                    }
                }
            }
        }

        underrunsAfterStart = bridge.getUnderruns() - juce::jmax (0, underrunsAtStart);
        if (crossings > 0)
        {
            // fréquence mesurée côté lecteur, en tenant compte de son horloge réelle
            const double measured = crossings / ((crossingEnd - crossingStart) / readerRate);
            // l'écrivain tourne à writerRate mais croit tourner à 48 kHz : la fréquence « vraie » vaut freq
            maxFreqError = std::abs (measured - freq) / freq;
        }
    }

    void runTest() override
    {
        int under = 0, minFill = 0, maxFill = 0;
        double err = 0.0;

        beginTest (fr ("Horloges identiques : aucun manque"));
        simulate (48000.0, 48000.0, 480, 128, 20.0, under, err, minFill, maxFill);
        expectEquals (under, 0);
        expectLessThan (err, 0.001);

        beginTest (fr ("Dérive de +200 ppm (écrivain plus rapide) : latence stable"));
        simulate (48009.6, 48000.0, 480, 128, 60.0, under, err, minFill, maxFill);
        expectEquals (under, 0);
        expectLessThan (maxFill, 8192);

        beginTest (fr ("Dérive de -200 ppm (écrivain plus lent) : aucun manque"));
        simulate (47990.4, 48000.0, 480, 128, 60.0, under, err, minFill, maxFill);
        expectEquals (under, 0);
        expectGreaterThan (minFill, 0);

        beginTest (fr ("Blocs ASIO 64 vers WASAPI 441 (VB-Cable)"));
        simulate (48000.0, 48003.0, 64, 441, 30.0, under, err, minFill, maxFill);
        expectEquals (under, 0);

        beginTest (fr ("Flux à 96 kHz annoncé après coup (VBAN) : ratio changé sans réallouer"));
        simulate (96000.0, 48000.0, 256, 128, 20.0, under, err, minFill, maxFill, 96000.0);
        expectEquals (under, 0);
        expectLessThan (err, 0.001);
    }
};

//==============================================================================
/** Diagnostic du pilote : lecture des fonctions exportées d'une DLL (PE32+ fabriqué en mémoire). */
class DriverProbeTests : public juce::UnitTest
{
public:
    DriverProbeTests() : juce::UnitTest ("Diagnostic pilote", "Moteur") {}

    void runTest() override
    {
        beginTest ("Lecture des exports d'une DLL");
        juce::MemoryBlock pe (0x400, true);
        auto* b = static_cast<uint8_t*> (pe.getData());
        auto put16 = [b] (size_t o, uint16_t v) { std::memcpy (b + o, &v, 2); };
        auto put32 = [b] (size_t o, uint32_t v) { std::memcpy (b + o, &v, 4); };
        put16 (0, 0x5A4D);  put32 (0x3C, 0x80);
        put32 (0x80, 0x00004550);
        put16 (0x84, 0x8664); put16 (0x86, 1); put16 (0x94, 240);
        put16 (0x98, 0x20b);
        put32 (0x98 + 112, 0x1000); put32 (0x98 + 116, 0x100);       // répertoire d'export
        const size_t sec = 0x98 + 240;
        std::memcpy (b + sec, ".edata\0\0", 8);
        put32 (sec + 8, 0x200); put32 (sec + 12, 0x1000); put32 (sec + 16, 0x200); put32 (sec + 20, 0x200);
        put32 (0x200 + 24, 2); put32 (0x200 + 32, 0x1040);
        put32 (0x240, 0x1060); put32 (0x244, 0x1080);
        std::strcpy (reinterpret_cast<char*> (b + 0x260), "TUSBAUDIO_ClassVendorRequestOut");
        std::strcpy (reinterpret_cast<char*> (b + 0x280), "OpenDevice");

        auto f = juce::File::createTempFile (".dll");
        f.replaceWithData (pe.getData(), pe.getSize());
        const auto names = diligence::DriverProbe::readPeExports (f);
        f.deleteFile();

        expectEquals (names.size(), 2);
        expectEquals (names[0], juce::String ("TUSBAUDIO_ClassVendorRequestOut"));
        expectEquals (names[1], juce::String ("OpenDevice"));
        expect (diligence::DriverProbe::looksLikeVendorRequest (names[0]));
        expect (! diligence::DriverProbe::looksLikeVendorRequest (names[1]));

        beginTest (fr ("Lecture des imports d'un exécutable 32 bits"));
        {
            juce::MemoryBlock im (0x400, true);
            auto* q = static_cast<uint8_t*> (im.getData());
            auto w16 = [q] (size_t o, uint16_t v) { std::memcpy (q + o, &v, 2); };
            auto w32 = [q] (size_t o, uint32_t v) { std::memcpy (q + o, &v, 4); };
            w16 (0, 0x5A4D); w32 (0x3C, 0x80); w32 (0x80, 0x00004550);
            w16 (0x84, 0x14c); w16 (0x86, 1); w16 (0x94, 224);
            w16 (0x98, 0x10b);
            w32 (0x98 + 96 + 8, 0x1000); w32 (0x98 + 96 + 12, 0x28);      // répertoire d'import
            const size_t sh = 0x98 + 224;
            std::memcpy (q + sh, ".idata\0\0", 8);
            w32 (sh + 8, 0x200); w32 (sh + 12, 0x1000); w32 (sh + 16, 0x200); w32 (sh + 20, 0x200);
            w32 (0x200, 0x1040); w32 (0x200 + 12, 0x1080); w32 (0x200 + 16, 0x1040);
            w32 (0x240, 0x10A0); w32 (0x244, 0x10C0); w32 (0x248, 0);
            std::strcpy (reinterpret_cast<char*> (q + 0x280), "KERNEL32.dll");
            std::strcpy (reinterpret_cast<char*> (q + 0x2A2), "DeviceIoControl");
            std::strcpy (reinterpret_cast<char*> (q + 0x2C2), "CreateFileW");
            auto ef = juce::File::createTempFile (".exe");
            ef.replaceWithData (im.getData(), im.getSize());
            const auto imports = diligence::DriverProbe::readPeImports (ef);
            ef.deleteFile();
            expectEquals (imports.size(), 2);
            expectEquals (imports[0], juce::String ("kernel32.dll!DeviceIoControl"));
            expectEquals (imports[1], juce::String ("kernel32.dll!CreateFileW"));
            expectEquals (diligence::DriverProbe::describeDriverChannels (imports).size(), 1);
        }

        beginTest ("Pas de faux positifs (Qt, COM)");
        for (auto* fp : { "?addSpacing@QBoxLayout@@QEAAXH@Z", "?addSpacerItem@QBoxLayout@@QEAAXPEAVQSpacerItem@@@Z",
                          "_ZN10QBoxLayout10addSpacingEi", "addSpacing", "addSpacerItem", "DllGetClassObject",
                          "DllRegisterServer", "QMixerWidget", "setDisplayMode", "hidspInit", "Dispatch" })
            expect (! diligence::DriverProbe::looksLikeVendorRequest (fp), fp);
        for (auto* tp : { "TUSBAUDIO_ClassVendorRequestIn", "UsbControlRequest", "SendVendorCommand", "SetDSPParameter",
                          "DSP_SetMixer", "IoControl" })
            expect (diligence::DriverProbe::looksLikeVendorRequest (tp), tp);
        expect (diligence::DriverProbe::isThirdPartyLibrary (juce::File::getCurrentWorkingDirectory().getChildFile ("Qt5Widgets.dll")));
        expect (diligence::DriverProbe::isThirdPartyLibrary (juce::File::getCurrentWorkingDirectory().getChildFile ("libcrypto-1_1-x64.dll")));
        expect (diligence::DriverProbe::isThirdPartyLibrary (juce::File::getCurrentWorkingDirectory().getChildFile ("libgcc_s_seh-1.dll")));
        expect (! diligence::DriverProbe::isThirdPartyLibrary (juce::File::getCurrentWorkingDirectory().getChildFile ("us_asio.dll")));
        expect (diligence::DriverProbe::exportsOnlyCom ({ "DllCanUnloadNow", "DllGetClassObject", "DllMain",
                                                          "DllRegisterServer", "DllUnregisterServer" }));
        expect (! diligence::DriverProbe::exportsOnlyCom ({ "DllMain", "TUSBAUDIO_Open" }));

        beginTest ("Fichier qui n'est pas une DLL");
        auto t = juce::File::createTempFile (".txt");
        t.replaceWithText ("pas une dll");
        expect (diligence::DriverProbe::readPeExports (t).isEmpty());
        t.deleteFile();
    }
};

class BusShareTests : public juce::UnitTest
{
public:
    BusShareTests() : juce::UnitTest (fr ("Pont OBS (mémoire partagée)"), "Moteur") {}

    void runTest() override
    {
        namespace bs = diligence::busshare;

        beginTest (fr ("Écriture / lecture, recalage après un long retard"));
        bs::Mapping w, r;
        expect (w.create());
        expect (r.open());
        auto* h = w.header();
        auto* hr = r.header();
        std::vector<float> l (300), rr (300), got (2 * 4096);
        for (int i = 0; i < 300; ++i) { l[(size_t) i] = (float) i; rr[(size_t) i] = (float) -i; }

        bs::Reader reader;
        const auto start = h->buses[1].writePos.load();
        bs::write (h, 1, l.data(), rr.data(), 300);
        reader.pos = start; reader.started = true;
        expectEquals (reader.read (hr, 1, got.data(), 4096), 300);
        expectEquals (got[0], 0.0f);
        expectEquals (got[2 * 299], 299.0f);
        expectEquals (got[2 * 299 + 1], -299.0f);
        expectEquals (reader.read (hr, 1, got.data(), 4096), 0);

        for (int k = 0; k < 100; ++k)   // 30 000 trames : le lecteur a trop de retard
            bs::write (h, 1, l.data(), rr.data(), 300);
        const int n = reader.read (hr, 1, got.data(), 4096, 512);
        expectEquals (n, 512);
        expectEquals (got[2 * 511], 299.0f);   // on reprend au présent, sans données abîmées

        beginTest (fr ("Le moteur publie les bus après leur fader"));
        ParameterStore store;
        RoutingMatrix matrix;
        AudioEngine engine (store, matrix, getTascamUS16x08Profile());
        juce::BigInteger ins, outs;
        ins.setRange (0, 16, true);
        outs.setRange (0, 8, true);
        engine.prepare (48000.0, 64, ins, outs, {});
        engine.setBusShare (h);
        engine.setBusName (3, "Stream");
        expectEquals (juce::String (hr->buses[3].name), juce::String ("Stream"));
        expectEquals ((int) hr->sampleRate.load(), 48000);

        matrix.setGain (engine.sourceForInput (0), engine.destForBus (3, 0), 1.0f);
        matrix.setGain (engine.sourceForInput (0), engine.destForBus (3, 1), 1.0f);
        store.get ("bus4.fader").set (-6.0f);

        juce::AudioBuffer<float> in (16, 64), out (8, 64);
        in.clear();
        juce::FloatVectorOperations::fill (in.getWritePointer (0), 0.5f, 64);
        bs::Reader busReader;
        busReader.pos = hr->buses[3].writePos.load(); busReader.started = true;
        for (int k = 0; k < 20; ++k)
            engine.audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), 16, out.getArrayOfWritePointers(), 8, 64, {});
        expectEquals (busReader.read (hr, 3, got.data(), 4096), 20 * 64);
        expectWithinAbsoluteError (got[2 * (20 * 64 - 1)], 0.5f * juce::Decibels::decibelsToGain (-6.0f), 1.0e-3f);
        engine.setBusShare (nullptr);
        expectEquals ((int) hr->buses[3].active.load(), 0);
    }
};

static BusShareTests busShareTests;
static DriverProbeTests driverProbeTests;
static ClockBridgeTests clockBridgeTests;
static BiquadTests biquadTests;
static CompressorTests compressorTests;
static RoutingTests routingTests;
static MidiTests midiTests;
static EngineTests engineTests;

class MatrixConfigTests : public juce::UnitTest
{
public:
    MatrixConfigTests() : juce::UnitTest ("VB-Matrix : config et grille", "Routage") {}

    void runTest() override
    {
        const juce::String xml =
            "<?xml version='1.0'?>\n<VBAudioMatrix>\n"
            "  <AMDevice uniq='ASIO128' master='1' type='256' name=\"US-16x08 ASIO Driver\">\n    <Child a='1'/>\n  </AMDevice>\n"
            "  <CLOCKSlot uniq='CLOCK' master='0' name=\"Sync by Internal Clock\"/>\n"
            "  <VAIOSlot uniq='VAIO1' online='1' name=\"VAIO 1\"/>\n"
            "  <VAIOSlot uniq='VAIO7' online='0' name=\"VAIO 7\"/>\n"
            "  <VASIOSlot uniq='VASIO128' online='1' name=\"Virtual ASIO 128 I/O\"/>\n"
            "  <VBANCommandIn index='1' status='0' name='Command1' mouse='0' ip='' port='6980'/>\n"
            "  <Point slotin='VAIO2' in='1' slotout='VASIO128' out='3' dBGain='0.00' mute='0' phase='0'/>\n"
            "</VBAudioMatrix>\n";

        beginTest ("Correction de la config : ASIO physique retire, horloge maitre, commandes actives");
        const auto fixedText = MatrixEngine::fixConfigForDiligence (xml);
        expect (! fixedText.contains ("AMDevice"));
        expect (! fixedText.contains ("<Child"));
        expect (fixedText.contains ("<CLOCKSlot uniq='CLOCK' master='1'"));
        expect (fixedText.contains ("status='1'") && fixedText.contains ("ip='127.0.0.1'"));
        expect (fixedText.contains ("VASIOSlot"));
        expect (juce::parseXML (fixedText) != nullptr);
        expectEquals (MatrixEngine::fixConfigForDiligence (fixedText), fixedText);   // deja corrigee : rien ne change

        beginTest ("Restauration des slots en ligne avec slots personnalisés (sans invalidation)");
        {
            MatrixModel sm;
            sm.loadDefaults();
            juce::StringArray sessionVbOnline { "VAIO1", "VASIO8", "VBANAUDIO1", "CUSTOM_SLOT_99" };
            juce::StringArray knownSuids;
            for (auto& sl : sm.getSlots())
                knownSuids.add (sl.suid);
            for (auto& suid : knownSuids)
                sm.setOnline (suid, sessionVbOnline.contains (suid));
            for (auto& suid : sessionVbOnline)
                sm.setOnline (suid, true);
            expect (sm.findSlot ("VAIO1") != nullptr && sm.findSlot ("VAIO1")->online);
            expect (sm.findSlot ("VAIO2") != nullptr && ! sm.findSlot ("VAIO2")->online);
            expect (sm.findSlot ("VASIO8") != nullptr && sm.findSlot ("VASIO8")->online);
            expect (sm.findSlot ("CUSTOM_SLOT_99") != nullptr && sm.findSlot ("CUSTOM_SLOT_99")->online);
        }

        beginTest ("Lecture des slots et des points");
        MatrixModel m;
        m.loadDefaults();
        expect (m.parseConfig (fixedText));
        auto* vaio7 = m.findSlot ("VAIO7");
        expect (vaio7 != nullptr && ! vaio7->online && vaio7->numIns == 8);
        auto* vasio = m.findSlot ("VASIO128");
        expect (vasio != nullptr && vasio->online && vasio->numOuts == 128);
        expect (m.hasPoint ("VAIO2", 1, "VASIO128", 3));
        expectEquals (m.setPoint ("VAIO2", 1, "VASIO128", 3, false), juce::String ("Point(VAIO2.IN[1], VASIO128.OUT[3]).Remove;"));
        expect (! m.hasPoint ("VAIO2", 1, "VASIO128", 3));

        beginTest ("Grille de Diligence ecrite dans la config avant le lancement");
        m.setPoint ("VAIO3", 1, "VAIO7", 1, true);
        m.setOnline ("VAIO7", true);
        const auto patched = MatrixEngine::withPatch (fixedText, m);
        expect (juce::parseXML (patched) != nullptr);
        expect (! patched.contains ("slotin='VAIO2'"));   // point retire de la grille : retire de la config
        expect (patched.contains ("<Point slotin='VAIO3' in='1' slotout='VAIO7' out='1' dBGain='0.00'"));
        expect (patched.contains ("<VAIOSlot uniq='VAIO7' online='1'"));
        MatrixModel back;
        expect (back.parseConfig (patched));
        expect (back.hasPoint ("VAIO3", 1, "VAIO7", 1) && back.getPoints().size() == 1);
        expectEquals (MatrixEngine::withPatch (patched, m), patched);   // deja a jour : rien ne change

        beginTest ("Horloge interne de VB-Matrix a la frequence de Diligence");
        {
            const juce::String orig = "<VBAudioMatrix>\n<CLOCKSlot uniq='CLOCK' master='0' name=\"Sync by Internal Clock\" ></CLOCKSlot>\n"
                                      "<AMDevice uniq='ASIO128' master='1' type='256' name=\"US-16x08 ASIO Driver\" >44100</AMDevice>\n</VBAudioMatrix>";
            MatrixEngine::setClockRate (0);
            const auto f1 = MatrixEngine::fixConfigForDiligence (orig);   // reprend la frequence du maitre retire
            expect (! f1.contains ("AMDevice"));
            expect (f1.contains ("master='1' name=\"Sync by Internal Clock\" >44100</CLOCKSlot>"), f1);
            MatrixEngine::setClockRate (48000);
            const auto f2 = MatrixEngine::fixConfigForDiligence (f1);
            expect (f2.contains (">48000</CLOCKSlot>"), f2);
            expectEquals (MatrixEngine::fixConfigForDiligence (f2), f2);   // stable
            const juce::String empty = "<VBAudioMatrix>\n<CLOCKSlot uniq='CLOCK' master='1' name=\"Sync by Internal Clock\" ></CLOCKSlot>\n</VBAudioMatrix>";
            expect (MatrixEngine::fixConfigForDiligence (empty).contains (">48000</CLOCKSlot>"));   // cas du PC de Tom
            expect (juce::parseXML (f2) != nullptr);

            beginTest ("Maitre d'horloge WDM pour VB-Matrix");
            MatrixEngine::setClockMaster ("Haut-parleurs (US-16x08)");
            const auto w1 = MatrixEngine::fixConfigForDiligence (orig);
            expect (! w1.contains ("ASIO128"), w1);
            expect (w1.contains ("<AMDevice uniq='WIN1.OUT' master='1' type='4'"), w1);
            expect (w1.contains ("name=\"Haut-parleurs (US-16x08)\""), w1);
            expect (w1.contains (">48000</AMDevice>"), w1);
            expect (w1.contains ("<CLOCKSlot uniq='CLOCK' master='0'"), w1);
            expectEquals (MatrixEngine::fixConfigForDiligence (w1), w1);   // stable : pas de relance en boucle
            expect (juce::parseXML (w1) != nullptr);
            MatrixEngine::setClockMaster ({});
            MatrixEngine::setClockRate (0);
        }

        beginTest ("Patch garde dans la session");
        MatrixModel s2;
        s2.loadDefaults();
        s2.replacePoints ({ { "VAIO1", 2, "VASIO64A", 5, -3.0f } });
        expect (s2.hasPoint ("VAIO1", 2, "VASIO64A", 5) && s2.findSlot ("VASIO64A") != nullptr);
        const auto* pt = s2.findPoint ("VAIO1", 2, "VASIO64A", 5);
        expect (pt != nullptr && std::abs (pt->dBGain - (-3.0f)) < 1.0e-4f);
        expect (s2.isSlotUsed ("VAIO1", true) && ! s2.isSlotUsed ("VAIO1", false));
        expect (s2.isSlotUsed ("VASIO64A", false) && ! s2.isSlotUsed ("VASIO64A", true));
        expect (s2.hasPointsInRange ("VAIO1", true, 1, 2) && ! s2.hasPointsInRange ("VAIO1", true, 3, 4));
        expect (s2.hasPointsInRange ("VASIO64A", false, 5, 6) && ! s2.hasPointsInRange ("VASIO64A", false, 1, 4));
    }
};

static FxChainTests fxChainTests;

int main()
{
    juce::ScopedJuceInitialiser_GUI init;   // nécessaire pour MessageManager (MidiMapper)
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    for (auto* category : { "DSP", "Routage", "MIDI", "Moteur", "Interface" })
        runner.runTestsInCategory (category);

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        for (auto& msg : runner.getResult (i)->messages)
            std::cout << "  ! " << runner.getResult (i)->unitTestName << " / " << runner.getResult (i)->subcategoryName << " : " << msg << "\n";
    }

    std::cout << (failures == 0 ? "\nTOUS LES TESTS PASSENT\n" : "\nECHECS : " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}
static MatrixConfigTests matrixConfigTests;

struct VbanTests : public juce::UnitTest
{
    VbanTests() : juce::UnitTest ("VBAN natif", "Routage") {}

    void runTest() override
    {
        using namespace diligence;
        beginTest ("Paquet : construction puis lecture");
        float l[4] = { 0.0f, 0.5f, -0.5f, 1.0f }, r[4] = { 0.25f, -0.25f, 0.0f, -1.0f };
        juce::MemoryBlock pkt;
        expect (Vban::buildPacket (pkt, "Stream1", 48000, l, r, 4, 7));
        Vban::Packet p;
        expect (Vban::parsePacket (pkt.getData(), (int) pkt.getSize(), p));
        expectEquals (p.stream, juce::String ("Stream1"));
        expectEquals (p.sampleRate, 48000);
        expectEquals (p.numSamples, 4);
        expectEquals (p.numChannels, 2);
        expectEquals ((int) p.counter, 7);
        float ol[4], orr[4];
        expectEquals (Vban::decodeStereo (p, ol, orr, 4), 4);
        for (int i = 0; i < 4; ++i)
            expect (std::abs (ol[i] - l[i]) < 0.001f && std::abs (orr[i] - r[i]) < 0.001f);

        beginTest (fr ("Paquets invalides refusés"));
        expect (! Vban::buildPacket (pkt, "x", 12345, l, r, 4, 0));
        uint8_t junk[40] {};
        expect (! Vban::parsePacket (junk, 40, p));
        auto* b = static_cast<uint8_t*> (pkt.getData());
        Vban::buildPacket (pkt, "x", 44100, l, r, 4, 0);
        b = static_cast<uint8_t*> (pkt.getData());
        b[4] |= 0x20;   // sous-protocole série : pas de l'audio
        expect (! Vban::parsePacket (pkt.getData(), (int) pkt.getSize(), p));

        beginTest (fr ("Noms de points d'accès"));
        Vban::Endpoint e;
        expect (Vban::Endpoint::parse ("VBAN IN  :6980/*", e) && e.input && e.port == 6980 && e.stream == "*");
        expect (Vban::Endpoint::parse ("VBAN OUT 192.168.1.20:6981/Casque", e) && ! e.input && e.host == "192.168.1.20" && e.port == 6981 && e.stream == "Casque");
        expect (! Vban::Endpoint::parse ("Haut-parleurs", e));
        expectEquals (e.name(), juce::String ("VBAN OUT 192.168.1.20:6981/Casque"));
    }
};
static VbanTests vbanTests;

struct AsioShareTests : public juce::UnitTest
{
    AsioShareTests() : juce::UnitTest ("Diligence ASIO (pont DAW)", "Moteur") {}

    void runTest() override
    {
        using namespace diligence;
        beginTest (fr ("Mémoire partagée DAW <-> Diligence"));
        asioshare::Mapping m1, m2;
        expect (m1.createOrOpen (true));
        expect (m2.createOrOpen (false));
        auto* h1 = m1.header();
        auto* h2 = m2.header();
        expect (h1 != nullptr && h2 != nullptr);

        std::vector<float> inL (256), inR (256), outL (256), outR (256);
        for (int i = 0; i < 256; ++i)
        {
            inL[(size_t) i] = std::sin ((float) i * 0.05f);
            inR[(size_t) i] = -inL[(size_t) i];
        }
        asioshare::PairReader reader;
        reader.pos = h1->fromDaw[0].writePos.load();
        reader.started = true;
        asioshare::writePair (h1->fromDaw[0], asioshare::fromDawData (h1, 0), inL.data(), inR.data(), 256);
        expectEquals (reader.readExact (h2->fromDaw[0], asioshare::fromDawData (h2, 0), outL.data(), outR.data(), 256, 256), 256);
        expectWithinAbsoluteError (outL[10], inL[10], 1.0e-5f);
        expectWithinAbsoluteError (outR[10], inR[10], 1.0e-5f);

        beginTest (fr ("Noms des points d'accès DAW"));
        const auto ins = DawBridge::listDevices (true);
        const auto outs = DawBridge::listDevices (false);
        expectEquals (ins.size(), 4);
        expectEquals (outs.size(), 4);
        bool dir = false;
        int pair = -1;
        expect (DawBridge::parseEndpoint (ins[2], dir, pair) && dir && pair == 2);
        expect (DawBridge::parseEndpoint (outs[1], dir, pair) && ! dir && pair == 1);

        beginTest (fr ("Flux audio continu DawBridge -> ClockBridge"));
        ClockBridge dawClock;
        DawBridge::Session session (dawClock, true, 0, 48000.0, 128);
        expect (session.start());
        h1->dawSampleRate.store (48000, std::memory_order_relaxed);
        h1->dawBlockSize.store (128, std::memory_order_relaxed);
        h1->dawActive.store (1, std::memory_order_release);

        float peakOut = 0.0f;
        std::vector<float> blkL (128), blkR (128), pullL (128), pullR (128);
        for (int b = 0; b < 40; ++b)
        {
            for (int i = 0; i < 128; ++i)
            {
                blkL[(size_t) i] = 0.5f * std::sin ((float) (b * 128 + i) * 0.08f);
                blkR[(size_t) i] = -blkL[(size_t) i];
            }
            asioshare::writePair (h1->fromDaw[0], asioshare::fromDawData (h1, 0), blkL.data(), blkR.data(), 128);
            juce::Thread::sleep (2);
            dawClock.pull (pullL.data(), pullR.data(), 128);
            for (int i = 0; i < 128; ++i)
                peakOut = juce::jmax (peakOut, std::abs (pullL[(size_t) i]));
        }
        h1->dawActive.store (0, std::memory_order_release);
        session.stop();
        expect (peakOut > 0.25f, "Aucun signal recu via DawBridge (peak=" + juce::String (peakOut) + ")");
    }
};
static AsioShareTests asioShareTests;

#include "../Source/Core/AutoUpdater.h"
#include <juce_cryptography/juce_cryptography.h>

struct AutoUpdaterTests : public juce::UnitTest
{
    AutoUpdaterTests() : juce::UnitTest ("Mises a jour", "Moteur") {}

    void runTest() override
    {
        using namespace diligence;

        beginTest ("Comparaison de versions");
        expect (AutoUpdater::isNewerVersion ("v0.20.3", "0.20.2"));
        expect (AutoUpdater::isNewerVersion ("0.21.0", "0.20.9"));
        expect (AutoUpdater::isNewerVersion ("1.0.0", "0.99.99"));
        expect (AutoUpdater::isNewerVersion ("0.20.10", "0.20.2"));
        expect (! AutoUpdater::isNewerVersion ("0.20.2", "0.20.2"));
        expect (! AutoUpdater::isNewerVersion ("v0.20.1", "0.20.2"));
        expect (! AutoUpdater::isNewerVersion ("0.19.9", "0.20.0"));

        beginTest ("Lecture JSON GitHub Release");
        const juce::String sample = R"json({
            "tag_name": "v0.21.0",
            "html_url": "https://github.com/TakDai/Diligence/releases/tag/v0.21.0",
            "body": "## Nouveautes\n- Mise a jour auto",
            "assets": [
                { "name": "Piege.exe", "browser_download_url": "https://example.com/Diligence-Setup-0.21.0.exe", "size": 1 },
                { "name": "SHA256SUMS", "browser_download_url": "https://github.com/TakDai/Diligence/releases/download/v0.21.0/SHA256SUMS", "size": 128 },
                { "name": "Diligence-Setup-0.21.0.exe", "browser_download_url": "https://github.com/TakDai/Diligence/releases/download/v0.21.0/Diligence-Setup-0.21.0.exe", "size": 12345678 }
            ]
        })json";
        AutoUpdater::ReleaseInfo info;
        expect (AutoUpdater::parseReleaseJson (sample, info));
        expectEquals (info.version, juce::String ("0.21.0"));
        expectEquals (info.tagName, juce::String ("v0.21.0"));
        expectEquals (info.installerName, juce::String ("Diligence-Setup-0.21.0.exe"));
        expectEquals (info.installerUrl, juce::String ("https://github.com/TakDai/Diligence/releases/download/v0.21.0/Diligence-Setup-0.21.0.exe"));
        expectEquals (info.installerSize, (juce::int64) 12345678);
        expectEquals (info.checksumsUrl, juce::String ("https://github.com/TakDai/Diligence/releases/download/v0.21.0/SHA256SUMS"));

        beginTest (fr ("Origine des téléchargements (#6)"));
        expect (AutoUpdater::isTrustedDownloadUrl ("https://github.com/TakDai/Diligence/releases/download/v1.0.0/Diligence-Setup-1.0.0.exe"));
        expect (! AutoUpdater::isTrustedDownloadUrl ("http://github.com/TakDai/Diligence/releases/download/v1.0.0/x.exe"));
        expect (! AutoUpdater::isTrustedDownloadUrl ("https://github.com/Autre/Diligence/releases/download/v1.0.0/x.exe"));
        expect (! AutoUpdater::isTrustedDownloadUrl ("https://github.com/TakDai/Diligence/releases/download/../../x.exe"));
        expect (! AutoUpdater::isTrustedDownloadUrl ("https://github.com/TakDai/Diligence/releases/download/@evil.com/x.exe"));

        beginTest (fr ("Lecture du fichier SHA256SUMS"));
        const juce::String hash = "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08";
        const juce::String sums = "0000  autre.exe\n" + hash.toUpperCase() + "  Diligence-Setup-0.21.0.exe\r\n" + hash + " *binaire.exe";
        expectEquals (AutoUpdater::findChecksum (sums, "Diligence-Setup-0.21.0.exe"), hash);
        expectEquals (AutoUpdater::findChecksum (sums, "binaire.exe"), hash);
        expect (AutoUpdater::findChecksum (sums, "absent.exe").isEmpty());
        expect (AutoUpdater::findChecksum (sums, "autre.exe").isEmpty());
        expectEquals (juce::SHA256 (juce::String ("test").toRawUTF8(), 4).toHexString(), hash);
        expect (! AutoUpdater::parseReleaseJson ("not json", info));

        beginTest (fr ("Pré-versions et canal bêta (#14)"));
        expect (AutoUpdater::isNewerVersion ("1.0.0", "1.0.0-beta.3"));
        expect (! AutoUpdater::isNewerVersion ("1.0.0-beta.3", "1.0.0"));
        expect (AutoUpdater::isNewerVersion ("v1.0.0-beta.10", "1.0.0-beta.9"));
        expect (AutoUpdater::isNewerVersion ("1.0.0-rc.1", "1.0.0-beta.4"));
        expect (AutoUpdater::isNewerVersion ("1.0.0-beta.1", "0.20.6"));
        expect (! AutoUpdater::isNewerVersion ("1.0.0-beta.2", "1.0.0-beta.2"));

        const juce::String list = R"json([
            { "tag_name": "v1.0.0-beta.2", "prerelease": true,  "draft": false, "assets": [] },
            { "tag_name": "v1.1.0",        "prerelease": false, "draft": true,  "assets": [] },
            { "tag_name": "v0.20.6",       "prerelease": false, "draft": false, "assets": [] },
            { "tag_name": "v1.0.0-beta.1", "prerelease": true,  "draft": false, "assets": [] }
        ])json";
        expect (AutoUpdater::parseReleaseListJson (list, true, info));
        expectEquals (info.version, juce::String ("1.0.0-beta.2"));
        expect (AutoUpdater::parseReleaseListJson (list, false, info));
        expectEquals (info.version, juce::String ("0.20.6"));
        expect (! AutoUpdater::parseReleaseListJson ("{}", true, info));
    }
};
static AutoUpdaterTests autoUpdaterTests;

//==============================================================================
#include "../Source/Devices/ProfileRegistry.h"

/** Profils d'interfaces : lecture du JSON, validation, fichiers du dépôt (chaque profil proposé passe ici dans la CI). */
struct ProfileTests : public juce::UnitTest
{
    ProfileTests() : juce::UnitTest ("Profils d'interfaces", "Moteur") {}

    void runTest() override
    {
        using namespace diligence;

        beginTest (fr ("Tous les profils du dossier profiles/ sont valides"));
        ProfileRegistry registry;
        juce::StringArray errors;
        const juce::File folder (DILIGENCE_PROFILES_DIR);
        const int loaded = registry.loadFolder (folder, errors);
        for (auto& e : errors)
            logMessage ("Profil invalide : " + e);
        expect (errors.isEmpty());
        expectGreaterThan (loaded, 0);

        beginTest (fr ("Le profil JSON de la TASCAM reprend le profil intégré"));
        const auto& builtIn = getTascamUS16x08Profile();
        const auto* fromFile = registry.findById (builtIn.id);
        expect (fromFile != nullptr);
        if (fromFile != nullptr)
        {
            expectEquals (fromFile->numInputs(), builtIn.numInputs());
            expectEquals (fromFile->numOutputs(), builtIn.numOutputs());
            for (int i = 0; i < builtIn.numInputs(); ++i)
                expectEquals (fromFile->inputs[i].name, builtIn.inputs[i].name);
            expectEquals (fromFile->status, juce::String ("verified"));
            expect (fromFile->matchesDeviceName ("US-16x08 ASIO"));
        }

        beginTest (fr ("Recherche par nom de pilote : le dernier profil chargé gagne"));
        expect (registry.findForDevice ("Focusrite USB ASIO") == nullptr);
        DeviceProfile custom = builtIn;
        custom.displayName = "TASCAM perso";
        registry.add (custom);
        expectEquals (registry.findForDevice ("US-16x08 ASIO")->displayName, juce::String ("TASCAM perso"));
        expectEquals (registry.getAll().size(), loaded);   // même id : remplacé, pas ajouté

        beginTest (fr ("Export puis relecture d'un profil"));
        DeviceProfile back;
        juce::String error;
        expect (ProfileRegistry::parse (juce::JSON::parse (juce::JSON::toString (ProfileRegistry::toJson (builtIn))), back, error), error);
        expectEquals (back.numInputs(), builtIn.numInputs());
        expectEquals (back.inputs[8].connector, builtIn.inputs[8].connector);
        expectEquals (back.defaultMasterOutputLeft, builtIn.defaultMasterOutputLeft);

        beginTest (fr ("Profils invalides refusés avec une explication"));
        auto rejects = [&] (const char* json)
        {
            DeviceProfile p;
            juce::String why;
            const bool ok = ProfileRegistry::parse (juce::JSON::parse (juce::String (json)), p, why);
            expect (! ok, juce::String ("accepté à tort : ") + json);
            expect (why.isNotEmpty());
        };
        rejects (R"({"schema":2,"id":"a","name":"A","match":{"asio":["Abc"]},"inputs":[{"name":"In"}],"outputs":[{"name":"Out"}]})");
        rejects (R"({"schema":1,"id":"Pas Valide","name":"A","match":{"asio":["Abc"]},"inputs":[{"name":"In"}],"outputs":[{"name":"Out"}]})");
        rejects (R"({"schema":1,"id":"a","name":"A","match":{"asio":["ab"]},"inputs":[{"name":"In"}],"outputs":[{"name":"Out"}]})");
        rejects (R"({"schema":1,"id":"a","name":"A","match":{"asio":["Abc"]},"inputs":[],"outputs":[{"name":"Out"}]})");
        rejects (R"({"schema":1,"id":"a","name":"A","match":{"asio":["Abc"]},"inputs":[{"name":"In"}],"outputs":[{"name":"L"},{"name":"R"}],"masterOutput":1})");
        rejects (R"({"schema":1,"id":"a","name":"A","match":{"asio":["Abc"]},"inputs":[{"name":"In"}],"outputs":[{"name":"Out"}],"status":"parfait"})");
        rejects ("pas du json");
    }
};
static ProfileTests profileTests;


//==============================================================================
#include "../Source/Core/SessionMigration.h"

/** Sessions enregistrées avec un autre nombre de voies (interfaces à plus de 16 entrées, #9). */
struct StripCountMigrationTests : public juce::UnitTest
{
    StripCountMigrationTests() : juce::UnitTest ("Sessions et nombre de voies", "Moteur") {}

    static juce::var route (int src, int dst)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("src", src);
        o->setProperty ("dst", dst);
        o->setProperty ("gain", 1.0f);
        o->setProperty ("mono", true);
        return juce::var (o);
    }

    void runTest() override
    {
        using namespace diligence;
        const int firstInput = 2 + AudioEngine::numBuses * 2 + AudioEngine::numExtIns * 2;

        beginTest (fr ("16 voies vers 24 : les tranches glissent, le reste ne bouge pas"));
        juce::Array<juce::var> list { route (3, 0), route (firstInput + 5, 1), route (firstInput + 16 + 2, 2) };
        auto out = SessionMigration::remapMatrixForStripCount (juce::var (list), 16, 24);
        expectEquals (out.size(), 3);
        expectEquals ((int) out[0]["src"], 3);                       // bus : inchangé
        expectEquals ((int) out[1]["src"], firstInput + 5);          // entrée directe 6 : inchangée
        expectEquals ((int) out[2]["src"], firstInput + 24 + 2);     // tranche 3 : après les 24 entrées
        expect ((bool) out[2]["mono"]);                              // options de l'envoi gardées

        beginTest (fr ("24 voies vers 16 : les voies absentes sont abandonnées"));
        juce::Array<juce::var> wide { route (firstInput + 20, 0), route (firstInput + 24 + 1, 1), route (firstInput + 24 + 20, 2) };
        out = SessionMigration::remapMatrixForStripCount (juce::var (wide), 24, 16);
        expectEquals (out.size(), 1);
        expectEquals ((int) out[0]["src"], firstInput + 16 + 1);

        beginTest (fr ("Même nombre de voies : rien ne change"));
        out = SessionMigration::remapMatrixForStripCount (juce::var (list), 16, 16);
        expectEquals ((int) out[2]["src"], firstInput + 16 + 2);
    }
};
static StripCountMigrationTests stripCountMigrationTests;


//==============================================================================
/** Fichiers de traduction (Resources/lang) : chaque ligne se lit, et la traduction garde la forme du texte d'origine. */
struct TranslationFileTests : public juce::UnitTest
{
    TranslationFileTests() : juce::UnitTest ("Traductions", "Interface") {}

    static int count (const juce::String& s, const juce::String& what)
    {
        int n = 0;
        for (int i = s.indexOf (what); i >= 0; i = s.indexOf (i + what.length(), what))
            ++n;
        return n;
    }

    void runTest() override
    {
        for (auto& file : juce::File (DILIGENCE_LANG_DIR).findChildFiles (juce::File::findFiles, false, "*.txt"))
        {
            beginTest (file.getFileName());
            const juce::LocalisedStrings strings (file, false);
            expect (strings.getLanguageName().isNotEmpty(), "ligne « language: » absente");
            const auto& map = strings.getMappings();
            expect (map.size() > 100, "fichier presque vide");
            for (int i = 0; i < map.size(); ++i)
            {
                const auto src = map.getAllKeys()[i], dst = map.getAllValues()[i];
                const auto what = file.getFileName() + " : " + src;
                // Typographie française : « : », « ; », « ? » et les guillemets « » prennent une espace qui disparaît
                // dans d'autres langues (« : non branché » → ": not connected", « Enregistrer « » → "Save “").
                bool leadOk = src.startsWithChar (' ') == dst.startsWithChar (' ');
                for (auto* p : { " :", " ;", " ?", " !", " \xc2\xbb" })
                    leadOk = leadOk || src.startsWith (juce::String::fromUTF8 (p));
                const bool trailOk = src.endsWithChar (' ') == dst.endsWithChar (' ')
                                     || src.endsWith (juce::String::fromUTF8 ("\xc2\xab "));
                expect (leadOk, "espace de début différent : " + what);
                expect (trailOk, "espace de fin différent : " + what);
                expectEquals (count (dst, "\n"), count (src, "\n"), "retours à la ligne différents : " + what);
            }
        }
    }
};
static TranslationFileTests translationFileTests;

//==============================================================================
struct VbanFilterTests : public juce::UnitTest
{
    VbanFilterTests() : juce::UnitTest ("VBAN Whitelist / Blacklist", "Reseau") {}

    void runTest() override
    {
        using namespace diligence;

        beginTest ("Listes vides = tout autorise");
        expect (Vban::isPacketAllowed ("192.168.1.50", "Stream1", {}, {}));

        beginTest ("Whitelist IP exacte, wildcard et nom de flux");
        const juce::StringArray wl { "192.168.1.*", "10.0.0.5", "ObsMic" };
        expect (Vban::isPacketAllowed ("192.168.1.42", "Music", wl, {}));
        expect (Vban::isPacketAllowed ("10.0.0.5", "Other", wl, {}));
        expect (Vban::isPacketAllowed ("172.16.0.9", "ObsMic", wl, {}));
        expect (! Vban::isPacketAllowed ("172.16.0.9", "Unknown", wl, {}));

        beginTest ("Blacklist prioritaire sur Whitelist");
        const juce::StringArray bl { "192.168.1.99", "SpamStream" };
        expect (! Vban::isPacketAllowed ("192.168.1.99", "ObsMic", wl, bl));
        expect (! Vban::isPacketAllowed ("192.168.1.42", "SpamStream", wl, bl));
        expect (Vban::isPacketAllowed ("192.168.1.42", "ObsMic", wl, bl));
    }
};
static VbanFilterTests vbanFilterTests;
