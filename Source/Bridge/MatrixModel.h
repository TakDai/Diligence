#pragma once

#include <juce_core/juce_core.h>
#include <vector>

namespace diligence
{

/**
    Modèle de la matrice VB-Matrix (Coconut) tel que Diligence l'affiche :
    les « slots » (VAIO1..8, VASIO ASIO8…ASIO512, ASIO de l'interface…) avec leurs canaux,
    et les points In → Out entre n'importe quels canaux.

    Lu depuis la config de VB-Matrix (%APPDATA%\VBAudioMatrixCoconut_Default.xml), modifié par la grille,
    et traduit en commandes VBAN-TEXT : « Point(VAIO2.IN[1], ASIO128.OUT[3]).dBGain = 0.0; » / « .Remove; »,
    « Slot(VAIO7).Online = 1; ».
*/
class MatrixModel
{
public:
    struct Slot
    {
        juce::String suid;       // identifiant VB-Matrix : VAIO1, ASIO128…
        juce::String label;      // nom affiché
        int numIns = 0, numOuts = 0;
        bool online = false;
    };

    struct Point
    {
        juce::String slotIn;  int in = 1;     // canaux comptés à partir de 1, comme VB-Matrix
        juce::String slotOut; int out = 1;
        float dBGain = 0.0f;
        bool operator== (const Point& o) const noexcept
        {
            return slotIn == o.slotIn && in == o.in && slotOut == o.slotOut && out == o.out;
        }
    };

    /** Slots connus sans config : VAIO1..8 (8 canaux) et les VASIO de Coconut. */
    void loadDefaults();

    /** Lit slots et points dans le texte XML de la config VB-Matrix. Renvoie vrai si quelque chose a été lu. */
    bool parseConfig (const juce::String& xmlText);

    const std::vector<Slot>& getSlots() const noexcept    { return slots; }
    const Slot* findSlot (const juce::String& suid) const;
    void setOnline (const juce::String& suid, bool online);

    bool hasPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out) const;
    const Point* findPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out) const;
    bool isSlotUsed (const juce::String& suid, bool asInput) const;
    bool hasPointsInRange (const juce::String& suid, bool asInput, int ch1, int ch2) const;
    /** Ajoute / retire un point ; renvoie la commande VBAN-TEXT correspondante. */
    juce::String setPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out, bool on, float dBGain = 0.0f);
    /** Nombre de points entre deux plages de canaux (pour les slots repliés). */
    int countPoints (const juce::String& slotIn, int in1, int in2, const juce::String& slotOut, int out1, int out2) const;
    const std::vector<Point>& getPoints() const noexcept  { return points; }
    /** Remplace tous les points (patch gardé dans la session de Diligence) ; les slots cités sont ajoutés. */
    void replacePoints (const std::vector<Point>& newPoints);

    static juce::String pointCommand (const Point& p, bool on);
    static juce::String onlineCommand (const juce::String& suid, bool online);

    /** Nombre de canaux d'après le nom quand la config ne le dit pas : VAIO = 8, ASIO128 = 128… */
    static int channelsFromName (const juce::String& suid);
    static juce::String labelFor (const juce::String& suid);

private:
    Slot& getOrAdd (const juce::String& suid);

    std::vector<Slot> slots;
    std::vector<Point> points;
};

} // namespace diligence
