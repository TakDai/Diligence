#include "MatrixModel.h"

namespace diligence
{

namespace
{
    juce::String attr (const juce::XmlElement& e, std::initializer_list<const char*> names)
    {
        for (int i = 0; i < e.getNumAttributes(); ++i)
            for (auto* n : names)
                if (e.getAttributeName (i).equalsIgnoreCase (n))
                    return e.getAttributeValue (i);
        return {};
    }

    bool looksLikeSuid (const juce::String& s)
    {
        for (auto* meta : { "VBAN", "VBANConfiguration", "VBANStreamIn", "VBANStreamOut",
                            "VBANDataIn", "VBANDataOut", "VBANCommandIn", "VBANCommandOut",
                            "VBANFrameIn", "VBANFrameOut" })
            if (s.equalsIgnoreCase (meta))
                return false;
        for (auto* p : { "VAIO", "ASIO", "VBAN", "WDM", "KS", "MME", "VASIO", "WAVE" })
            if (s.startsWithIgnoreCase (p) && s.length() <= 16 && s.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-"))
                return true;
        return false;
    }
}

int MatrixModel::channelsFromName (const juce::String& suid)
{
    if (suid.startsWithIgnoreCase ("VAIO"))
        return 8;
    const auto digits = suid.retainCharacters ("0123456789");
    const int n = digits.getIntValue();
    return n > 0 && n <= 512 ? n : 2;
}

juce::String MatrixModel::labelFor (const juce::String& suid)
{
    if (suid.startsWithIgnoreCase ("VAIO"))
        return "VBMatrix " + suid.substring (4);
    if (suid.startsWithIgnoreCase ("VASIO"))
        return "VASIO-" + suid.substring (5);
    return suid;
}

void MatrixModel::loadDefaults()
{
    slots.clear();
    points.clear();
    for (int i = 1; i <= 8; ++i)
        getOrAdd ("VAIO" + juce::String (i)).online = true;
    // VASIO de Coconut (vérifié dans VBAudioMatrixCoconut_Default.xml) ; hors ligne tant que la config ne dit pas le contraire
    for (auto* s : { "VASIO8", "VASIO32", "VASIO64A", "VASIO64B", "VASIO128", "VASIO256A", "VASIO256B", "VASIO512" })
        getOrAdd (s);
}

MatrixModel::Slot& MatrixModel::getOrAdd (const juce::String& suid)
{
    for (auto& s : slots)
        if (s.suid.equalsIgnoreCase (suid))
            return s;
    Slot s;
    s.suid = suid;
    s.label = labelFor (suid);
    s.numIns = s.numOuts = channelsFromName (suid);
    slots.push_back (s);
    return slots.back();
}

const MatrixModel::Slot* MatrixModel::findSlot (const juce::String& suid) const
{
    for (auto& s : slots)
        if (s.suid.equalsIgnoreCase (suid))
            return &s;
    return nullptr;
}

void MatrixModel::setOnline (const juce::String& suid, bool online)
{
    getOrAdd (suid).online = online;
}

bool MatrixModel::parseConfig (const juce::String& xmlText)
{
    auto xml = juce::parseXML (xmlText);
    if (xml == nullptr)
        return false;

    bool any = false;
    std::vector<Point> found;
    std::function<void (const juce::XmlElement&)> walk = [&] (const juce::XmlElement& e)
    {
        if (e.getTagName().equalsIgnoreCase ("Point"))
        {
            Point p;
            p.slotIn = attr (e, { "slotin" });
            p.slotOut = attr (e, { "slotout" });
            p.in = attr (e, { "in" }).getIntValue();
            p.out = attr (e, { "out" }).getIntValue();
            p.dBGain = attr (e, { "dBGain", "gain" }).getFloatValue();
            if (p.slotIn.isNotEmpty() && p.slotOut.isNotEmpty() && p.in > 0 && p.out > 0)
            {
                getOrAdd (p.slotIn);
                getOrAdd (p.slotOut);
                found.push_back (p);
                any = true;
            }
        }
        else
        {
            // un slot : un attribut suid (ou name / id) qui ressemble à VAIO1, ASIO128…
            auto suid = attr (e, { "uniq", "suid", "slotid" });
            if (suid.isEmpty() && (e.getTagName().containsIgnoreCase ("slot") || e.getTagName().containsIgnoreCase ("device")))
                suid = attr (e, { "name", "id" });
            if (suid.isEmpty() && looksLikeSuid (e.getTagName()))
                suid = e.getTagName();
            if (looksLikeSuid (suid))
            {
                auto& s = getOrAdd (suid);
                const auto ins = attr (e, { "nbin", "nbinput", "nbinputs", "nin", "inputs", "nbchin", "nbchannelin", "nbi" }).getIntValue();
                const auto outs = attr (e, { "nbout", "nboutput", "nboutputs", "nout", "outputs", "nbchout", "nbchannelout", "nbo" }).getIntValue();
                if (ins > 0) s.numIns = ins;
                if (outs > 0) s.numOuts = outs;
                const auto online = attr (e, { "online", "status" });
                if (online.isNotEmpty()) s.online = online.getIntValue() != 0;
                auto label = attr (e, { "label", "nickname", "displayname" });
                if (label.isEmpty() && suid.startsWithIgnoreCase ("VASIO"))
                    label = attr (e, { "name" });   // « Virtual ASIO 128 I/O »
                if (label.isNotEmpty()) s.label = label;
                any = true;
            }
        }
        for (auto* c : e.getChildIterator())
            walk (*c);
    };
    walk (*xml);

    if (! found.empty())
        points = found;
    return any;
}

void MatrixModel::replacePoints (const std::vector<Point>& newPoints)
{
    points.clear();
    for (auto& p : newPoints)
        if (p.slotIn.isNotEmpty() && p.slotOut.isNotEmpty() && p.in > 0 && p.out > 0)
        {
            getOrAdd (p.slotIn);
            getOrAdd (p.slotOut);
            points.push_back (p);
        }
}

bool MatrixModel::hasPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out) const
{
    return findPoint (slotIn, in, slotOut, out) != nullptr;
}

const MatrixModel::Point* MatrixModel::findPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out) const
{
    for (auto& p : points)
        if (p.in == in && p.out == out && p.slotIn.equalsIgnoreCase (slotIn) && p.slotOut.equalsIgnoreCase (slotOut))
            return &p;
    return nullptr;
}

bool MatrixModel::isSlotUsed (const juce::String& suid, bool asInput) const
{
    for (auto& p : points)
        if ((asInput ? p.slotIn : p.slotOut).equalsIgnoreCase (suid))
            return true;
    return false;
}

bool MatrixModel::hasPointsInRange (const juce::String& suid, bool asInput, int ch1, int ch2) const
{
    for (auto& p : points)
    {
        const auto& s = asInput ? p.slotIn : p.slotOut;
        const int ch = asInput ? p.in : p.out;
        if (s.equalsIgnoreCase (suid) && ch >= ch1 && ch <= ch2)
            return true;
    }
    return false;
}

int MatrixModel::countPoints (const juce::String& slotIn, int in1, int in2, const juce::String& slotOut, int out1, int out2) const
{
    int n = 0;
    for (auto& p : points)
        if (p.in >= in1 && p.in <= in2 && p.out >= out1 && p.out <= out2
            && p.slotIn.equalsIgnoreCase (slotIn) && p.slotOut.equalsIgnoreCase (slotOut))
            ++n;
    return n;
}

juce::String MatrixModel::setPoint (const juce::String& slotIn, int in, const juce::String& slotOut, int out, bool on, float dBGain)
{
    Point p { slotIn, in, slotOut, out, dBGain };
    points.erase (std::remove_if (points.begin(), points.end(), [&] (const Point& q)
                  { return q.in == in && q.out == out && q.slotIn.equalsIgnoreCase (slotIn) && q.slotOut.equalsIgnoreCase (slotOut); }),
                  points.end());
    if (on)
        points.push_back (p);
    return pointCommand (p, on);
}

juce::String MatrixModel::pointCommand (const Point& p, bool on)
{
    juce::String c;
    c << "Point(" << p.slotIn << ".IN[" << p.in << "], " << p.slotOut << ".OUT[" << p.out << "])";
    if (on) c << ".dBGain = " << juce::String (p.dBGain, 1) << ";";
    else    c << ".Remove;";
    return c;
}

juce::String MatrixModel::onlineCommand (const juce::String& suid, bool online)
{
    return "Slot(" + suid + ").Online = " + (online ? "1" : "0") + ";";
}

} // namespace diligence
