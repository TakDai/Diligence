#include "ProfileRegistry.h"

namespace diligence
{

namespace
{
    juce::String str (const juce::var& v, const char* key) { return v.getProperty (key, {}).toString().trim(); }

    bool isValidId (const juce::String& id)
    {
        return id.isNotEmpty() && id.length() <= 64
            && id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-")
            && ! id.startsWithChar ('-') && ! id.endsWithChar ('-');
    }
}

ProfileRegistry& ProfileRegistry::get()
{
    static ProfileRegistry registry = []
    {
        ProfileRegistry r;
        r.add (getTascamUS16x08Profile());   // intégré : Diligence marche même sans le dossier profiles/

        for (auto& folder : defaultFolders())
        {
            juce::StringArray errors;
            const int n = r.loadFolder (folder, errors);
            if (n > 0)
                juce::Logger::writeToLog (fr ("Profils d'interfaces : ") + juce::String (n) + fr (" chargés depuis ") + folder.getFullPathName());
            for (auto& e : errors)
                juce::Logger::writeToLog (fr ("Profil ignoré : ") + e);
        }
        return r;
    }();
    return registry;
}

juce::Array<juce::File> ProfileRegistry::defaultFolders()
{
    return {
        juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getChildFile ("profiles"),
        juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Diligence").getChildFile ("profiles")
    };
}

bool ProfileRegistry::parse (const juce::var& json, DeviceProfile& out, juce::String& error)
{
    out = {};
    if (! json.isObject())
        { error = fr ("le fichier n'est pas un objet JSON"); return false; }

    const int schema = (int) json.getProperty ("schema", 0);
    if (schema != 1)
        { error = fr ("« schema » doit valoir 1"); return false; }

    out.id = str (json, "id");
    if (! isValidId (out.id))
        { error = fr ("« id » doit être en minuscules, chiffres et tirets (ex. focusrite-scarlett-2i2-4gen)"); return false; }

    out.displayName = str (json, "name");
    if (out.displayName.isEmpty())
        { error = fr ("« name » est obligatoire"); return false; }

    if (auto* hints = json.getProperty ("match", {}).getProperty ("asio", {}).getArray())
        for (auto& h : *hints)
            if (h.toString().trim().length() >= 3)
                out.asioNameHints.add (h.toString().trim());
    if (out.asioNameHints.isEmpty())
        { error = fr ("« match.asio » doit contenir au moins un nom de pilote (3 caractères ou plus)"); return false; }

    auto* inputs = json.getProperty ("inputs", {}).getArray();
    auto* outputs = json.getProperty ("outputs", {}).getArray();
    if (inputs == nullptr || inputs->isEmpty() || outputs == nullptr || outputs->isEmpty())
        { error = fr ("« inputs » et « outputs » doivent lister au moins une prise"); return false; }
    if (inputs->size() > 64 || outputs->size() > 64)
        { error = fr ("64 entrées et 64 sorties au maximum"); return false; }

    for (auto& i : *inputs)
    {
        InputInfo info { str (i, "name"), str (i, "connector"), (bool) i.getProperty ("phantom", false) };
        if (info.name.isEmpty())
            { error = fr ("chaque entrée doit avoir un « name »"); return false; }
        out.inputs.add (info);
    }
    for (auto& o : *outputs)
    {
        OutputInfo info { str (o, "name"), str (o, "connector") };
        if (info.name.isEmpty())
            { error = fr ("chaque sortie doit avoir un « name »"); return false; }
        out.outputs.add (info);
    }

    if (auto* rates = json.getProperty ("sampleRates", {}).getArray())
        for (auto& r : *rates)
            if ((double) r >= 8000.0 && (double) r <= 768000.0)
                out.supportedSampleRates.add ((double) r);
    if (auto* sizes = json.getProperty ("bufferSizes", {}).getArray())
        for (auto& b : *sizes)
            if ((int) b >= 16 && (int) b <= 8192)
                out.suggestedBufferSizes.add ((int) b);

    out.midiPortNameHint = str (json, "midiPort");
    out.hasMidiPorts = out.midiPortNameHint.isNotEmpty();

    const int left = (int) json.getProperty ("masterOutput", 0);
    out.defaultMasterOutputLeft = left;
    if (out.outputs.size() == 1 ? left != 0 : (left < 0 || left + 1 >= out.outputs.size()))
        { error = fr ("« masterOutput » doit désigner la sortie gauche d'une paire existante"); return false; }

    out.status = str (json, "status");
    if (out.status.isEmpty())
        out.status = "community";
    if (out.status != "verified" && out.status != "community")
        { error = fr ("« status » doit valoir « verified » ou « community »"); return false; }

    if (auto* notes = json.getProperty ("notes", {}).getArray())
        for (auto& n : *notes)
            if (n.toString().trim().isNotEmpty())
                out.notes.add (n.toString().trim());

    return true;
}

juce::var ProfileRegistry::toJson (const DeviceProfile& p)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("schema", 1);
    root->setProperty ("id", p.id);
    root->setProperty ("name", p.displayName);

    auto* match = new juce::DynamicObject();
    juce::Array<juce::var> hints;
    for (auto& h : p.asioNameHints) hints.add (h);
    match->setProperty ("asio", hints);
    root->setProperty ("match", juce::var (match));

    juce::Array<juce::var> ins, outs, rates, sizes, notes;
    for (auto& i : p.inputs)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", i.name);
        if (i.connector.isNotEmpty()) o->setProperty ("connector", i.connector);
        if (i.hasPhantom) o->setProperty ("phantom", true);
        ins.add (juce::var (o));
    }
    for (auto& i : p.outputs)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", i.name);
        if (i.connector.isNotEmpty()) o->setProperty ("connector", i.connector);
        outs.add (juce::var (o));
    }
    for (auto r : p.supportedSampleRates) rates.add (r);
    for (auto b : p.suggestedBufferSizes) sizes.add (b);
    for (auto& n : p.notes) notes.add (n);

    root->setProperty ("inputs", ins);
    root->setProperty ("outputs", outs);
    root->setProperty ("masterOutput", p.defaultMasterOutputLeft);
    if (! rates.isEmpty()) root->setProperty ("sampleRates", rates);
    if (! sizes.isEmpty()) root->setProperty ("bufferSizes", sizes);
    if (p.midiPortNameHint.isNotEmpty()) root->setProperty ("midiPort", p.midiPortNameHint);
    root->setProperty ("status", p.status.isNotEmpty() ? p.status : juce::String ("community"));
    if (! notes.isEmpty()) root->setProperty ("notes", notes);
    return juce::var (root);
}

void ProfileRegistry::add (const DeviceProfile& profile)
{
    for (int i = profiles.size(); --i >= 0;)
        if (profiles.getReference (i).id == profile.id)
            profiles.remove (i);
    profiles.add (profile);
}

int ProfileRegistry::loadFolder (const juce::File& folder, juce::StringArray& errors)
{
    if (! folder.isDirectory())
        return 0;

    auto files = folder.findChildFiles (juce::File::findFiles, true, "*.json");
    files.sort();
    int loaded = 0;
    for (auto& f : files)
    {
        // _schema/, _template/ : documentation, pas des profils
        bool skip = false;
        for (auto dir = f.getParentDirectory(); dir != folder && dir.isAChildOf (folder); dir = dir.getParentDirectory())
            skip = skip || dir.getFileName().startsWithChar ('_');
        if (skip)
            continue;

        DeviceProfile p;
        juce::String error;
        const auto json = juce::JSON::parse (f);
        if (! parse (json, p, error))
        {
            errors.add (f.getRelativePathFrom (folder) + " : " + error);
            continue;
        }
        add (p);
        ++loaded;
    }
    return loaded;
}

const DeviceProfile* ProfileRegistry::findForDevice (const juce::String& deviceName) const
{
    for (int i = profiles.size(); --i >= 0;)
        if (profiles.getReference (i).matchesDeviceName (deviceName))
            return &profiles.getReference (i);
    return nullptr;
}

const DeviceProfile* ProfileRegistry::findById (const juce::String& id) const
{
    for (auto& p : profiles)
        if (p.id == id)
            return &p;
    return nullptr;
}

} // namespace diligence
