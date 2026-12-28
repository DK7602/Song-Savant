#include "CloudLink.h"
#include "Favorites.h"
#include "HiddenSounds.h"
#include "Palette.h"
#include <set>

namespace ss::cloud
{
    namespace
    {
        constexpr int libraryFormat = 1;
        constexpr int biggestSong = 1400000;          // the cloud takes up to about 1.5 MB of text per item

        juce::String joined (const juce::StringArray& a)   { return a.joinIntoString ("|"); }
        juce::StringArray split (const juce::String& s)    { auto a = juce::StringArray::fromTokens (s, "|", ""); a.removeEmptyStrings(); return a; }

        // the account the saved states belong to (a fingerprint of the code, never the code)
        juce::String accountNow()
        {
            const auto code = ga::loadSettings().code;
            return code.isEmpty() ? juce::String() : hashOf ("grabber-audio-cloud:" + code).substring (0, 16);
        }
    }

    juce::String hashOf (const juce::String& text)
    {
        return juce::SHA256 (text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
    }

    //==============================================================================
    // the home list

    juce::MemoryBlock packLibrary (const Catalog& c, const juce::String& computerName)
    {
        juce::Array<juce::var> list;
        for (auto& s : c.sounds)
        {
            if (! s.owned || s.atHome || hidden::isHidden (s)) continue;
            juce::Array<juce::var> row;
            row.add (s.name); row.add (s.instrument); row.add (s.library); row.add (s.origin); row.add (s.source);
            row.add (kindName (s.kind)); row.add (s.detail); row.add (joined (s.styles)); row.add (joined (s.character));
            row.add (s.description); row.add (s.rating); row.add (s.yours); row.add (s.guessed);
            list.add (juce::var (row));
        }
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("format", libraryFormat);
        o->setProperty ("computer", computerName);
        o->setProperty ("made", c.built.toMilliseconds());
        o->setProperty ("sounds", list);
        const auto text = juce::JSON::toString (juce::var (o.get()), true);

        juce::MemoryOutputStream out;
        {
            juce::GZIPCompressorOutputStream zip (out, 6);
            zip.write (text.toRawUTF8(), text.getNumBytesAsUTF8());
        }
        return out.getMemoryBlock();
    }

    std::optional<HomeLibrary> unpackLibrary (const juce::MemoryBlock& bytes)
    {
        juce::MemoryInputStream in (bytes, false);
        juce::GZIPDecompressorInputStream unzip (in);
        const auto v = juce::JSON::parse (unzip.readEntireStreamAsString());
        if (! v.isObject() || (int) v.getProperty ("format", 0) != libraryFormat) return {};
        HomeLibrary h;
        h.computer = v.getProperty ("computer", {}).toString();
        h.made = juce::Time ((juce::int64) v.getProperty ("made", 0));
        if (auto* list = v.getProperty ("sounds", {}).getArray())
            for (auto& r : *list)
            {
                auto* row = r.getArray();
                if (row == nullptr || row->size() < 13) continue;
                Sound s;
                s.name = (*row)[0].toString();
                s.instrument = (*row)[1].toString();
                s.library = (*row)[2].toString();
                s.origin = (*row)[3].toString();
                s.source = (*row)[4].toString();
                s.kind = kindFromName ((*row)[5].toString()).value_or (Kind::other);
                s.detail = (*row)[6].toString();
                s.styles = split ((*row)[7].toString());
                s.character = split ((*row)[8].toString());
                s.description = (*row)[9].toString();
                s.rating = (int) (*row)[10];
                s.yours = (bool) (*row)[11];
                s.guessed = (bool) (*row)[12];
                s.owned = true;
                prepareForSearch (s);
                h.sounds.push_back (std::move (s));
            }
        return h;
    }

    Catalog awayCatalog (const Catalog& here, const HomeLibrary& home)
    {
        std::set<juce::String> mine;
        for (auto& s : here.sounds) if (s.owned) mine.insert (soundKey (s));
        Catalog c;
        c.sounds = home.sounds;
        int notHere = 0;
        for (auto& s : c.sounds)
        {
            s.atHome = mine.count (soundKey (s)) == 0;
            if (s.atHome) ++notHere;
        }
        std::stable_sort (c.sounds.begin(), c.sounds.end(), [] (const Sound& a, const Sound& b)
        {
            if (a.kind != b.kind) return (int) a.kind < (int) b.kind;
            return a.name.compareNatural (b.name) < 0;
        });
        CatalogSource src;
        src.name = "Your home computer (" + (home.computer.isNotEmpty() ? home.computer : juce::String ("from the cloud")) + ")";
        src.sounds = (int) c.sounds.size();
        src.leftOut = notHere;                       // (shown as: not on this computer)
        c.sources.push_back (src);
        for (auto s : here.sources) { s.problem = "Away: Song Savant suggests from your home computer's list"; c.sources.push_back (s); }
        c.built = home.made;
        c.seconds = here.seconds;
        return c;
    }

    //==============================================================================
    // songs

    SongPlan planSongs (const std::vector<ga::Item>& cloud, const std::map<juce::String, juce::String>& here,
                        const SongStates& states, const juce::StringArray& clashing)
    {
        SongPlan plan;
        std::set<juce::String> inCloud;
        for (auto& item : cloud)
        {
            inCloud.insert (item.id);
            if (clashing.contains (item.id)) continue;
            const auto cloudHash = hashOf (item.data);
            const auto st = states.find (item.id);
            const auto file = here.find (item.id);
            if (file == here.end())
            {
                // not here: new from the other computer (or its file was removed outside Song Savant: it comes back)
                plan.download.push_back (item);
                continue;
            }
            const auto hereHash = hashOf (file->second);
            if (hereHash == cloudHash) continue;
            const bool knew = st != states.end();
            const bool changedThere = ! knew || st->second.hash != cloudHash;
            const bool changedHere = ! knew || st->second.hash != hereHash;
            if (changedThere && ! changedHere) plan.download.push_back (item);
            else if (changedHere && ! changedThere) plan.upload.add (item.id);
            else plan.keepBoth.add (item.id);              // both (or a song this computer never synced, different there)
        }
        for (auto& [id, text] : here)
        {
            if (inCloud.count (id) > 0 || clashing.contains (id)) continue;
            const auto st = states.find (id);
            if (st == states.end()) plan.upload.add (id);                          // new here
            else if (st->second.hash == hashOf (text)) plan.removeHere.add (id);   // deleted there, unchanged here
            else plan.upload.add (id);                                             // deleted there, but changed here: keep it
        }
        return plan;
    }

    //==============================================================================
    // the link

    Link::Link()
    {
        sync.onChanged = [this] { changedOnSyncThread(); };
    }

    Link::~Link()
    {
        sync.onChanged = nullptr;
        sync.stopBackground();
    }

    void Link::start()
    {
        if (! isOn()) return;
        if (! started)
        {
            started = true;
            sync.describeThisComputer();
        }
        // a home list that came down earlier (kept on disk) is there straight away
        if (isAway() && homeLibrary() == nullptr)
        {
            const auto cached = sync.folder().getChildFile ("home-library.json.gz");
            juce::MemoryBlock bytes;
            if (cached.loadFileAsData (bytes))
                if (auto h = unpackLibrary (bytes))
                {
                    const juce::ScopedLock sl (libraryLock);
                    library = std::make_shared<const HomeLibrary> (std::move (*h));
                    libraryHash = ga::Connection::hashOf (bytes);
                }
        }
        sync.startBackground();
        sync.syncSoon();
        // songs saved before the cloud was on go up now, not only after the next save
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self] { if (auto* l = self.get()) l->keepInStep(); });
    }

    juce::String Link::computerName (const juce::String& deviceId) const
    {
        for (auto& d : computers()) if (d.id == deviceId) return d.name;
        return {};
    }

    namespace
    {
        juce::String plainError (const ga::Connection::Reply& r)
        {
            if (r.ok) return {};
            if (r.offline()) return "Couldn't reach the cloud. Check the internet connection and try again.";
            if (r.error == "unknown-code" || r.error == "bad-code") return "That code isn't right. Check it on your other computer (CLOUD > SHOW MY CODE).";
            return "The cloud said: " + r.error;
        }
    }

    juce::String Link::turnOn (ga::Role role, juce::String& codeOut)
    {
        const auto r = ga::startCloud (role, codeOut);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    juce::String Link::join (const juce::String& typedCode, ga::Role role)
    {
        const auto r = ga::joinCloud (typedCode, role);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    void Link::turnOff()
    {
        sync.stopBackground();
        ga::leaveCloud();
        started = false;
        {
            const juce::ScopedLock sl (libraryLock);
            library = nullptr;
            libraryHash.clear();
        }
        listeners.call ([] (Listener& l) { l.homeLibraryChanged(); });
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    void Link::setRole (ga::Role role)
    {
        auto s = ga::loadSettings();
        if (s.role == role) return;
        s.role = role;
        ga::saveSettings (s);
        sync.describeThisComputer();
        listeners.call ([] (Listener& l) { l.homeLibraryChanged(); });
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    void Link::changedOnSyncThread()
    {
        if (isAway()) fetchLibrary();
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (auto* l = self.get())
            {
                l->keepInStep();
                l->listeners.call ([] (Listener& x) { x.cloudChanged(); });
            }
        });
    }

    //==============================================================================
    // the home list

    void Link::publishLibrary (std::shared_ptr<const Catalog> c)
    {
        if (c == nullptr || c->sounds.empty() || ! isHome()) return;
        const juce::ScopedLock sl (publishLock);
        const auto settings = ga::loadSettings();
        const auto bytes = packLibrary (*c, settings.deviceName);
        const auto hash = ga::Connection::hashOf (bytes);
        if (auto now = sync.item ("ss.library", "home"))
            if (juce::JSON::parse (now->data).getProperty ("blob", {}).toString() == hash) return;   // the same list
        const auto dir = sync.folder().getChildFile ("library");
        dir.createDirectory();
        for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "*.gz")) old.deleteFile();
        const auto file = dir.getChildFile (hash.substring (0, 16) + ".json.gz");
        if (! file.replaceWithData (bytes.getData(), bytes.getSize())) return;
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("blob", hash);
        o->setProperty ("count", (int) c->sounds.size());
        o->setProperty ("made", c->built.toMilliseconds());
        o->setProperty ("computer", settings.deviceName);
        sync.save ("ss.library", "home", "Sounds on " + settings.deviceName, juce::JSON::toString (juce::var (o.get()), true),
                   { file }, true);
    }

    void Link::fetchLibrary()
    {
        const auto item = sync.item ("ss.library", "home");
        if (! item) return;
        const auto hash = juce::JSON::parse (item->data).getProperty ("blob", {}).toString();
        {
            const juce::ScopedLock sl (libraryLock);
            if (hash.isEmpty() || hash == libraryHash) return;
        }
        const auto cached = sync.folder().getChildFile ("home-library.json.gz");
        if (! sync.fetchFile (hash, cached)) return;
        juce::MemoryBlock bytes;
        if (! cached.loadFileAsData (bytes)) return;
        auto h = unpackLibrary (bytes);
        if (! h) return;
        {
            const juce::ScopedLock sl (libraryLock);
            library = std::make_shared<const HomeLibrary> (std::move (*h));
            libraryHash = hash;
        }
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (auto* l = self.get()) l->listeners.call ([] (Listener& x) { x.homeLibraryChanged(); });
        });
    }

    std::shared_ptr<const HomeLibrary> Link::homeLibrary()
    {
        const juce::ScopedLock sl (libraryLock);
        return library;
    }

    //==============================================================================
    // songs

    SongStates Link::loadStates (const juce::String& account) const
    {
        SongStates out;
        const auto v = juce::JSON::parse (stateFile());
        if (v.getProperty ("account", {}).toString() != account) return out;    // another cloud: start again
        if (auto* o = v.getProperty ("songs", {}).getDynamicObject())
            for (auto& p : o->getProperties())
                out[p.name.toString()] = { (int) p.value.getProperty ("rev", 0), p.value.getProperty ("hash", {}).toString() };
        return out;
    }

    void Link::storeStates (const SongStates& states, const juce::String& account) const
    {
        juce::DynamicObject::Ptr songs = new juce::DynamicObject();
        for (auto& [id, st] : states)
        {
            juce::DynamicObject::Ptr e = new juce::DynamicObject();
            e->setProperty ("rev", st.rev);
            e->setProperty ("hash", st.hash);
            songs->setProperty (id, juce::var (e.get()));
        }
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("account", account);
        o->setProperty ("songs", juce::var (songs.get()));
        stateFile().getParentDirectory().createDirectory();
        stateFile().replaceWithText (juce::JSON::toString (juce::var (o.get()), true));
    }

    void Link::uploadSong (const juce::String& id, const juce::File& f, SongStates& states)
    {
        const auto text = f.loadFileAsString();
        if (text.getNumBytesAsUTF8() > (size_t) biggestSong) return;           // (far bigger than any song)
        const auto info = juce::XmlDocument::parse (text);
        const auto name = info != nullptr ? info->getStringAttribute ("name", f.getFileNameWithoutExtension()) : f.getFileNameWithoutExtension();
        sync.save ("ss.song", id, name, text);
        auto& st = states[id];
        st.hash = hashOf (text);
    }

    juce::File Link::writeSong (const ga::Item& item, const juce::File& over)
    {
        const auto f = writeSongFile (item, over);
        if (f.existsAsFile()) listeners.call ([&f] (Listener& l) { l.songArrived (f); });
        return f;
    }

    juce::File Link::writeSongFile (const ga::Item& item, const juce::File& over)
    {
        auto x = juce::XmlDocument::parse (item.data);
        if (x == nullptr || ! x->hasTagName ("SongSavantSong")) return {};
        mysongs::folder().createDirectory();
        if (over.existsAsFile())
        {
            mysongs::backUpForCloud (over, "before the cloud brought a newer copy");
            // renamed on the other computer: the file follows the name
            const auto name = x->getStringAttribute ("name");
            if (name.isNotEmpty() && ! name.equalsIgnoreCase (over.getFileNameWithoutExtension()))
                if (auto taken = mysongs::find (name); ! taken.has_value() || taken->file == over)
                {
                    const auto target = mysongs::folder().getNonexistentChildFile (juce::File::createLegalFileName (name), ".songsavant", false);
                    if (target.replaceWithText (item.data)) { over.deleteFile(); return target; }
                }
            return over.replaceWithText (item.data) ? over : juce::File();
        }
        // a new one: its name, or "Name 2" when this computer has another song by that name
        const auto name = mysongs::freeName (x->getStringAttribute ("name", item.name));
        juce::String text = item.data;
        if (name != x->getStringAttribute ("name"))
        {
            x->setAttribute ("name", name);
            text = x->toString();
        }
        const auto target = mysongs::folder().getNonexistentChildFile (juce::File::createLegalFileName (name), ".songsavant", false);
        return target.replaceWithText (text) ? target : juce::File();
    }

    void Link::songSaved (const juce::File& f)
    {
        if (! isOn() || ! f.existsAsFile()) return;
        mysongs::ensureSongId (f);
        keepInStep();
    }

    void Link::songDeleted (const juce::String& id)
    {
        if (! isOn() || id.isEmpty()) return;
        const auto account = accountNow();
        auto states = loadStates (account);
        states.erase (id);
        storeStates (states, account);
        sync.remove ("ss.song", id);
    }

    void Link::keepInStep()
    {
        if (! isOn()) return;
        juce::InterProcessLock between ("SongSavantCloudSongs");
        const juce::InterProcessLock::ScopedLockType hold (between);
        const auto account = accountNow();
        auto states = loadStates (account);

        std::map<juce::String, juce::String> here;
        std::map<juce::String, juce::File> files;
        for (auto& s : mysongs::list())
            if (const auto id = mysongs::ensureSongId (s.file); id.isNotEmpty())
            {
                here[id] = s.file.loadFileAsString();
                files[id] = s.file;
            }
        juce::StringArray clashing;
        for (auto& c : sync.clashes()) if (c.mine.kind == "ss.song") clashing.add (c.mine.id);
        const auto cloudSongs = sync.items ("ss.song");
        const auto plan = planSongs (cloudSongs, here, states, clashing);

        for (auto& item : plan.download)
        {
            const auto f = files.count (item.id) > 0 ? files[item.id] : juce::File();
            if (writeSong (item, f).existsAsFile()) states[item.id] = { item.rev, hashOf (item.data) };
        }
        for (auto& id : plan.upload) uploadSong (id, files[id], states);
        for (auto& id : plan.removeHere)
        {
            mysongs::remove (files[id]);                 // (a copy goes to Backups)
            states.erase (id);
            listeners.call ([&id] (Listener& l) { l.songRemoved (id); });
        }
        for (auto& id : plan.keepBoth)
        {
            // yours stays, as a song of its own ("Back Roads (Laptop)"); the other computer's takes its place
            auto mine = juce::XmlDocument::parse (files[id]);
            for (auto& item : cloudSongs)
                if (item.id == id && mine != nullptr)
                {
                    const auto mineName = mysongs::freeName (mine->getStringAttribute ("name") + " (" + ga::loadSettings().deviceName + ")");
                    mine->setAttribute ("name", mineName);
                    mine->setAttribute ("songId", juce::Uuid().toString().substring (0, 20));
                    const auto copy = mysongs::folder().getNonexistentChildFile (juce::File::createLegalFileName (mineName), ".songsavant", false);
                    if (! mine->writeTo (copy)) break;
                    if (writeSong (item, files[id]).existsAsFile()) states[id] = { item.rev, hashOf (item.data) };
                    uploadSong (mysongs::songId (copy), copy, states);
                }
        }
        // what's the same on both sides now
        for (auto& item : cloudSongs)
            if (here.count (item.id) > 0 && hashOf (here[item.id]) == hashOf (item.data))
                states[item.id] = { item.rev, hashOf (item.data) };
        storeStates (states, account);
    }

    std::vector<Link::SongClash> Link::clashes()
    {
        std::vector<SongClash> out;
        for (auto& c : sync.clashes())
            if (c.mine.kind == "ss.song")
                out.push_back ({ c.mine.id, c.mine.name.isNotEmpty() ? c.mine.name : c.theirs.name, computerName (c.theirs.device),
                                 juce::Time (c.mine.modified), juce::Time (c.theirs.modified) });
        return out;
    }

    void Link::keep (const juce::String& id, Keep which)
    {
        std::optional<ga::Sync::Clash> clash;
        for (auto& c : sync.clashes()) if (c.mine.kind == "ss.song" && c.mine.id == id) clash = c;
        if (! clash) return;
        const auto account = accountNow();
        auto states = loadStates (account);
        const auto file = mysongs::fileForId (id);
        if (which == Keep::mine)
        {
            sync.resolve ("ss.song", id, ga::Sync::Keep::mine);
            states[id] = { clash->theirs.rev, hashOf (file.loadFileAsString()) };
        }
        else
        {
            sync.resolve ("ss.song", id, ga::Sync::Keep::theirs);
            if (which == Keep::both && file.existsAsFile())
                if (auto mine = juce::XmlDocument::parse (file))
                {
                    const auto mineName = mysongs::freeName (mine->getStringAttribute ("name") + " (" + ga::loadSettings().deviceName + ")");
                    mine->setAttribute ("name", mineName);
                    mine->setAttribute ("songId", juce::Uuid().toString().substring (0, 20));
                    const auto copy = mysongs::folder().getNonexistentChildFile (juce::File::createLegalFileName (mineName), ".songsavant", false);
                    if (mine->writeTo (copy)) uploadSong (mysongs::songId (copy), copy, states);
                }
            if (! clash->theirs.deleted && writeSong (clash->theirs, file).existsAsFile())
                states[id] = { clash->theirs.rev, hashOf (clash->theirs.data) };
        }
        storeStates (states, account);
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }
}
