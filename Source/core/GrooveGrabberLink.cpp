#include "GrooveGrabberLink.h"
#include "FileWalk.h"
#include "Paths.h"
#include <map>

#ifdef SS_VERSION
 #define SS_LINK_VERSION SS_VERSION
#else
 #define SS_LINK_VERSION ""
#endif

namespace ss
{
    juce::File grooveGrabberSongsFolder()   { return paths::documentsDir().getChildFile ("Songs"); }

    bool grooveGrabberInstalled()
    {
        // Documents/Groove Grabber, next to Documents/Song Savant (it's made the first time Groove Grabber runs)
        return paths::documentsDir().getSiblingFile ("Groove Grabber").isDirectory();
    }

    juce::String songNameFor (const SongSession& song)
    {
        if (song.form.fromSong.isNotEmpty()) return song.form.fromSong;
        // the first few words of the description, as a title: "modern country like morgan wallen, warm" -> "Modern Country Like Morgan Wallen"
        auto words = juce::StringArray::fromTokens (song.form.description.upToFirstOccurrenceOf (",", false, false)
                                                      .upToFirstOccurrenceOf (".", false, false), " ", "\"");
        words.removeEmptyStrings();
        while (words.size() > 6) words.remove (words.size() - 1);
        juce::String name;
        for (auto& w : words) name << (name.isEmpty() ? "" : " ") << w.substring (0, 1).toUpperCase() << w.substring (1);
        name = juce::File::createLegalFileName (name).trim();
        if (name.isEmpty())
        {
            const auto b = song.makeBrief();
            name = (b.style() != nullptr && ! b.style()->isGeneral() ? b.style()->name : genreName (b.genre)) + " Song";
            name = juce::File::createLegalFileName (name).trim();
        }
        return name.substring (0, 60).trim();
    }

    std::pair<int, KeySpelling> keyForGrooveGrabber (const SongSession& song)
    {
        const auto plan = song.partsPlan();
        if (plan.keyGiven) return { plan.key, plan.spelling };
        if (const int k = song.ownChordsKey(); k >= 0)
        {
            int sharps = 0, flats = 0;
            for (auto& s : song.arrangement.sections)
            {
                juce::StringArray names;
                if (s.ownChords) names = s.chords;
                for (auto& [beat, name] : s.beatChords) names.add (name);
                for (auto& [step, name] : s.stepChords) names.add (name);
                for (auto& n : names)
                {
                    if (n.length() > 1 && n[1] == '#') ++sharps;
                    if (n.length() > 1 && n[1] == 'b') ++flats;
                }
            }
            return { k, flats > sharps ? KeySpelling::flats : sharps > flats ? KeySpelling::sharps : KeySpelling::usual };
        }
        return { plan.key, plan.spelling };
    }

    juce::String wordsForGrooveGrabber (const SongSession& song)
    {
        auto words = song.form.description.trim();
        while (words.endsWithChar ('.') || words.endsWithChar (',')) words = words.dropLastCharacters (1).trimEnd();
        const auto plan = song.partsPlan();
        // what the words say already (a tempo or key you typed stays as you typed it)
        const auto said = readBrief (words, std::nullopt, {});
        bool saysTempo = false;
        for (auto& u : said.understood) saysTempo = saysTempo || u.endsWith (" BPM");
        const bool saysKey = parseKey (words) >= 0;
        juce::String add;
        if (! saysTempo) add << juce::roundToInt (plan.bpm) << " BPM";
        const auto [key, spelling] = keyForGrooveGrabber (song);
        if (! saysKey) add << (add.isEmpty() ? "" : " ") << "in " << keyName (key, spelling).replace (" Minor", " minor").replace (" Major", " major");
        if (add.isEmpty()) return words;
        return words.isEmpty() ? add : words + ", " + add;
    }

    juce::var songForGrooveGrabber (const SongSession& song, const juce::String& drums)
    {
        const auto b = song.makeBrief();
        const auto plan = song.partsPlan();
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("app", "Song Savant");
        o->setProperty ("format", 1);
        o->setProperty ("version", SS_LINK_VERSION);
        o->setProperty ("name", songNameFor (song));
        o->setProperty ("description", wordsForGrooveGrabber (song));    // (with the tempo and key, so they show there)
        o->setProperty ("genre", genreId (b.genre));
        o->setProperty ("style", b.style() != nullptr && ! b.style()->isGeneral() ? b.styleId : juce::String());
        o->setProperty ("era", b.era);
        // the key (yours; or when you gave none, the key of the chords you typed, or the one Song Savant picked) and tempo
        const auto [key, spelling] = keyForGrooveGrabber (song);
        o->setProperty ("key", key);
        o->setProperty ("keyName", keyName (key, spelling));
        o->setProperty ("bpm", juce::roundToInt (plan.bpm));
        juce::Array<juce::var> sections;
        for (auto& s : song.arrangement.sections)
        {
            juce::DynamicObject::Ptr sec = new juce::DynamicObject();
            sec->setProperty ("name", s.name);
            sec->setProperty ("bars", s.bars);
            sections.add (juce::var (sec.get()));
        }
        o->setProperty ("sections", sections);
        o->setProperty ("drums", drums);
        o->setProperty ("sent", juce::Time::getCurrentTime().toISO8601 (true));
        return juce::var (o.get());
    }

    juce::File sendToGrooveGrabber (const SongSession& song, const juce::String& drums)
    {
        const auto folder = grooveGrabberSongsFolder();
        if (! folder.createDirectory()) return {};
        const auto v = songForGrooveGrabber (song, drums);
        const auto file = folder.getChildFile (v["name"].toString() + ".sssong");
        // written whole, then moved into place, so Groove Grabber never reads half a file
        juce::TemporaryFile tmp (file);
        if (! tmp.getFile().replaceWithText (juce::JSON::toString (v)) || ! tmp.overwriteTargetFileWithTemporary())
            return {};
        return file;
    }

    //==============================================================================
    namespace
    {
        // Groove Grabber's character sliders (0..1), as the words Song Savant's parts ask for
        juce::StringArray characterWords (const juce::var& target)
        {
            juce::StringArray out;
            auto* a = target.getArray();
            if (a == nullptr || a->size() < 7) return out;
            auto t = [a] (int i) { return (float) (double) a->getReference (i); };
            // punch, warmth, brightness, room, vintage, aggression, live feel
            if (t (0) > 0.62f) out.add ("Punchy");
            if (t (1) > 0.62f) out.add ("Warm");
            if (t (2) > 0.62f) out.add ("Bright");
            else if (t (2) < 0.36f) out.add ("Dark");
            if (t (3) > 0.62f) out.add ("Roomy");
            else if (t (3) < 0.33f) out.add ("Dry");
            if (t (4) > 0.62f) out.add ("Vintage");
            else if (t (4) < 0.33f) out.add ("Modern");
            if (t (5) > 0.62f) out.add ("Hard");
            else if (t (5) < 0.33f) out.add ("Soft");
            if (t (6) > 0.62f) { out.add ("Live"); out.add ("Acoustic"); }
            else if (t (6) < 0.36f) out.add ("Electronic");
            return out;
        }
    }

    std::optional<Sound> grooveGrabberKitFromFile (const juce::File& f, juce::String* songDescription)
    {
        if (! f.hasFileExtension (".ggkit") || f.getSize() > 2 * 1024 * 1024) return std::nullopt;
        const auto v = juce::JSON::parse (f);
        if (! v.isObject() || v["name"].toString().trim().isEmpty()) return std::nullopt;
        auto* slots = v["slots"].getDynamicObject();
        if (slots == nullptr || slots->getProperties().isEmpty()) return std::nullopt;

        Sound s;
        s.name = v["name"].toString().trim();
        s.instrument = "Groove Grabber";
        s.source = "Groove Grabber";
        s.kind = Kind::drums;
        s.detail = "Drum Kit";
        s.yours = true;
        s.location = f.getFullPathName();
        if (const auto g = genreFromId (v["genre"].toString()))
        {
            s.styles.add (genreName (*g));
            s.library = genreName (*g) + " kits";
        }
        else
            s.library = "My kits";
        if (auto* st = styleById (v["style"].toString()); st != nullptr && ! st->isGeneral())
            s.styles.add (st->name);
        if (const int era = (int) v["era"]; v.hasProperty ("era") && era >= 0 && era < numEras)
            s.styles.add (eraName (era));
        s.character = characterWords (v["target"]);
        for (auto& [id, slot] : slots->getProperties())         // the sounds it has (a locked empty pad isn't one)
            if (slot["path"].toString().isNotEmpty()) s.pads.add (id.toString());
        const auto eight = slots->getProperty ("808");
        if (eight.isObject() && eight["path"].toString().isNotEmpty()) s.character.add ("808");
        s.description = v["blurb"].toString();
        if (const int key = (int) v["key"]; v.hasProperty ("key") && key >= 0 && key < 24)
            s.description << (s.description.isEmpty() ? "" : " ") << "Tuned to " << keyName (key) << ".";
        s.rating = (bool) v["favorite"] ? 4 : 0;
        prepareForSearch (s);
        if (songDescription != nullptr) *songDescription = v["description"].toString();   // the song it was built for
        return s;
    }

    std::vector<Sound> readGrooveGrabberKits (const juce::File& kitsFolder)
    {
        std::vector<Sound> out;
        if (! kitsFolder.isDirectory()) return out;
        std::set<juce::String> seen;
        walkFiles (kitsFolder, { 3, 5000, 20.0 }, [&] (const juce::File& f, int)
        {
            if (auto s = grooveGrabberKitFromFile (f))
                if (seen.insert (s->name + "|" + s->library).second)   // the same kit saved twice: once is enough
                    out.push_back (std::move (*s));
            return true;
        });
        return out;
    }

    //==============================================================================
    juce::StringArray grooveGrabberKitFiles (const juce::File& kitsFolder)
    {
        juce::StringArray out;
        if (! kitsFolder.isDirectory()) return out;
        walkFiles (kitsFolder, { 3, 5000, 5.0 }, [&] (const juce::File& f, int)
        {
            if (f.hasFileExtension (".ggkit"))
                out.add (f.getFullPathName() + "|" + juce::String (f.getLastModificationTime().toMilliseconds()));
            return true;
        });
        out.sort (false);
        return out;
    }

    Catalog withGrooveGrabberKits (const Catalog& c, const juce::File& kitsFolder)
    {
        Catalog out;
        out.built = c.built;
        out.seconds = c.seconds;
        out.sources = c.sources;
        out.sounds.reserve (c.sounds.size() + 8);
        for (auto& s : c.sounds)
            if (! isGrooveGrabberKit (s)) out.sounds.push_back (s);
        auto kits = readGrooveGrabberKits (kitsFolder);
        bool listed = false;
        for (auto& src : out.sources)
            if (src.name == "Groove Grabber kits") { src.sounds = (int) kits.size(); listed = true; }
        if (! listed && ! kits.empty())
            out.sources.push_back ({ "Groove Grabber kits", kitsFolder, (int) kits.size(), 0, 0, {} });
        for (auto& k : kits) out.sounds.push_back (std::move (k));

        // the catalog's order: by kind, then name
        std::map<Kind, int> order;
        for (size_t i = 0; i < allKinds().size(); ++i) order[allKinds()[i]] = (int) i;
        std::stable_sort (out.sounds.begin(), out.sounds.end(), [&] (const Sound& a, const Sound& b)
        {
            if (a.kind != b.kind) return order[a.kind] < order[b.kind];
            return a.name.compareNatural (b.name) < 0;
        });
        return out;
    }

    juce::String newKitForSong (const juce::File& kitsFolder, const juce::StringArray& before, const SongSession& song, juce::Time sentAt)
    {
        // the newest kit saved since the last look that was built for this song: Groove Grabber keeps the song's
        // description with each kit; or, if you sent this song to Groove Grabber, a kit saved after that
        // (file times can be whole seconds, so "after" allows one)
        // (the words as you typed them, or as they were sent: with the tempo and key)
        const auto wanted = song.form.description.trim().toLowerCase();
        const auto sentWords = wordsForGrooveGrabber (song).trim().toLowerCase();
        juce::String best;
        juce::int64 bestTime = -1;
        for (auto& entry : grooveGrabberKitFiles (kitsFolder))
        {
            if (before.contains (entry)) continue;
            const juce::File f (entry.upToLastOccurrenceOf ("|", false, false));
            const auto t = entry.fromLastOccurrenceOf ("|", false, false).getLargeIntValue();
            if (t < bestTime) continue;
            juce::String description;
            if (auto s = grooveGrabberKitFromFile (f, &description))
            {
                const auto theirs = description.trim().toLowerCase();
                const bool sameWords = (wanted.isNotEmpty() && theirs == wanted) || (sentWords.isNotEmpty() && theirs == sentWords);
                const bool afterSending = sentAt.toMilliseconds() > 0 && t + 1000 >= sentAt.toMilliseconds();
                if (sameWords || afterSending)
                {
                    best = soundKey (*s);
                    bestTime = t;
                }
            }
        }
        return best;
    }

    int putOnDrumCard (SongSession& song, const Catalog& c, const juce::String& key)
    {
        const int idx = findSoundByKey (c, key);
        if (idx < 0) return 0;
        const auto brief = song.makeBrief();
        int changed = 0;
        for (auto& pal : song.palettes)
            for (auto& slot : pal.slots)
            {
                if (partTypeFor (slot.part) != PartType::drums) continue;
                int choice = -1;
                if (slot.pick.sound == idx) choice = 0;
                for (size_t i = 0; i < slot.alternatives.size() && choice < 0; ++i)
                    if (slot.alternatives[i].sound == idx) choice = (int) i + 1;
                if (choice < 0)
                {
                    juce::StringArray why;
                    slot.alternatives.insert (slot.alternatives.begin(), { idx, scoreSound (c.sounds[(size_t) idx], slot.part, brief, &why), why });
                    choice = 1;
                }
                slot.choice = choice;
                slot.locked = true;          // it stays when you make new palettes
                slot.keepKey = key;
                ++changed;
            }
        return changed;
    }

    bool isGrooveGrabberKit (const Sound& s)   { return s.source == "Groove Grabber"; }

    DrumNotes grooveGrabberDrums (const juce::StringArray& pads)
    {
        DrumNotes d;
        d.source = "Groove Grabber's pads";
        d.notes = { { "kick", 36 }, { "rim", 37 }, { "snare", 38 }, { "clap", 39 }, { "hat", 42 }, { "pedalhat", 44 },
                    { "openhat", 46 }, { "tomlow", 43 }, { "tommid", 47 }, { "tomhigh", 50 }, { "crash", 49 }, { "ride", 51 },
                    { "808", 52 }, { "perc", 53 }, { "shaker", 54 },
                    // (1.25.0) every other pad: Snare 2 and the second toms on 40, 41, 45, 48 (a smaller kit plays its snare
                    // and toms there), Perc 3 and FX 1-2, the bigger kits' second sounds (58-68), the song's FX (69-76)
                    { "snare2", 40 }, { "tomlow2", 41 }, { "tommid2", 45 }, { "tomhigh2", 48 }, { "perc3", 55 }, { "fx1", 56 },
                    { "fx2", 57 }, { "kick2", 58 }, { "8082", 59 }, { "hat2", 60 }, { "openhat2", 61 }, { "fx3", 62 },
                    { "clap2", 63 }, { "rim2", 64 }, { "crash2", 65 }, { "ride2", 66 }, { "perc4", 67 }, { "fx4", 68 } };
        for (int i = 1; i <= 8; ++i) d.notes["songfx" + juce::String (i)] = 68 + i;

        // the rows: the kit's sounds in Groove Grabber's order, named as Groove Grabber names them (its slot id, our lane, its name).
        // Not its Pedal Hat pad (44): that's the closed hat played softer in the exported files, not a sound of the kit
        // (1.25.1; a pattern that uses it still gets the row, from drumRowsFor)
        struct Pad { const char* slot; const char* lane; const char* name; };
        static const Pad order[] = {
            { "kick", "kick", "Kick" },          { "kick2", "kick2", "Kick 2" },        { "808", "808", "808" },
            { "8082", "8082", "808 2" },         { "snare", "snare", "Snare" },         { "snare2", "snare2", "Snare 2" },
            { "clap", "clap", "Clap" },          { "clap2", "clap2", "Clap 2" },        { "rim", "rim", "Rim" },
            { "rim2", "rim2", "Rim 2" },         { "closedhat", "hat", "Closed Hat" },  { "closedhat2", "hat2", "Closed Hat 2" },
            { "openhat", "openhat", "Open Hat" },
            { "openhat2", "openhat2", "Open Hat 2" }, { "crash", "crash", "Crash" },    { "crash2", "crash2", "Crash 2" },
            { "ride", "ride", "Ride" },          { "ride2", "ride2", "Ride 2" },        { "tomlow", "tomlow", "Tom Low" },
            { "tomlow2", "tomlow2", "Tom Low 2" }, { "tommid", "tommid", "Tom Mid" },   { "tommid2", "tommid2", "Tom Mid 2" },
            { "tomhigh", "tomhigh", "Tom High" }, { "tomhigh2", "tomhigh2", "Tom High 2" }, { "perc1", "perc", "Perc 1" },
            { "perc2", "shaker", "Perc 2" },     { "perc3", "perc3", "Perc 3" },        { "perc4", "perc4", "Perc 4" },
            { "fx1", "fx1", "FX 1" },            { "fx2", "fx2", "FX 2" },              { "fx3", "fx3", "FX 3" },
            { "fx4", "fx4", "FX 4" },
            { "songfx1", "songfx1", "Song FX 1" }, { "songfx2", "songfx2", "Song FX 2" }, { "songfx3", "songfx3", "Song FX 3" },
            { "songfx4", "songfx4", "Song FX 4" }, { "songfx5", "songfx5", "Song FX 5" }, { "songfx6", "songfx6", "Song FX 6" },
            { "songfx7", "songfx7", "Song FX 7" }, { "songfx8", "songfx8", "Song FX 8" } };
        // (no kit file to read, or the plug-in itself: the 17-sound kit's pads)
        static const juce::StringArray usual { "kick", "808", "snare", "clap", "rim", "closedhat", "openhat", "crash", "ride",
                                               "tomlow", "tommid", "tomhigh", "perc1", "perc2", "perc3", "fx1", "fx2" };
        const auto& has = pads.isEmpty() ? usual : pads;
        for (auto& p : order)
        {
            d.names[p.lane] = p.name;
            if (has.contains (p.slot)) d.rows.add (p.lane);
        }
        return d;
    }
}
