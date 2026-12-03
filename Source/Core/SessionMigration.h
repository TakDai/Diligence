#pragma once

#include "../Audio/AudioEngine.h"

namespace diligence::SessionMigration
{

/**
Recale les sources « entrée directe » et « tranche » d'une matrice enregistrée avec oldStrips voies
sur la disposition actuelle à newStrips voies (les voies en trop sont abandonnées). Voir #9.
*/
inline juce::var remapMatrixForStripCount (const juce::var& matrixList, int oldStrips, int newStrips)
{
    if (! matrixList.isArray() || oldStrips == newStrips || oldStrips <= 0)
        return matrixList;

    // Sources : [Master][Bus][Entrées externes][Entrées directes 0..N-1][Tranches 0..N-1]
    const int firstInput = 2 + AudioEngine::numBuses * 2 + AudioEngine::numExtIns * 2;
    juce::Array<juce::var> out;
    for (auto& item : *matrixList.getArray())
    {
        int s = (int) item["src"];
        if (s >= firstInput)
        {
            const int rel = s - firstInput;
            const bool isStrip = rel >= oldStrips;
            const int ch = isStrip ? rel - oldStrips : rel;
            if (ch >= newStrips)
                continue;   // voie absente de la nouvelle console
            s = firstInput + (isStrip ? newStrips : 0) + ch;
        }
        auto* o = item.getDynamicObject() != nullptr ? item.getDynamicObject()->clone().release() : new juce::DynamicObject();
        o->setProperty ("src", s);
        out.add (juce::var (o));
    }
    return out;
}

} // namespace diligence::SessionMigration
