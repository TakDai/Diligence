#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

namespace diligence
{

/**
    Pont audio stéréo entre deux horloges différentes (ex. ASIO de la TASCAM ↔ WASAPI de
    VB-Cable, ou capture d'une appli Windows → ASIO).

    - Un seul thread écrit (push), un seul thread lit (pull) : FIFO sans verrou.
    - Le lecteur rééchantillonne en continu (interpolation de Lagrange) avec un ratio
      corrigé selon le remplissage de la FIFO : les deux horloges peuvent dériver
      (quelques ppm) sans craquement ni dérive de latence.
    - En cas de manque, sortie silencieuse puis ré-amorçage à la latence cible.
*/
class ClockBridge
{
public:
    /**
        @param writerRate  fréquence nominale du côté qui écrit
        @param readerRate  fréquence nominale du côté qui lit
        @param maxBlock    plus gros bloc demandé d'un côté ou de l'autre
        @param targetFrames latence visée dans la FIFO (en échantillons côté écriture)
    */
    void prepare (double writerRate, double readerRate, int maxBlock, int targetFrames)
    {
        prepared = false;   // appeler uniquement quand les deux threads sont arrêtés
        const int capacity = juce::nextPowerOfTwo (juce::jmax (targetFrames * 4, maxBlock * 8, 4096));
        fifo.setTotalSize (capacity);
        fifo.reset();
        storage.setSize (2, capacity);
        storage.clear();
        scratch.setSize (2, maxBlock * 4 + 64);
        readerRateHz = readerRate;
        activeRatio = writerRate / readerRate;          // échantillons lus en entrée par échantillon produit
        pendingRatio.store (activeRatio);
        target = juce::jmax (64, targetFrames);
        maxPull = maxBlock;
        correction = 0.0;
        primed = false;
        for (auto& i : interp) i.reset();
        flushPending.store (false);
        underruns = 0;
        overflows = 0;
        prepared = true;
    }

    bool isPrepared() const noexcept { return prepared; }

    /**
        Change la fréquence de l'écrivain pendant que le son tourne (flux VBAN qui passe de 48 à 96 kHz…).
        Sans réallocation : utilisable depuis le thread écrivain alors que le lecteur tourne.
        Les échantillons déjà en attente ont été écrits à l'ancienne fréquence : le lecteur les jette au prochain
        pull puis se ré-amorce (court silence plutôt qu'un passage joué trop aigu ou trop grave).
    */
    void setWriterRate (double writerRate) noexcept
    {
        if (writerRate > 0.0 && readerRateHz > 0.0)
        {
            // Le lecteur ne prend le nouveau ratio qu'en vidant la FIFO : jamais d'ancien audio au nouveau ratio.
            pendingRatio.store (writerRate / readerRateHz, std::memory_order_relaxed);
            flushPending.store (true, std::memory_order_release);
        }
    }

    /** Côté écriture. Les échantillons qui ne rentrent pas sont perdus (compteur overflows). */
    void push (const float* left, const float* right, int n) noexcept
    {
        if (! prepared) return;
        const auto scope = fifo.write (juce::jmin (n, fifo.getFreeSpace()));
        if (scope.blockSize1 + scope.blockSize2 < n)
            overflows.fetch_add (1, std::memory_order_relaxed);

        auto copy = [&] (int start, int size, int offset)
        {
            if (size <= 0) return;
            storage.copyFrom (0, start, left + offset, size);
            storage.copyFrom (1, start, right != nullptr ? right + offset : left + offset, size);
        };
        copy (scope.startIndex1, scope.blockSize1, 0);
        copy (scope.startIndex2, scope.blockSize2, scope.blockSize1);
    }

    /** Côté lecture : produit exactement n échantillons (silence si pas assez de données). */
    void pull (float* left, float* right, int n) noexcept
    {
        if (! prepared || n > maxPull)
        {
            juce::FloatVectorOperations::clear (left, n);
            juce::FloatVectorOperations::clear (right, n);
            return;
        }

        if (flushPending.exchange (false, std::memory_order_acquire))
        {
            activeRatio = pendingRatio.load (std::memory_order_relaxed);
            // Tout ce qui est prêt maintenant a été écrit avant (ou juste après) le changement de fréquence.
            fifo.finishedRead (fifo.getNumReady());
            for (auto& i : interp) i.reset();
            correction = 0.0;
            primed = false;
        }

        const int available = fifo.getNumReady();

        if (! primed)
        {
            if (available < target)
            {
                juce::FloatVectorOperations::clear (left, n);
                juce::FloatVectorOperations::clear (right, n);
                return;
            }
            primed = true;
        }

        // Correction lente du ratio : ±0,5 % max, proportionnelle à l'écart au remplissage cible.
        const double error = (double) (available - target) / (double) target;
        correction += 0.002 * (juce::jlimit (-1.0, 1.0, error) * 0.005 - correction);
        const double ratio = activeRatio * (1.0 + correction);

        const int needed = (int) std::ceil (n * ratio) + 4;
        if (available < needed)
        {
            underruns.fetch_add (1, std::memory_order_relaxed);
            primed = false;
            juce::FloatVectorOperations::clear (left, n);
            juce::FloatVectorOperations::clear (right, n);
            return;
        }

        // Copie (sans consommer) des échantillons nécessaires, puis interpolation.
        const int toPeek = juce::jmin (needed, scratch.getNumSamples());
        {
            int start1, size1, start2, size2;
            fifo.prepareToRead (toPeek, start1, size1, start2, size2);
            for (int ch = 0; ch < 2; ++ch)
            {
                if (size1 > 0) scratch.copyFrom (ch, 0, storage, ch, start1, size1);
                if (size2 > 0) scratch.copyFrom (ch, size1, storage, ch, start2, size2);
            }
        }

        const int used = interp[0].process (ratio, scratch.getReadPointer (0), left, n);
        interp[1].process (ratio, scratch.getReadPointer (1), right, n);
        fifo.finishedRead (juce::jmin (used, toPeek));
    }

    int getFill() const noexcept            { return fifo.getNumReady(); }
    int getTarget() const noexcept          { return target; }
    int getUnderruns() const noexcept       { return underruns.load(); }
    int getOverflows() const noexcept       { return overflows.load(); }
    double getCorrectionPpm() const noexcept { return correction * 1.0e6; }

private:
    juce::AbstractFifo fifo { 4096 };
    juce::AudioBuffer<float> storage, scratch;
    juce::LagrangeInterpolator interp[2];
    std::atomic<double> pendingRatio { 1.0 };   // posé par l'écrivain (setWriterRate)
    double activeRatio = 1.0;                    // lecteur seulement
    std::atomic<bool> flushPending { false };
    double readerRateHz = 48000.0, correction = 0.0;
    int target = 512, maxPull = 0;
    bool primed = false;
    std::atomic<bool> prepared { false };
    std::atomic<int> underruns { 0 }, overflows { 0 };
};

} // namespace diligence
