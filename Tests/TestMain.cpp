// Song Savant test runner: builds a fake computer, scans it, checks what was found and what the report says.
//   SSTests              engine tests
//   SSTests --shots DIR  also draw the screen to PNGs in DIR
//   SSTests --real       also scan this computer for real and print the summary (a smoke test; nothing is changed)
#include <set>
#include "FakeComputer.h"
#include <grabber_cloud/grabber_cloud.h>
#include "core/SetupScan.h"
#include "core/ScanJob.h"
#include "core/Report.h"
#include "core/MidiClip.h"
#include "core/VstPreset.h"
#include "core/PluginScanner.h"
#include "core/Paths.h"
#include "core/DropInfo.h"
#include "core/Catalog.h"
#include "core/Music.h"
#include "core/Parts.h"
#include "core/Palette.h"
#include "core/PluginProfiles.h"
#include "core/PluginTypes.h"
#include "core/KitMap.h"
#include "core/KitMapJob.h"
#include "core/StyleGuide.h"
#include "core/StarterParts.h"
#include "core/Arrangement.h"
#include "core/GrooveGrabberLink.h"
#include "core/SketchPlayer.h"
#include "core/SongSession.h"
#include "core/PatternEdit.h"
#include "core/DrumLanes.h"
#include "core/Coach.h"
#include "core/HiddenSounds.h"
#include "core/Favorites.h"
#include "core/CloudLink.h"
#include "core/ForKoolaidMan.h"
#include <map>
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/DrumMapsPage.h"
#include <iostream>
#include <cstdlib>

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) { ++failures; std::cout << "  FAIL: " << what << std::endl; }
    }

    void section (const char* name)   { std::cout << "\n== " << name << std::endl; }

    const ss::PluginInfo* findPlugin (const ss::ScanResult& r, const juce::String& name)
    {
        for (auto& p : r.plugins)
            if (p.name == name) return &p;
        return nullptr;
    }

    void testPresetFormat()
    {
        section ("VST3 preset format");
        juce::StringPairArray a;
        a.set ("PlugInName", "HALion Sonic");
        a.set ("MusicalCategory", "Bass");
        a.set ("MusicalCharacter", "Warm & \"round\" <deep>");
        juce::MemoryBlock comp (64, true);
        auto mb = ss::makeVstPreset ("0123456789ABCDEF0123456789ABCDEF", comp, a);
        auto info = ss::parseVstPreset (static_cast<const juce::uint8*> (mb.getData()), mb.getSize());
        check (info.valid, "a preset we wrote reads back");
        check (info.hasInfo && info.attributes["MusicalCategory"] == "Bass", "its tags read back");
        check (info.attributes["MusicalCharacter"] == "Warm & \"round\" <deep>", "tags with XML characters survive");
        check (info.classId == "0123456789ABCDEF0123456789ABCDEF", "class ID");
        check (info.totalSize == (juce::int64) mb.getSize(), "total size is the whole preset");
        check (info.chunkIds.contains ("Comp") && info.chunkIds.contains ("Info"), "chunk list");

        auto cut = ss::parseVstPreset (static_cast<const juce::uint8*> (mb.getData()), mb.getSize() - 30);
        check (! cut.valid, "a cut-off preset is rejected");
        const char junk[] = "VST3 this is not really a preset at all, just text that starts the same way";
        check (! ss::parseVstPreset (reinterpret_cast<const juce::uint8*> (junk), sizeof (junk)).valid, "junk starting with VST3 is rejected");
        check (! ss::parseVstPreset (nullptr, 0).valid, "empty data is rejected");
    }

    void testHelpers()
    {
        section ("Helpers");
        check (ss::withCommas (0) == "0" && ss::withCommas (999) == "999" && ss::withCommas (1234567) == "1,234,567", "thousands separators");
        check (ss::keyName (9) == "A Major" && ss::keyName (21) == "A Minor" && ss::keyName (-1) == "no key", "key names");
        auto v = ss::parseLenientJson ("{ // comment\n \"a\": [1, 2, ], \"b\": \"x // not a comment\", /* block */ }");
        check (v.isObject() && v["a"].size() == 2 && v["b"].toString() == "x // not a comment", "lenient JSON (comments, trailing commas)");
        check (ss::normaliseName ("Native Instruments") == "nativeinstruments", "maker names");

        auto midi = ss::paths::tempDir().getChildFile ("tests/chords.mid");
        check (ss::writeTestChordClip (midi, 120.0), "test MIDI clip is written");
        juce::MidiFile mf;
        juce::FileInputStream in (midi);
        check (in.openedOk() && mf.readFrom (in), "test MIDI clip reads back");
        int noteOns = 0;
        double tempo = 0;
        if (mf.getNumTracks() > 0)
            for (auto* e : *mf.getTrack (0))
            {
                if (e->message.isNoteOn()) ++noteOns;
                if (e->message.isTempoMetaEvent()) tempo = 60.0 / e->message.getTempoSecondsPerQuarterNote();
            }
        check (noteOns == 16, "16 notes (4 chords of 4), got " + juce::String (noteOns));
        check (std::abs (tempo - 120.0) < 0.01, "tempo 120");

        const auto midiDrop = ss::describeDroppedFile (midi);
        check (midiDrop.startsWith ("chords.mid: MIDI file, 1 track with notes, 16 notes, about 4.0 bars at 120 BPM"), "dropped MIDI described: " + midiDrop);
        check (ss::describeDroppedFile (midi.getParentDirectory()).endsWith (": a folder"), "dropped folder");
        auto other = midi.getSiblingFile ("thing.xyz");
        other.replaceWithText ("hello");
        check (ss::describeDroppedFile (other) == "thing.xyz: .xyz file (5 B)", "dropped unknown file: " + ss::describeDroppedFile (other));
    }

    ss::ScanResult testScan (const sstest::FakeComputer& fc)
    {
        section ("Setup scan on a fake computer");
        std::atomic<bool> cancel { false };
        juce::StringArray stages;
        auto r = ss::runSetupScan (fc.loc, cancel, [&] (float, const juce::String& s) { stages.addIfNotAlreadyThere (s); });
        check (! r.cancelled, "scan finished");
        check (stages.size() > 4, "progress was reported");

        // plug-ins
        int vst3 = 0;
        for (auto& p : r.plugins) if (p.format == "VST3") ++vst3;
        check (vst3 == 11, "11 VST3 plug-ins, got " + juce::String (vst3));
        auto* halion = findPlugin (r, "HALion Sonic");
        check (halion != nullptr && halion->isInstrument && halion->vendor == "Steinberg Media Technologies", "HALion Sonic: instrument by Steinberg (JSON5 moduleinfo)");
        auto* plinko = findPlugin (r, "Plinko");
        check (plinko != nullptr && ! plinko->categoriesKnown && plinko->vendor == "Cymatics" && ! plinko->bundle, "Plinko: single file, maker from its folder");
        check (findPlugin (r, "Retrologue") != nullptr && findPlugin (r, "Retrologue")->categorySource == "moduleinfo",
               "Retrologue found inside the Cubase folder (moduleinfo in Contents/Resources)");
        auto* lab = findPlugin (r, "Analog Lab V");
        check (lab != nullptr && ! lab->bundle && lab->isInstrument && lab->categorySource == "Cubase", "Analog Lab V: type from Cubase's plug-in list");
        check (r.pluginTypesFromCubase == 1 && r.cubasePluginList.existsAsFile(), "Cubase's plug-in list read");
        auto* eq = findPlugin (r, "Pro-Q 3");
        check (eq != nullptr && ! eq->isInstrument && eq->categoriesKnown, "an effect isn't an instrument");

        // preset files
        check (r.presets.files == 3, "3 preset files, got " + juce::String (r.presets.files));
        check (r.presets.readable == 2 && r.presets.withTags == 1, "2 readable, 1 with tags");
        check (r.presets.byPlugin["HALion Sonic"] == 1 && r.presets.byPlugin["Retrologue"] == 1, "presets by plug-in (tags, then folder)");
        check (r.presets.categories["Piano"] == 1, "category from tags");
        check (ss::describeDroppedFile (fc.halionPreset).contains ("VST3 preset for HALion Sonic, tags: Piano / Piano|A. Piano"), "dropped preset described");

        // VST Sound
        check (r.vstSoundFiles == 2 && r.vstSounds.size() == 2, "two sound libraries found (one on another drive)");
        const ss::VstSoundProbeResult* lib = nullptr;
        for (auto& p : r.vstSounds) if (p.file == fc.vstSound) lib = &p;
        check (lib != nullptr, "the HALion library was looked into");
        if (lib != nullptr)
        {
            auto& p = *lib;
            check (p.presetNames == 2, "two preset names (ASCII + UTF-16), got " + juce::String (p.presetNames));
            check (p.sampleNames.contains ("Bright Grand") && p.sampleNames.contains ("Airy Pad"), "preset names read");
            check (p.embeddedPresets == 1 && p.embeddedWithTags == 1, "embedded preset with tags");
            check (p.plugins.count ("HALion Sonic") == 1 && p.categories.count ("Synth Pad") == 1, "embedded tags read");
            check (p.headerText.startsWith ("VSTSOUND"), "header shown");
            check (p.textAtStart.contains ("/.AppData/Steinberg/HALion Sonic/Factory Presets/Pianos/Bright Grand.vstpreset"), "readable text near the start");
        }
        // a preset inside a library can be copied out as its own .vstpreset file (the scan itself no longer does: that
        // was for the drag test, gone in 1.0.2)
        bool copied = false;
        if (lib != nullptr && lib->example.offset >= 0)
        {
            const auto dest = ss::paths::tempDir().getChildFile ("tests/copied out.vstpreset");
            if (ss::extractEmbeddedPreset (lib->file, lib->example.offset, lib->example.size, dest))
            {
                const auto fp = ss::readVstPreset (dest);
                copied = fp.valid && fp.attributes["MusicalCategory"] == "Synth Pad";
            }
        }
        check (copied, "a preset inside a sound library can be copied out, with its tags");

        // databases
        const ss::SqliteProbeResult* arturia = nullptr;
        const ss::SqliteProbeResult* mediabay = nullptr;
        for (auto& d : r.databases)
        {
            if (d.file == fc.arturiaDb) arturia = &d;
            if (d.file == fc.mediaBayDb) mediabay = &d;
        }
        check (arturia != nullptr && arturia->opened && arturia->kind == "Arturia presets", "Arturia database opened and recognised");
        auto insight = [] (const ss::SqliteProbeResult* db, const juce::String& title) -> juce::StringArray
        {
            if (db != nullptr)
                for (auto& [t, lines] : db->insights) if (t == title) return lines;
            return {};
        };
        if (arturia != nullptr)
        {
            const ss::SqliteTable* presetTable = nullptr;
            for (auto& tb : arturia->tables) if (tb.name == "Preset_Id") presetTable = &tb;
            check (presetTable != nullptr && presetTable->rows == 9 && presetTable->sampleRows.size() == 3, "Preset_Id: row count and sample rows");
            if (presetTable != nullptr && ! presetTable->sampleRows.isEmpty())
                check (presetTable->sampleRows[0].contains ("name=Classic Jun Keys") && presetTable->sampleRows[0].contains ("..."), "sample row text (cut at 14 columns)");
            check (insight (arturia, "Presets by instrument").contains ("Analog Lab | 7") && insight (arturia, "Presets by instrument").contains ("Prophet | 1"), "Arturia: presets by instrument");
            check (insight (arturia, "Presets by type").contains ("Keys | 1"), "Arturia: presets by type");
            check (insight (arturia, "Characteristics, genres and styles").contains ("Characteristics | Warm | 3"), "Arturia: characteristics");
            check (insight (arturia, "Genres").contains ("2 | Worship"), "Arturia: genres");
            check (insight (arturia, "Analog Lab factory presets by instrument").contains ("Analog Lab | Analog Lab V | 6"), "Arturia: factory presets by instrument");
            check (insight (arturia, "Analog Lab preset files by instrument (instrument | on disk | missing)").contains ("Analog Lab V | 4 | 2")
                   && insight (arturia, "Analog Lab preset files by instrument (instrument | on disk | missing)").contains ("Prophet V3 | 1 | 0"),
                   "Arturia: preset files on disk, per instrument");
            check (insight (arturia, "Instruments inside layered presets").contains ("Prophet V3 | 1")
                   && insight (arturia, "Analog Lab version tags (tag | value | presets)").contains ("ALVersionFirst | 5.0.0 | 1"), "Arturia: layers and version tags");
            check (insight (arturia, "Packs (name | factory | presets)").contains ("Analog Lab Factory | 1 | 8"), "Arturia: packs");
            check (insight (arturia, "Packs for sale marked as owned").contains ("Worship Keys | 60"), "Arturia: owned packs");
        }
        check (mediabay != nullptr && mediabay->opened && mediabay->kind == "Steinberg MediaBay", "MediaBay database found and recognised");
        check (insight (mediabay, "Presets by plug-in").contains ("HALion Sonic SE | 50"), "MediaBay: presets by plug-in");
        check (insight (mediabay, "Presets with tags").joinIntoString ("").startsWith ("52 | 51 | 50 | 50"), "MediaBay: how many presets have tags");
        check (insight (mediabay, "Most common MusicalCategory").contains ("Keyboard | 50"), "MediaBay: categories");
        check (insight (mediabay, "Examples: HALion Sonic SE").size() == 4, "MediaBay: examples");
        check (insight (mediabay, "Examples: your own presets").joinIntoString ("").contains ("My Keys"), "MediaBay: your own presets");
        check (fc.arturiaDb.existsAsFile() && ! fc.arturiaDb.getSiblingFile ("db.db3-wal").exists(), "original database untouched");

        // makers' folders
        bool cymatics = false, arturiaFolder = false;
        for (auto& v : r.vendorFolders)
        {
            if (v.vendor == "Cymatics")
                for (auto& [ext, n] : v.extensions) if (ext == ".cyp" && n == 2) cymatics = true;
            if (v.vendor == "Arturia") arturiaFolder = true;
        }
        check (cymatics, "Cymatics folder with its preset files");

        // privacy: private-looking files and folders are never listed or matched
        auto keyFolders = ss::findVendorFolders (fc.loc, "Key Compass");
        bool touchedSecret = false;
        for (auto& kf : keyFolders) if (kf.getFileName().containsIgnoreCase ("Secret")) touchedSecret = true;
        check (! touchedSecret, "a folder named like a secret key is never matched");
        auto steinbergFolders = ss::findVendorFolders (fc.loc, "Steinberg");
        check (steinbergFolders.contains (fc.driveD.getChildFile ("Steinberg")) && ! steinbergFolders.contains (fc.driveD.getChildFile ("Steinberg Backup")),
               "on the top of a drive, maker folders must match exactly");
        bool privateCounted = false, privateNamed = false;
        for (auto& v : r.vendorFolders)
            if (v.vendor == "Cymatics")
            {
                for (auto& [ext, n] : v.extensions) if (ext == "(private, not listed)") privateCounted = true;
                for (auto& [ext, names] : v.samples) for (auto& nm : names) if (nm.containsIgnoreCase ("license")) privateNamed = true;
            }
        check (privateCounted && ! privateNamed, "private-looking files are counted but never named");
        check (arturiaFolder, "Arturia folder");

        // Cubase + other apps
        check (r.cubase.size() == 2, "Cubase settings and install folders listed");
        check (r.siblings.songs.size() == 1 && r.siblings.songs[0].key == 21 && std::abs (r.siblings.songs[0].bpm - 92.0) < 0.01
               && r.siblings.songs[0].chords.size() == 7, "Key Compass song: A minor, 92 BPM, 7 chords");
        check (r.siblings.grooveGrabberKits == 1 && r.siblings.kitsByGenre["country"] == 1, "Groove Grabber kit");
        check (r.siblings.sampleSnaggerFiles == 1, "Sample Snagger library");
        return r;
    }

    void testReport (const ss::ScanResult& r, const sstest::FakeComputer& fc)
    {
        section ("Report");
        auto items = ss::summarise (r);
        check (items.size() >= 9, "summary rows");
        int ok = 0;
        for (auto& it : items) if (it.status > 0) ++ok;
        check (ok >= 8, "most rows found something, got " + juce::String (ok));

        const auto text = ss::buildReport (r, fc.loc);
        check (text.startsWith ("SONG SAVANT - SETUP REPORT"), "title");
        check (text.contains ("[OK]  Plug-ins: 11 VST3 plug-ins, 6 of them instruments"), "plug-in summary line");
        check (! text.containsIgnoreCase ("drag test") && ! text.contains ("-> Cubase"), "no drag test in the report (gone in 1.0.2)");
        check (text.contains ("table Preset_Id (9 rows)"), "database tables listed");
        check (text.contains ("~"), "paths shortened with ~");
        check (! text.contains (fc.loc.home.getFullPathName()), "the user's home folder is never written out");
        check (! text.containsIgnoreCase ("Secret"), "nothing private-looking in the report");
        const auto h = fc.loc.home.getFullPathName();
        check (fc.loc.tidy ("url=file://46" + h.replaceCharacter ('\\', '/') + "/Documents/x") == "url=file://46~/Documents/x", "home folder hidden in file:// links");
        check (fc.loc.tidy ("p=" + h.replaceCharacter ('/', '\\') + "\\Documents") == "p=~\\Documents", "home folder hidden with either slash");
        check (text.contains ("Back Roads  |  A Minor  |  92 BPM"), "Key Compass song listed");
        check (text.contains ("type from Cubase's list"), "where a plug-in's type came from");
        check (text.contains ("recognised as: Steinberg MediaBay") && text.contains ("recognised as: Arturia presets"), "recognised databases");
        bool mediaBayRow = false, arturiaRow = false;
        for (auto& it : items)
        {
            if (it.title == "Steinberg MediaBay") mediaBayRow = it.status == 1 && it.detail.contains ("52 presets (51 with a category)");
            if (it.title == "Arturia (Analog Lab)") arturiaRow = it.status == 1 && it.detail.contains ("9 presets, 3 instruments");
        }
        check (mediaBayRow, "summary: MediaBay (not the decoy database)");
        check (arturiaRow, "summary: Arturia");
    }

    void testCatalog (const sstest::FakeComputer& fc)
    {
        section ("Catalog");
        juce::String problem;
        auto mb = ss::readMediaBay (fc.mediaBayDb, problem);
        check (problem.isEmpty() && mb.size() == 51, "MediaBay: 51 instrument presets (effects left out), got " + juce::String ((int) mb.size()) + " " + problem);
        const ss::Sound* keys0 = nullptr;
        const ss::Sound* mine = nullptr;
        for (auto& snd : mb)
        {
            if (snd.name == "Keys 0") keys0 = &snd;
            if (snd.name == "My Keys") mine = &snd;
        }
        check (keys0 != nullptr && keys0->instrument == "HALion Sonic" && keys0->kind == ss::Kind::keys && keys0->detail == "E. Piano"
               && keys0->library == "HALion Sonic Library" && ! keys0->guessed, "MediaBay preset: name, instrument (SE -> HALion Sonic), kind, library");
        if (keys0 != nullptr)
            check (keys0->styles.contains ("Pop") && keys0->styles.contains ("Pop/Rock") && keys0->character.contains ("Warm"), "MediaBay preset: styles and character");
        check (mine != nullptr && mine->yours && mine->library == "Your presets" && mine->kind == ss::Kind::keys && mine->guessed, "your own preset, kind guessed");

        int arLeftOut = -1;
        auto ar = ss::readArturia (fc.arturiaDb, problem, &arLeftOut);
        check (ar.size() == 5, "Arturia: 5 presets (hidden one left out), got " + juce::String ((int) ar.size()));
        check (arLeftOut == 3, "Arturia: 3 left out (old Prophet V3, a layered preset using it, a missing file), got " + juce::String (arLeftOut));
        bool oldOnes = false;
        for (auto& snd : ar) oldOnes = oldOnes || snd.name == "75 Lead Soft" || snd.name == "Prophet Stack" || snd.name == "Lost File Pad";
        check (! oldOnes, "presets today's Analog Lab can't play are never suggested");
        std::map<juce::String, const ss::Sound*> byName;
        for (auto& snd : ar) byName[snd.name] = &snd;
        auto* pad = byName["Heaven Pad"];
        check (pad != nullptr && pad->kind == ss::Kind::pad && pad->owned && pad->styles.contains ("Worship") && pad->character.contains ("Warm")
               && pad->instrument == "Analog Lab V" && pad->origin == "Analog Lab (layered)" && pad->detail == "Warm Pad", "Arturia preset: kind, tags, instrument");
        check (byName["Jupiter Brass"] != nullptr && ! byName["Jupiter Brass"]->owned && byName["Jupiter Brass"]->origin == "Jup-8 V4", "a preset you'd have to buy");
        check (byName["My Analog Lab Bass"] != nullptr && byName["My Analog Lab Bass"]->owned && byName["My Analog Lab Bass"]->yours, "your own Analog Lab preset");

        auto cy = ss::readCymatics (fc.loc.cymaticsRoots);
        std::map<juce::String, const ss::Sound*> cyByName;
        for (auto& snd : cy) cyByName[snd.name] = &snd;
        check (cy.size() == 3, "Cymatics: 3 presets (Init and effects left out), got " + juce::String ((int) cy.size()));
        check (cyByName["Glass Bell"] != nullptr && cyByName["Glass Bell"]->instrument == "Cymatics Plinko" && cyByName["Glass Bell"]->kind == ss::Kind::pluck
               && cyByName["Glass Bell"]->library == "Factory", "Cymatics Plinko preset");
        check (cyByName["Warm Tape Keys"] != nullptr && cyByName["Warm Tape Keys"]->instrument == "Cymatics Daydream" && cyByName["Warm Tape Keys"]->library == "01 Pack"
               && cyByName["Warm Tape Keys"]->kind == ss::Kind::keys, "Cymatics Daydream preset");
        check (cyByName["BASS Apocalypse"] != nullptr && cyByName["BASS Apocalypse"]->kind == ss::Kind::bass && cyByName["BASS Apocalypse"]->yours, "Cymatics Pandora preset");

        auto files = ss::readPresetFiles (fc.loc);
        check (files.size() == 2, "preset files: 2 readable, got " + juce::String ((int) files.size()));
        for (auto& snd : files)
            if (snd.name == "Warm Grand") check (snd.kind == ss::Kind::piano && snd.instrument == "HALion Sonic" && ! snd.guessed, "preset file with its own tags");

        std::atomic<bool> cancel { false };
        auto cat = ss::buildCatalog (fc.loc, cancel);
        // + plug-ins: Groove Grabber and SSD Sampler (drums), FM8 (6 kinds), Mystery Keys (piano, from its own categories),
        //   Retrologue (synth: none of its presets are in this library)
        check (cat.sources.size() == 5 && cat.sounds.size() == 51 + 5 + 3 + 10 + 1, "catalog: 5 sources, 70 sounds (one a Groove Grabber kit), got "
               + juce::String ((int) cat.sounds.size()));
        check (cat.sounds.front().kind == ss::Kind::keys || cat.sounds.front().kind == ss::Kind::piano, "sorted by kind");
        check (cat.instruments().contains ("Analog Lab V") && cat.instruments().contains ("HALion Sonic") && cat.instruments().contains ("Cymatics Plinko"), "instruments");

        ss::SoundFilter f;
        f.text = "warm pad";
        auto hits = ss::findSounds (cat, f);
        check (hits.size() == 1 && cat.sounds[(size_t) hits[0]].name == "Heaven Pad", "search: every word must match");
        f.text = "";
        f.kinds = { ss::Kind::bass };
        hits = ss::findSounds (cat, f);
        check (hits.size() == 4, "filter by kind (owned only): 3 bass presets + FM8, got " + juce::String ((int) hits.size()));
        f.kinds.clear();
        f.text = "jupiter";
        check (ss::findSounds (cat, f).empty(), "presets you'd have to buy are hidden");
        f.ownedOnly = false;
        check (ss::findSounds (cat, f).size() == 1, "...unless you ask for them");
        f = {};
        f.instrument = "Cymatics Plinko";
        check (ss::findSounds (cat, f).size() == 1, "filter by instrument");
        f = {};
        f.yoursOnly = true;
        check (ss::findSounds (cat, f).size() == 4, "your own presets and kits");

        check (ss::howToLoad (*keys0).contains ("All Media") && ss::howToLoad (*pad).contains ("Analog Lab V")
               && ss::howToLoad (*byName["Jupiter Brass"]).startsWith ("Not owned"), "how to load");
        check (ss::whereToPaste (*keys0).contains ("MediaBay") && ss::whereToPaste (*pad).contains ("Analog Lab's search")
               && ss::whereToPaste (*cyByName["Glass Bell"]).contains ("Cymatics Plinko's preset list"), "where to paste depends on the library");
        check (ss::guessKind ("Bassoon Solo") == ss::Kind::woodwinds && ss::guessKind ("Deep Sub 808 Bass") == ss::Kind::bass
               && ss::guessKind ("Kick 808") == ss::Kind::drums && ss::guessKind ("Warm Rhodes") == ss::Kind::keys, "guessing a kind from words");
    }

    void testPluginSuggestions (const sstest::FakeComputer& fc)
    {
        section ("Plug-ins suggested as instruments");
        check (ss::profileFor ("SSDSampler5") != nullptr && juce::String (ss::profileFor ("SSDSampler5")->name) == "SSD Sampler 5", "known by name");
        check (ss::profileFor ("Vital") != nullptr && ss::profileFor ("SPL Vitalizer") == nullptr && ss::profileFor ("AudioLabs Gate") == nullptr
               && ss::profileFor ("Serum2") != nullptr, "short names must match the whole name");
        ss::PluginInfo plinko;
        plinko.name = "Plinko";
        plinko.file = fc.loc.vst3Folders.getFirst().getChildFile ("Cymatics/Plinko.vst3");
        check (ss::profileFor (plinko) != nullptr && juce::String (ss::profileFor (plinko)->name) == "Cymatics Plinko", "maker found from the folder");
        ss::PluginInfo fx;
        fx.name = "Serum FX";
        fx.categoriesKnown = true;
        check (ss::profileFor (fx) == nullptr, "an effect is never suggested as an instrument");

        std::atomic<bool> cancel { false };
        auto cat = ss::buildCatalog (fc.loc, cancel);
        std::map<juce::String, std::vector<const ss::Sound*>> plugins;
        for (auto& snd : cat.sounds)
            if (snd.source == "Plug-in") plugins[snd.name].push_back (&snd);
        juce::StringArray names;
        for (auto& [n, v] : plugins) names.add (n);
        check (plugins.size() == 5, "5 plug-ins suggested, got " + names.joinIntoString (", "));
        check (plugins["SSD Sampler 5"].size() == 1 && plugins["SSD Sampler 5"][0]->kind == ss::Kind::drums
               && plugins["SSD Sampler 5"][0]->detail == "Pick a kit in the plug-in", "SSD Sampler 5 for drums");
        check (plugins["Groove Grabber"].size() == 1 && plugins["Groove Grabber"][0]->kind == ss::Kind::drums, "Groove Grabber for drums");
        check (plugins["FM8"].size() == 6, "FM8 for several kinds");
        check (plugins["Mystery Keys"].size() == 1 && plugins["Mystery Keys"][0]->kind == ss::Kind::piano, "an unknown instrument goes by its own categories");
        check (plugins.count ("HALion Sonic") == 0 && plugins.count ("Analog Lab V") == 0 && plugins.count ("Cymatics Plinko") == 0,
               "instruments whose presets are listed aren't suggested twice");
        check (plugins["Retrologue"].size() == 1 && plugins["Retrologue"][0]->kind == ss::Kind::synth, "an instrument with no listed presets is suggested");
        check (plugins.count ("Odd Synth") == 0 && plugins.count ("SPL Vitalizer MK2-T") == 0 && plugins.count ("Pro-Q 3") == 0, "effects and unknowns left out");
        if (! plugins["SSD Sampler 5"].empty())
        {
            const auto& ssd = *plugins["SSD Sampler 5"][0];
            check (ss::howToLoad (ssd).contains ("SSD Sampler 5 (SSDSampler5 in your plug-in list)") && ss::whereToPaste (ssd).contains ("instrument list")
                   && ss::nameToCopy (ssd) == "SSDSampler5", "how to load a plug-in, and the name your DAW knows it by");
            ss::PartSpec drums;
            drums.role = "Drums";
            drums.kinds = { ss::Kind::drums };
            ss::Sound preset = ssd;
            preset.source = "MediaBay";
            const auto brief = ss::readBrief ("rock", {}, {});
            check (ss::scoreSound (ssd, drums, brief) < ss::scoreSound (preset, drums, brief), "a real preset beats a plug-in suggestion");
        }
    }

    void testPluginCheck (const sstest::FakeComputer& fc)
    {
        section ("Finding out what a plug-in is (Song Savant Scanner)");
        const juce::File scanner (SS_TEST_SCANNER);
        const juce::File realPlugin (SS_TEST_VST3);
        check (scanner.existsAsFile() && realPlugin.exists(), "the scanner and the Song Savant plug-in were built");

        // a copy of the real plug-in without its moduleinfo.json, so nothing on disk says what it is
        const auto copyDir = fc.loc.home.getChildFile ("Plug-ins to check");
        const auto copy = copyDir.getChildFile (realPlugin.getFileName());   // a bundle's name must match the file inside
        copyDir.createDirectory();
        check (realPlugin.isDirectory() ? realPlugin.copyDirectoryTo (copy) : realPlugin.copyFileTo (copy), "copied the plug-in");
        copy.getChildFile ("Contents/Resources/moduleinfo.json").deleteFile();
        copy.getChildFile ("Contents/moduleinfo.json").deleteFile();

        std::vector<ss::PluginInfo> list (2);
        list[0].name = "Song Savant (copy)";
        list[0].format = "VST3";
        list[0].file = copy;
        list[1].name = "Odd Synth";
        list[1].format = "VST3";
        list[1].file = fc.loc.vst3Folders.getFirst().getChildFile ("Odd Synth.vst3");

        std::atomic<bool> cancel { false };
        const auto one = ss::checkPlugin (copy, scanner, cancel);
        check (one.ok && one.instrument && one.category.contains ("Instrument") && one.vendor == "Grabber Audio",
               "the scanner says what the plug-in is: " + one.category + " by " + one.vendor);
        check (! ss::checkPlugin (list[1].file, scanner, cancel).ok, "a file that isn't really a plug-in fails safely");

       #if JUCE_WINDOWS
        _putenv_s ("SS_SCANNER", scanner.getFullPathName().toRawUTF8());
       #else
        setenv ("SS_SCANNER", scanner.getFullPathName().toRawUTF8(), 1);
       #endif
        check (ss::pluginsToCheck (list).size() == 2, "both need checking");
        int calls = 0;
        check (ss::checkPlugins (ss::pluginsToCheck (list), cancel, 120, [&calls] (int, int) { ++calls; }) == 2 && calls >= 2, "checked both, with progress");
        check (ss::pluginsToCheck (list).empty(), "each plug-in is checked only once (even the one that failed)");
        ss::applyKnownTypes (list);
        check (list[0].categoriesKnown && list[0].isInstrument && list[0].categorySource == "checked" && list[0].categories.contains ("Instrument"),
               "the answer is remembered");
        check (! list[1].categoriesKnown, "a failed check doesn't make anything up");
        check (ss::paths::appDataDir().getChildFile ("plugin-types.json").existsAsFile(), "remembered in Song Savant's own folder");

        std::atomic<bool> stop { true };
        check (! ss::checkPlugin (copy, scanner, stop).ok, "a check can be stopped");
       #if JUCE_WINDOWS
        _putenv_s ("SS_SCANNER", "");
       #else
        unsetenv ("SS_SCANNER");
       #endif
        copyDir.deleteRecursively();
    }

    // made-up drum sounds, 1.2 seconds at 44.1 kHz
    std::vector<float> synthHit (const juce::String& what)
    {
        const double sr = 44100.0;
        std::vector<float> x ((size_t) (sr * 1.2), 0.0f);
        juce::Random rng (42);
        auto noise = [&rng] { return rng.nextFloat() * 2.0f - 1.0f; };
        auto filtered = [&] (std::vector<float> v, juce::IIRCoefficients c, int passes)
        {
            for (int p = 0; p < passes; ++p) { juce::IIRFilter f; f.setCoefficients (c); f.processSamples (v.data(), (int) v.size()); }
            return v;
        };
        std::vector<float> white (x.size());
        for (auto& v : white) v = noise();
        double phase = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            if (what == "kick")
            {
                phase += juce::MathConstants<double>::twoPi * (50.0 + 100.0 * std::exp (-t / 0.03)) / sr;
                x[i] = (float) (std::sin (phase) * std::exp (-t / 0.06));
            }
            else if (what == "808")  x[i] = (float) (std::sin (juce::MathConstants<double>::twoPi * 45.0 * t) * std::exp (-t / 0.35));
            else if (what == "tom")  x[i] = (float) (std::sin (juce::MathConstants<double>::twoPi * 120.0 * t) * std::exp (-t / 0.1));
            else if (what == "high tom") x[i] = (float) (std::sin (juce::MathConstants<double>::twoPi * 600.0 * t) * std::exp (-t / 0.1));
            else if (what == "kick up")
            {
                phase += juce::MathConstants<double>::twoPi * (200.0 + 400.0 * std::exp (-t / 0.015)) / sr;
                x[i] = (float) (std::sin (phase) * std::exp (-t / 0.03));
            }
            else if (what == "cowbell")
                x[i] = (float) ((0.6 * std::sin (juce::MathConstants<double>::twoPi * 800.0 * t) + 0.4 * std::sin (juce::MathConstants<double>::twoPi * 540.0 * t))
                                * std::exp (-t / 0.06));
        }
        if (what == "snare" || what == "snare up")
        {
            const bool up = what == "snare up";      // the same snare played an octave higher
            const auto n = filtered (white, juce::IIRCoefficients::makeLowPass (sr, up ? 10000.0 : 5000.0), 2);
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double t = (double) i / sr;
                x[i] = (float) (n[i] * std::exp (-t / (up ? 0.025 : 0.05))
                                + 0.6 * std::sin (juce::MathConstants<double>::twoPi * (up ? 380.0 : 190.0) * t) * std::exp (-t / (up ? 0.02 : 0.04)));
            }
        }
        else if (what == "clap")
        {
            auto n = filtered (white, juce::IIRCoefficients::makeBandPass (sr, 1800.0, 1.0), 1);
            for (size_t i = 0; i < x.size(); ++i)
            {
                const double t = (double) i / sr;
                double a = 0;
                for (double b : { 0.0, 0.011, 0.022, 0.033 }) if (t >= b) a = std::max (a, std::exp (-(t - b) / 0.002));
                if (t >= 0.033) a = std::max (a, 0.5 * std::exp (-(t - 0.033) / 0.05));
                x[i] = (float) (n[i] * 3.0 * a);
            }
        }
        else if (what == "closed hat" || what == "open hat" || what == "cymbal")
        {
            const auto n = filtered (white, juce::IIRCoefficients::makeHighPass (sr, 7000.0), 2);
            const double tau = what == "closed hat" ? 0.015 : what == "open hat" ? 0.12 : 0.5;
            for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (n[i] * std::exp (-((double) i / sr) / tau));
        }
        return x;
    }

    void testKitMap()
    {
        section ("Mapping a drum kit");
        const std::pair<const char*, const char*> sounds[] = { { "kick", "Kick" }, { "808", "808" }, { "snare", "Snare" }, { "clap", "Clap" },
                                                               { "closed hat", "Closed Hat" }, { "open hat", "Open Hat" }, { "cymbal", "Cymbal" },
                                                               { "tom", "Tom" } };
        for (auto& [what, expected] : sounds)
        {
            const auto x = synthHit (what);
            const auto f = ss::analyseHit (x.data(), (int) x.size(), 44100.0);
            const auto got = ss::classifyHit (f);
            check (got == expected, juce::String (what) + " heard as " + got + "  (low " + juce::String (f.lowRatio, 2) + ", high " + juce::String (f.highRatio, 2)
                                    + ", zcr " + juce::String ((int) f.zcr) + ", decay " + juce::String (f.decay, 2) + " s, pitch " + juce::String ((int) f.pitchHz)
                                    + " Hz, bursts " + juce::String (f.bursts) + ")");
        }
        // played higher up the keyboard: pitched sounds mustn't pass for snares (the owner's Beat Box, C3 to C6)
        const std::pair<const char*, juce::StringArray> pitched[] = { { "high tom", { "Tom", "Perc" } }, { "kick up", { "Kick", "Tom", "Perc" } },
                                                                      { "cowbell", { "Perc" } }, { "snare up", { "Snare" } } };
        for (auto& [what, allowed] : pitched)
        {
            const auto x = synthHit (what);
            const auto f = ss::analyseHit (x.data(), (int) x.size(), 44100.0);
            const auto got = ss::classifyHit (f);
            check (allowed.contains (got), juce::String (what) + " heard as " + got + "  (tonal " + juce::String (f.tonal, 2) + " at " + juce::String ((int) f.toneHz)
                                           + " Hz, zcr " + juce::String ((int) f.zcr) + ", decay " + juce::String (f.decay, 2) + " s)");
        }
        // the kinds of sound in the owner's Beat Box (Analog Lab), as Song Savant measures them (round numbers)
        {
            auto hit = [] (float tonal, float tone, float lowHz, float zcr, float decay, float low, float body, float high, int bursts)
            {
                ss::HitFeatures f;
                f.peak = 0.3f; f.tonal = tonal; f.toneHz = tone; f.pitchHz = lowHz; f.zcr = zcr; f.decay = decay;
                f.lowRatio = low; f.bodyRatio = body; f.highRatio = high; f.bursts = bursts;
                return ss::classifyHit (f);
            };
            const auto kick = hit (0.9f, 800, 25, 350, 0.13f, 0.95f, 0.97f, 0.0f, 3);
            const auto snare = hit (0.8f, 120, 130, 1900, 0.15f, 0.45f, 0.9f, 0.0f, 2);     // pitched, but noisier than the pitch explains
            const auto tom = hit (0.8f, 100, 95, 360, 0.17f, 0.65f, 0.94f, 0.0f, 2);
            const auto breathyTom = hit (0.3f, 150, 130, 1550, 0.3f, 0.15f, 0.48f, 0.0f, 1); // noisy, but low, dark and ringing
            const auto perc = hit (0.94f, 720, 500, 1800, 0.09f, 0.0f, 0.01f, 0.0f, 1);
            check (kick == "Kick" && snare == "Snare" && tom == "Tom" && breathyTom == "Tom" && perc == "Perc",
                   "Beat Box's sounds: " + kick + ", " + snare + ", " + tom + ", " + breathyTom + ", " + perc);
        }
        std::vector<float> quiet (44100, 0.0f);
        check (ss::classifyHit (ss::analyseHit (quiet.data(), (int) quiet.size(), 44100.0)).isEmpty(), "a silent key is left out");

        ss::KitMap k;
        k.name = "Beat Box";
        k.plugin = "Analog Lab V";
        for (auto [note, kind] : std::initializer_list<std::pair<int, const char*>> { { 36, "Kick" }, { 38, "Snare" }, { 42, "Closed Hat" }, { 45, "Tom" },
                                                                                       { 47, "Tom" }, { 48, "Tom" }, { 35, "Kick" }, { 46, "Open Hat" } })
        {
            ss::KitPad p;
            p.note = note;
            p.kind = kind;
            k.pads.push_back (p);
        }
        ss::nameKitPads (k);
        juce::StringArray names;
        for (auto& p : k.pads) names.add (ss::noteName (p.note) + " " + p.name);
        check (names.joinIntoString (", ") == "B0 Kick, C1 Kick 2, D1 Snare, F#1 Closed Hat, A1 Low Tom, A#1 Open Hat, B1 Mid Tom, C2 High Tom",
               "pads named and in order: " + names.joinIntoString (", "));
        check (! k.oneSound && k.ok(), "a real kit");
        check (ss::noteName (60) == "C3" && ss::noteName (36) == "C1", "Cubase's note names");

        const auto back = ss::kitMapFromJson (juce::JSON::parse (juce::JSON::toString (ss::kitMapToJson (k))));
        check (back.name == "Beat Box" && back.pads.size() == k.pads.size() && back.pads[3].name == "Closed Hat", "a kit map survives the trip from the helper");

        const auto xml = juce::parseXML (ss::makeCubaseDrumMap (k));
        bool ok = xml != nullptr && xml->hasTagName ("DrumMap");
        int items = 0;
        juce::String at36, firstInOrder;
        if (ok)
            for (auto* list : xml->getChildWithTagNameIterator ("list"))
            {
                if (list->getStringAttribute ("name") == "Map")
                    for (auto* item : list->getChildIterator())
                    {
                        ++items;
                        int in = -1;
                        juce::String nm;
                        for (auto* field : item->getChildIterator())
                        {
                            if (field->getStringAttribute ("name") == "INote") in = field->getIntAttribute ("value");
                            if (field->getStringAttribute ("name") == "Name") nm = field->getStringAttribute ("value");
                        }
                        if (in == 36) at36 = nm;
                    }
                if (list->getStringAttribute ("name") == "Order" && list->getFirstChildElement() != nullptr)
                    firstInOrder = list->getFirstChildElement()->getStringAttribute ("value");
            }
        check (ok && items == 128 && at36 == "Kick 2" && firstInOrder == "35", "a Cubase drum map: 128 keys, named, the kit first");
        const auto file = ss::saveCubaseDrumMap (k);
        check (file.getFileName() == "Beat Box.drm" && file.getParentDirectory() == ss::drumMapsFolder() && file.loadFileAsString().contains ("Closed Hat"),
               "saved in Documents/Song Savant/Drum Maps");

        // renaming by hand: picking another kind renumbers; a typed name is kept as it is
        {
            auto edited = k;
            for (auto& p : edited.pads)
            {
                if (p.note == 38) p.kind = "Rim";                       // was Snare
                if (p.note == 47) { p.name = "Big Floor Tom"; p.custom = true; }
            }
            ss::nameKitPads (edited);
            juce::StringArray after;
            for (auto& p : edited.pads) after.add (p.name);
            check (after.joinIntoString (", ") == "Kick, Kick 2, Rim, Closed Hat, Low Tom, Open Hat, Big Floor Tom, High Tom",
                   "renamed pads: " + after.joinIntoString (", "));
            const auto again = ss::kitMapFromJson (juce::JSON::parse (juce::JSON::toString (ss::kitMapToJson (edited))));
            check (again.pads[6].custom && again.pads[6].name == "Big Floor Tom" && ss::makeCubaseDrumMap (again).contains ("Big Floor Tom"),
                   "a typed name is kept, and goes in the drum map");
            check (ss::padKinds().contains ("Rim") && ss::padKinds().contains ("Cowbell"), "names to choose from");
        }

        // one recording stretched over several keys
        {
            const double sr = 44100.0;
            juce::Random rng (7);
            std::vector<float> rec ((size_t) sr);
            for (size_t i = 0; i < rec.size(); ++i)
            {
                const double t = (double) i / sr;
                rec[i] = (float) (std::sin (juce::MathConstants<double>::twoPi * 120.0 * t) * std::exp (-t / 0.12)
                                  + (rng.nextFloat() * 2.0f - 1.0f) * 0.5 * std::exp (-t / 0.006));
            }
            auto played = [&rec] (int semitones)       // the recording on a key `semitones` up
            {
                const double rate = std::pow (2.0, semitones / 12.0);
                std::vector<float> out;
                for (double pos = 0; pos + 1 < (double) rec.size(); pos += rate)
                {
                    const auto j = (size_t) pos;
                    out.push_back ((float) (rec[j] + (rec[j + 1] - rec[j]) * (pos - (double) j)));
                }
                return out;
            };
            const float same = ss::pitchedCopyMatch (played (11), played (12), sr);
            const float other = ss::pitchedCopyMatch (synthHit ("tom"), synthHit ("snare"), sr);
            check (same > 0.85f && other < 0.5f, "the same recording a semitone higher is spotted (" + juce::String (same, 2) + "), a different sound isn't ("
                                                 + juce::String (other, 2) + ")");

            ss::KitMap zoned;
            const char* kinds[] = { "Tom", "Tom", "Tom", "Perc", "Perc", "Snare", "Snare", "Snare", "Perc" };
            const float matches[] = { 0.0f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.9f, 0.2f };
            for (int i = 0; i < 9; ++i)
            {
                ss::KitPad pad;
                pad.note = 60 + i;
                pad.kind = kinds[i];
                pad.matchBelow = matches[i];
                zoned.pads.push_back (pad);
            }
            ss::groupPitchedZones (zoned);
            juce::StringArray after;
            for (auto& pad : zoned.pads) after.add (pad.kind);
            check (after.joinIntoString (",") == "Tom,Tom,Tom,Tom,Tom,Tom,Tom,Tom,Perc", "a zone is called what its lowest keys sound like: " + after.joinIntoString (","));
        }

        // picking pads to rename (the owner's video: closing the menu forgot the first pad, so shift-click did nothing)
        {
            ss::ui::RangePicker pick;
            pick.press (5, false);
            pick.menuClosed();                     // the menu for pad 5 was closed without choosing
            pick.press (12, true);                 // then shift-click on pad 12
            const bool shiftOk = pick.first == 5 && pick.last == 12;
            pick.press (20, false);                // a plain click starts again
            pick.drag (16);                        // dragging up to pad 16
            check (shiftOk && pick.first == 16 && pick.last == 20 && pick.picked (18) && ! pick.picked (21),
                   "a range: shift-click after closing the menu, or drag across pads");
        }

        ss::KitMap chromatic;                      // one 808 played up and down the keyboard
        for (int n = 24; n < 60; ++n) { ss::KitPad p; p.note = n; p.kind = "808"; chromatic.pads.push_back (p); }
        ss::nameKitPads (chromatic);
        check (chromatic.oneSound, "one sound across the keyboard is spotted (no drum map needed)");
    }

    void testKitMapping (const sstest::FakeComputer& fc)
    {
        section ("Mapping a real kit plug-in (Song Savant Scanner)");
        const juce::File kit (SS_TEST_KIT_VST3), scanner (SS_TEST_SCANNER);
        check (kit.isDirectory() && scanner.existsAsFile(), "the test kit and the scanner were built");

        // the kit's class ID, from its own info, so a preset can be made for it
        juce::String cid;
        const auto moduleInfo = ss::parseLenientJson (kit.getChildFile ("Contents/Resources/moduleinfo.json").loadFileAsString());
        if (auto* classes = moduleInfo["Classes"].getArray())
            for (auto& c : *classes)
                if (c["Category"].toString() == "Audio Module Class") cid = c["CID"].toString();
        check (cid.length() == 32, "the test kit's class ID: " + cid);

        const auto presets = fc.loc.home.getChildFile ("Documents/VST3 Presets/Grabber Audio/SS Test Kit");
        auto writePreset = [&] (const juce::String& name, const juce::String& classId, const juce::String& state)
        {
            juce::StringPairArray attrs;
            attrs.set ("PlugInName", "SS Test Kit");
            juce::MemoryBlock comp (state.toRawUTF8(), state.getNumBytesAsUTF8());
            const auto f = presets.getChildFile (name + ".vstpreset");
            presets.createDirectory();
            const auto data = ss::makeVstPreset (classId, comp, attrs);
            f.replaceWithData (data.getData(), data.getSize());
            return f;
        };
        const auto good = writePreset ("Beat Box", cid, "SSTESTKIT on");
        const auto silent = writePreset ("Switched Off", cid, "SSTESTKIT off");
        const auto wrong = writePreset ("Someone Else's", "0123456789ABCDEF0123456789ABCDEF", "SSTESTKIT on");

        auto loc = fc.loc;
        loc.vst3Folders = { kit.getParentDirectory() };
        const auto installed = ss::scanInstalledPlugins (loc);
        const auto found = ss::pluginForPreset (good, installed);
        check (found.problem.isEmpty() && found.name == "SS Test Kit" && found.file == kit, "the preset's plug-in is found: " + found.name + found.problem);
        check (ss::pluginForPreset (fc.halionPreset, installed).problem.contains ("Couldn't find"), "a preset for a plug-in you don't have says so");

       #if JUCE_WINDOWS
        _putenv_s ("SS_SCANNER", scanner.getFullPathName().toRawUTF8());
       #else
        setenv ("SS_SCANNER", scanner.getFullPathName().toRawUTF8(), 1);
       #endif
        auto map = [&] (const juce::File& preset)
        {
            ss::KitMapJob job;
            job.timeoutSeconds = 150;
            const int g = job.generation();
            juce::StringArray statuses;
            job.start (preset, loc);
            for (int i = 0; i < 3200 && job.generation() == g; ++i)
            {
                juce::Thread::sleep (50);
                statuses.addIfNotAlreadyThere (job.status().upToFirstOccurrenceOf (" (", false, false));
            }
            auto r = job.result();
            return std::make_pair (r != nullptr ? *r : ss::KitMap(), statuses);
        };

        const auto [k, statuses] = map (good);
        juce::StringArray got, zone;
        int zoneToms = 0;
        for (auto& p : k.pads)
        {
            if (p.note < 60) got.add (ss::noteName (p.note) + " " + p.kind);
            else { zone.add (ss::noteName (p.note) + " " + p.kind + " " + juce::String (p.matchBelow, 2)); if (p.kind == "Tom") ++zoneToms; }
        }
        check (k.ok() && got.joinIntoString (", ") == "B0 808, C1 Kick, D1 Snare, D#1 Clap, F#1 Closed Hat, A1 Tom, A#1 Open Hat, C2 Tom, C#2 Cymbal",
               "every pad found and heard right: " + got.joinIntoString (", ") + k.error);
        check (zone.size() == 24 && zoneToms == 24, "one tom stretched over C3 to B4 is toms all the way up: " + zone.joinIntoString (", "));
        check (k.name == "Beat Box" && k.plugin == "SS Test Kit" && ! k.oneSound, "the map is named after the preset, and it's a kit (not one sound)");
        check (statuses.joinIntoString ("|").contains ("Playing key"), "progress is shown while it plays: " + statuses.joinIntoString (" | "));
        const auto drm = ss::saveCubaseDrumMap (k);
        check (drm.existsAsFile() && drm.loadFileAsString().contains ("Tom 24"), "saved as a Cubase drum map");

        const auto off = map (silent).first;
        check (! off.ok() && off.error.contains ("No key made a sound"), "the preset is really loaded (switched off, it stays silent): " + off.error);
        const auto other = map (wrong).first;
        check (! other.ok() && other.error.contains ("isn't for"), "a preset made for another plug-in is refused: " + other.error);

       #if JUCE_WINDOWS
        _putenv_s ("SS_SCANNER", "");
       #else
        unsetenv ("SS_SCANNER");
       #endif
        presets.getParentDirectory().deleteRecursively();   // leave the fake computer as it was
    }

    void testStyleGuide()
    {
        section ("Style knowledge");
        int complete = 0, total = 0;
        juce::StringArray thin;
        for (int g = 0; g < ss::numGenres; ++g)
            for (auto* st : ss::stylesFor ((ss::Genre) g))
            {
                ++total;
                const auto guide = ss::styleGuide ((ss::Genre) g, st->id);
                const bool ok = guide.summary.isNotEmpty() && guide.tempo.isNotEmpty() && guide.sounds.size() >= 3 && guide.drums.size() >= 2
                                && guide.harmony.size() >= 2 && guide.arrangement.size() >= 1 && guide.mix.size() >= 1 && guide.tips.size() >= 1
                                && ! guide.progressions.empty() && guide.groove.lanes.count ("kick") + guide.groove.lanes.count ("tomlow") > 0;
                if (ok) ++complete; else thin.add (st->id);
            }
        check (complete == total && total == 50, "every genre and style has its knowledge: " + juce::String (complete) + " of " + juce::String (total)
                                                  + (thin.isEmpty() ? juce::String() : " (missing: " + thin.joinIntoString (", ") + ")"));
        const auto drill = ss::styleGuide (ss::Genre::trap, "trap.ukdrill");
        const auto trap = ss::styleGuide (ss::Genre::trap);
        check (drill.name == "UK Drill" && drill.bassStyle == "808glide" && drill.summary.contains ("drill") && drill.mix == trap.mix
               && drill.groove.steps == 32 && drill.groove.lanes.at ("hat").length() == 32,
               "a style adds to its genre (UK drill: its own drums and summary, trap's mix tips)");
        check (ss::styleGuide (ss::Genre::country, "country.rap").bass.joinIntoString (" ").contains ("808 goes with the drums"),
               "country rap knows the 808 goes with the drums");
    }

    void testStarterParts()
    {
        section ("Starter MIDI parts");
        auto name = [] (const juce::String& numeral, int tonic, bool minor) { auto c = ss::chordFromRoman (numeral, tonic, minor, false); return c ? c->name : juce::String ("?"); };
        check (name ("i", 9, true) == "Am" && name ("VI", 9, true) == "F" && name ("III", 9, true) == "C" && name ("VII", 9, true) == "G",
               "Roman numerals in A minor: i VI III VII = Am F C G");
        auto bVII = ss::chordFromRoman ("bVII", 0, false, false);
        check (bVII && bVII->name == "Bb" && name ("ii7", 0, false) == "Dm7" && name ("IVmaj7", 0, false) == "Fmaj7" && name ("i9", 9, true) == "Am9",
               "flats, 7ths and 9ths: bVII, ii7, IVmaj7, i9");
        auto fs = ss::chordFromName ("F#m7");
        auto gb = ss::chordFromName ("G/B");
        auto sus = ss::chordFromName ("Csus2");
        check (fs && fs->root == 6 && fs->intervals == std::vector<int> ({ 0, 3, 7, 10 }) && gb && gb->root == 7 && gb->name == "G/B" && gb->lowest() == 11
               && sus && sus->pitchClasses() == std::vector<int> ({ 0, 2, 7 }) && ! ss::chordFromName ("hello"), "chord names: F#m7, G/B (B in the bass), Csus2");
        {
            // chords typed in: the name as Song Savant shows it, and its notes (over the root)
            auto spells = [] (const juce::String& typed, const char* shown, std::vector<int> want)
            {
                const auto c = ss::chordFromTyped (typed);
                if (! c.has_value()) return false;
                std::vector<int> got;
                for (auto pc : c->pitchClasses()) got.push_back (((pc - c->root) % 12 + 12) % 12);
                std::sort (got.begin(), got.end());
                std::sort (want.begin(), want.end());
                return c->name == shown && got == want;
            };
            check (spells ("Fm9", "Fm9", { 0, 3, 7, 10, 2 }) && spells ("Bb13", "Bb13", { 0, 4, 7, 10, 2, 9 }) && spells ("EbMaj9", "Ebmaj9", { 0, 4, 7, 11, 2 })
                       && spells ("Cm9", "Cm9", { 0, 3, 7, 10, 2 }),
                   "typed: Fm9, Bb13, EbMaj9 (shown Ebmaj9), Cm9 spell their notes");
            check (spells ("CM7", "Cmaj7", { 0, 4, 7, 11 }) && spells ("C-7", "Cm7", { 0, 3, 7, 10 }) && spells ("Cmin9", "Cm9", { 0, 3, 7, 10, 2 })
                       && spells (juce::String::fromUTF8 ("C\xc3\xb8"), "Cm7b5", { 0, 3, 6, 10 }) && spells ("Cm7b5", "Cm7b5", { 0, 3, 6, 10 })
                       && spells (juce::String::fromUTF8 ("C\xc2\xb0" "7"), "Cdim7", { 0, 3, 6, 9 }) && spells ("CmM7", "Cm(maj7)", { 0, 3, 7, 11 })
                       && spells ("C7(b9)", "C7b9", { 0, 4, 7, 10, 1 }) && spells ("Csus", "Csus4", { 0, 5, 7 }) && spells ("C6/9", "C6/9", { 0, 4, 7, 9, 2 })
                       && spells ("Am11", "Am11", { 0, 3, 7, 10, 2, 5 }) && spells ("G13sus4", "G13sus4", { 0, 5, 7, 10, 2, 9 }) && spells ("E5", "E5", { 0, 7 })
                       && spells ("D/F#", "D/F#", { 0, 4, 7 }) && spells ("C/Bb", "C/Bb", { 0, 4, 7, 10 }) && spells ("ebmaj7", "Ebmaj7", { 0, 4, 7, 11 })
                       && spells ("Cadd9", "Cadd9", { 0, 4, 7, 2 }) && spells ("Cmaj", "C", { 0, 4, 7 }),
                   "typed the ways charts write them: CM7, C-7, Cmin9, C(half-dim), C(dim)7, CmM7, C7(b9), Csus, C6/9, Am11, G13sus4, E5, D/F#, C/Bb");
            check (! ss::chordFromTyped ("Cxyz") && ! ss::chordFromTyped ("H7") && ! ss::chordFromTyped ("Cmaj9/Q") && ! ss::chordFromTyped ("Cmajadd9")
                       && ss::chordFromName ("Cxyz").has_value() && ss::chordFromName ("Cxyz")->name == "C" && ss::chordFromName ("Cm7add13")->name == "Cm",
                   "a chord it doesn't know is refused when typed (old songs still open as the plain chord)");
            juce::String notKnown;
            const auto prog = ss::chordsFromTyped ("Fm9 Bb13  EbMaj9, Cm9", notKnown);
            const auto bars = ss::chordsFromTyped ("Am | F | C - G", notKnown);
            juce::String bad;
            ss::chordsFromTyped ("Am F Hm7 G", bad);
            check (prog.joinIntoString (" ") == "Fm9 Bb13 Ebmaj9 Cm9" && bars.joinIntoString (" ") == "Am F C G" && notKnown.isEmpty() && bad == "Hm7",
                   "a progression typed in: Fm9 Bb13 Ebmaj9 Cm9; Am | F | C - G; and the word it can't read (Hm7)");
            {
                // a few chords in a bar (1.24.3): their beats in brackets, or bar lines
                auto beats = [] (const juce::String& typed)
                {
                    juce::String bad2;
                    juce::StringArray out;
                    for (auto& tc : ss::chordsWithBeats (typed, bad2))
                        out.add (tc.name + ":" + (tc.steps % 4 == 0 ? juce::String (tc.steps / 4) : juce::String (tc.steps / 4.0)));
                    return bad2.isNotEmpty() ? "?" + bad2 : out.joinIntoString (" ");
                };
                const auto owner = beats ("Fm9, Bb13, Ebmaj9, Cm9 (1 beat), Dm7b5 (1 beat). Bb7 (2 beats)");
                const auto bars = beats ("Fm9 | Bb13 | Ebmaj9 | Cm9 Dm7b5 Bb7");
                const auto slash = beats ("| Cm9 / Dm7b5 Bb7 |");
                const auto two = beats ("Am | F C | G");
                const auto onto = beats ("Cm9(2) G7(2)");
                check (owner == "Fm9:0 Bb13:0 Ebmaj9:0 Cm9:1 Dm7b5:1 Bb7:2" && bars == "Fm9:0 Bb13:0 Ebmaj9:0 Cm9:1 Dm7b5:1 Bb7:0"
                           && slash == "Cm9:2 Dm7b5:1 Bb7:0" && two == "Am:0 F:2 C:0 G:0" && onto == "Cm9:2 G7:2",
                       "chords with their beats: " + owner + " / " + bars + " / " + slash + " / " + two + " / " + onto);
                // (1.27.0) note lengths: 1/8 an 8th (half a beat), 1/4 a beat, dotted, the words, and beats with a point
                const auto lengths = beats ("C (1/8) G (1/4) Am (1/2) F (1/16) Dm (1/4.) Em (3/8) Bb (1/1)");
                const auto words = beats ("C (8th) G (quarter) Am (half note) F (dotted quarter) Dm (whole) Em (16th)");
                const auto points = beats ("C (.5) G (1.5) Am(.25) F (2.75 beats)");
                const auto inBars = beats ("| C (1/8) G | Am |");
                const auto chordStays = beats ("C7(9) G7(b9)");
                const auto triplet = beats ("C (1/12) G");
                const auto tooShort = beats ("C (1/32) G");
                check (lengths == "C:0.5 G:1 Am:2 F:0.25 Dm:1.5 Em:1.5 Bb:4" && words == "C:0.5 G:1 Am:2 F:1.5 Dm:4 Em:0.25"
                           && points == "C:0.5 G:1.5 Am:0.25 F:2.75" && inBars == "C:0.5 G:0 Am:0" && chordStays == "?C7(9)"
                           && triplet == "?(1/12)" && tooShort == "?(1/32)",
                       "chords with note lengths: " + lengths + " / " + words + " / " + points + " / " + inBars + " / " + chordStays + " / "
                           + triplet + " / " + tooShort);
            }
            const auto r1 = ss::chordFromRoman (juce::String::fromUTF8 ("vii\xc3\xb8" "7"), 0, false, false);
            const auto r2 = ss::chordFromRoman ("ii9", 0, false, false);
            check (r1 && r1->name == "Bm7b5" && r2 && r2->name == "Dm9", "numerals: vii(half-dim)7 in C = Bm7b5, ii9 = Dm9");
            const auto heard = ss::chordFromNotes ({ 46, 50, 56, 60, 67 }, 5);             // Bb D Ab C G in F major: Bb13 without its 5th
            const auto heard2 = ss::chordFromNotes ({ 41, 44, 48, 51, 55 }, 5);            // F Ab C Eb G
            check (heard && heard->name == "Bb13" && heard2 && heard2->name == "Fm9", "the strip names the chords you play: Bb13 (no 5th), Fm9");
        }

        const auto trapBrief = ss::readBrief ("trap 142 BPM in A minor");
        const auto plan = ss::planParts (trapBrief);
        check (plan.key == 21 && std::abs (plan.bpm - 142.0) < 0.01 && plan.chords.size() == 8 && plan.chordLine() == "Am - F - C - G",
               "a trap song in A minor: " + plan.chordLine() + " at " + juce::String (plan.bpm) + " BPM");
        const auto relative = ss::planParts (ss::readBrief ("trap in C major"));
        check (relative.chordLine() == "Am - F - C - G", "a minor progression in a major key comes from the relative minor: " + relative.chordLine());
        const auto kc = ss::planParts (ss::readBrief ("country in G"), juce::StringArray ({ "G", "Em", "C", "D" }));
        check (kc.chordLine() == "G - Em - C - D" && kc.chordSource.contains ("Key Compass"), "a Key Compass song's chords are used");
        const auto next = ss::planParts (trapBrief, {}, 2);
        check (next.chordLine() != plan.chordLine(), "a new idea takes another progression: " + next.chordLine());

        // which part plays what
        juce::StringArray types;
        for (auto& part : ss::partsFor (trapBrief)) types.add (part.role + "=" + ss::partTypeName (ss::partTypeFor (part)));
        check (types.joinIntoString (", ").contains ("Drums=drums") && types.joinIntoString (", ").contains ("Bass=bass line")
               && types.joinIntoString (", ").contains ("Melody=hook idea") && types.joinIntoString (", ").contains ("Pad=held chords"),
               "each trap card gets a part: " + types.joinIntoString (", "));

        auto notesOf = [] (const juce::MidiMessageSequence& seq)
        {
            std::vector<int> v;
            for (auto* e : seq) if (e->message.isNoteOn()) v.push_back (e->message.getNoteNumber());
            return v;
        };
        const auto gm = ss::generalMidiDrums();
        const auto drums = notesOf (ss::makePart (plan, ss::PartType::drums, gm));
        const auto bass = ss::makePart (plan, ss::PartType::bass);
        const auto bassNotes = notesOf (bass);
        const auto pad = ss::makePart (plan, ss::PartType::pad);
        const auto hook = notesOf (ss::makePart (plan, ss::PartType::hook));
        check (drums.size() > 60 && std::count (drums.begin(), drums.end(), 36) >= 8 && std::count (drums.begin(), drums.end(), 39) >= 8,
               "drums: kicks and claps on the General MIDI keys (" + juce::String ((int) drums.size()) + " hits)");
        bool bassLow = ! bassNotes.empty();
        for (auto n : bassNotes) bassLow = bassLow && n >= 24 && n <= 50;
        check (bassLow && bassNotes.front() == 33, "the 808 is low and starts on the root, A (key 33)");

        // every held chord is the bar's chord
        bool padRight = true;
        int padNotes = 0;
        for (auto* e : pad)
            if (e->message.isNoteOn())
            {
                ++padNotes;
                const int bar = (int) (e->message.getTimeStamp() / (ss::ticksPerQuarter * 4));
                const auto pcs = plan.chords[(size_t) bar].pitchClasses();
                padRight = padRight && std::find (pcs.begin(), pcs.end(), e->message.getNoteNumber() % 12) != pcs.end();
            }
        check (padRight && padNotes >= 24, "the pad plays each bar's chord");
        bool inScale = ! hook.empty();
        for (auto n : hook) { const int pc = n % 12; inScale = inScale && (pc == 9 || pc == 11 || pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7); }
        check (inScale, "the trap hook stays in A minor (" + juce::String ((int) hook.size()) + " notes)");

        // every style makes every kind of part
        int styled = 0, total = 0;
        for (int g = 0; g < ss::numGenres; ++g)
            for (auto* st : ss::stylesFor ((ss::Genre) g))
            {
                ++total;
                const auto p = ss::planParts (ss::readBrief ("", (ss::Genre) g, st->id));
                bool all = true;
                for (auto t : { ss::PartType::drums, ss::PartType::bass, ss::PartType::chords, ss::PartType::pad, ss::PartType::hook })
                    all = all && ss::makePart (p, t).getNumEvents() > 0 && ss::describePart (p, t).isNotEmpty();
                if (all) ++styled;
            }
        check (styled == total, "every style makes drums, bass, chords, pads and a hook: " + juce::String (styled) + " of " + juce::String (total));
        const auto country = ss::planParts (ss::readBrief ("modern country"));
        check (ss::chordStyleFor (country, ss::Kind::guitar) == "strum" && ss::chordStyleFor (country, ss::Kind::piano) == "ballad"
               && ss::chordStyleFor (ss::planParts (ss::readBrief ("modern worship")), ss::Kind::guitar) == "pluck",
               "a guitar strums (or picks in worship), a piano doesn't strum");

        // drums from a Song Savant drum map
        ss::KitMap kit;
        kit.name = "Beat Box";
        for (auto [note, kind] : std::initializer_list<std::pair<int, const char*>> { { 24, "Kick" }, { 25, "Kick" }, { 43, "Snare" }, { 54, "Tom" },
                                                                                       { 60, "Tom" }, { 78, "Perc" } })
        {
            ss::KitPad pad1;
            pad1.note = note;
            pad1.kind = kind;
            kit.pads.push_back (pad1);
        }
        ss::nameKitPads (kit);
        const auto drm = ss::saveCubaseDrumMap (kit);
        const auto mapped = ss::drumNotesFromMap (drm);
        check (mapped && mapped->note ("kick") == 24 && mapped->note ("snare") == 43 && mapped->note ("tomlow") == 54 && mapped->note ("tomhigh") == 60
               && mapped->source.contains ("Beat Box"), "a drum map says which key is the kick, the snare and the toms");

        // the MIDI file: a tempo track and one track per part
        const auto file = ss::paths::tempDir().getChildFile ("Starter parts test.mid");
        std::vector<ss::NamedPart> parts { { "Drums", ss::makePart (plan, ss::PartType::drums), {} }, { "Bass", bass, {} } };
        check (ss::writeMidiFile (plan, parts, file), "writes a MIDI file");
        juce::MidiFile back;
        juce::FileInputStream in (file);
        double bpmBack = 0;
        if (in.openedOk() && back.readFrom (in))
        {
            juce::MidiMessageSequence tempos;
            back.findAllTempoEvents (tempos);
            if (tempos.getNumEvents() > 0) bpmBack = 60.0 / tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote();
        }
        check (back.getNumTracks() == 3 && std::abs (bpmBack - 142.0) < 0.1, "the file has a tempo track and a track per part, at 142 BPM");

        // SS_DUMP_PARTS=<folder>: write every style's parts, to look at and listen to
        if (const auto dump = juce::SystemStats::getEnvironmentVariable ("SS_DUMP_PARTS", {}); dump.isNotEmpty())
            for (int g = 0; g < ss::numGenres; ++g)
                for (auto* st : ss::stylesFor ((ss::Genre) g))
                {
                    const auto p = ss::planParts (ss::readBrief ("", (ss::Genre) g, st->id));
                    std::vector<ss::NamedPart> all;
                    for (auto t : { ss::PartType::drums, ss::PartType::bass, ss::PartType::chords, ss::PartType::pad, ss::PartType::hook })
                        all.push_back ({ ss::partTypeName (t), ss::makePart (p, t), {} });
                    ss::writeMidiFile (p, all, juce::File (dump).getChildFile (st->id + ".mid"));
                }
    }

    void testArrangement (const sstest::FakeComputer& fc)
    {
        section ("Arrangement map");
        std::atomic<bool> cancel { false };
        const auto cat = ss::buildCatalog (fc.loc, cancel);
        const auto brief = ss::readBrief ("trap 142 BPM in A minor");
        const auto pals = ss::makePalettes (cat, brief);
        const auto parts = ss::arrangementParts (pals[0], &cat);
        const auto plan = ss::planParts (brief);
        const ss::KeyCompassShape none;

        auto full = ss::makeArrangement (plan, parts, none, ss::SongShape::full);
        juce::StringArray names;
        for (auto& s : full.sections) names.add (s.name + " " + juce::String (s.bars));
        check (names.joinIntoString (", ") == "Intro 8, Hook 8, Verse 16, Hook 8, Verse 16, Hook 8, Outro 8" && full.totalBars() == 72,
               "a trap song's shape: " + names.joinIntoString (", "));
        juce::String drumsRole, bassRole;
        for (auto& p : parts) { if (p.type == ss::PartType::drums) drumsRole = p.role; if (p.type == ss::PartType::bass) bassRole = p.role; }
        check (full.sections[0].modeFor (drumsRole).isEmpty() && full.sections[0].modeFor (bassRole).isEmpty() && full.sections[1].modeFor (drumsRole) == "full"
               && full.sections[2].modeFor (drumsRole) == "groove", "the intro has no drums or 808; the hook has everything");

        const auto shortSong = ss::makeArrangement (plan, parts, none, ss::SongShape::shortSong);
        check (shortSong.totalBars() < full.totalBars() && shortSong.sections.size() == full.sections.size() - 2, "a short song drops the second verse and hook");

        // the whole song as MIDI: the drums only start with the hook (bar 9)
        const auto song = ss::arrangeParts (plan, full, parts, ss::generalMidiDrums());
        double firstDrum = -1;
        for (size_t i = 0; i < parts.size(); ++i)
            if (parts[i].type == ss::PartType::drums)
                for (auto* e : song[i].notes)
                    if (e->message.isNoteOn()) { firstDrum = e->message.getTimeStamp(); break; }
        check (std::abs (firstDrum - 8.0 * ss::ticksPerQuarter * 4) < 1.0, "the drums come in at the hook (bar 9)");
        const auto file = ss::paths::tempDir().getChildFile ("Whole song test.mid");
        check (ss::writeArrangement (plan, full, song, file), "writes the whole song");
        juce::MidiFile mf;
        juce::FileInputStream in (file);
        int markers = 0;
        if (in.openedOk() && mf.readFrom (in))
            for (auto* e : *mf.getTrack (0)) if (e->message.isTextMetaEvent() && e->message.getMetaEventType() == 6) ++markers;
        check (mf.getNumTracks() == (int) parts.size() + 1 && markers == 7, "a track per part and a marker per section (" + juce::String (markers) + ")");

        // clicking boxes, editing sections
        auto edited = full;
        for (auto& p : parts)
            if (p.type == ss::PartType::drums)
            {
                ss::toggleArrangementCell (edited, 0, p);
                const auto first = edited.sections[0].modeFor (p.role);
                ss::toggleArrangementCell (edited, 0, p);
                check (first == "light" && edited.sections[0].modeFor (p.role) == "groove", "the drums box steps through light, groove...");
            }
        ss::setSectionBars (edited, 0, 4);
        ss::copySection (edited, 1);
        ss::moveSection (edited, 0, 1);
        ss::removeSection (edited, 3);
        check (edited.sections[0].name == "Hook" && edited.sections[1].name == "Intro" && edited.sections[1].bars == 4 && edited.sections.size() == 7,
               "sections can be shortened, copied, moved and removed");
        const auto back = ss::Arrangement::fromXml (*edited.toXml());
        check (back.sections.size() == edited.sections.size() && back.sections[1].bars == 4 && back.sections[0].modeFor (drumsRole) == "full",
               "the map is saved with the song");

        // dragging a section to another place, adding sections
        {
            auto order = [] (const ss::Arrangement& a) { juce::StringArray n; for (auto& x : a.sections) n.add (x.name); return n.joinIntoString (","); };
            auto moved = full;
            ss::moveSectionTo (moved, 0, 7);                                  // the intro to the very end
            const auto toEnd = order (moved);
            ss::moveSectionTo (moved, 6, 0);                                  // and back to the start
            const auto back2 = order (moved);
            ss::moveSectionTo (moved, 2, 2);                                  // dropped where it was: nothing
            ss::moveSectionTo (moved, 2, 3);
            ss::moveSectionTo (moved, 1, 3);                                  // the first hook after the first verse
            check (toEnd == "Hook,Verse,Hook,Verse,Hook,Outro,Intro" && back2 == order (full) && order (moved) == "Intro,Verse,Hook,Hook,Verse,Hook,Outro",
                   "a section dragged to another place: " + order (moved));
            ss::addSection (moved, 1, "Verse", plan, parts);                  // one more verse: like the song's verses
            ss::addSection (moved, 0, "Bridge", plan, parts);                 // a new kind: the style's way
            ss::addSection (moved, 99, "Outro", plan, parts);                 // (past the end: at the end)
            const auto& verse = moved.sections[2];
            const auto& bridge = moved.sections[0];
            check (verse.name == "Verse" && verse.bars == full.sections[2].bars && verse.play == full.sections[2].play && verse.patternFor (bassRole) == "Verse"
                   && bridge.name == "Bridge" && bridge.bars >= 4 && bridge.progression == 2 && bridge.play.size() == parts.size()
                   && moved.sections.back().name == "Outro" && moved.sections.size() == full.sections.size() + 3,
                   "a section added: one more verse plays like the verses; a new bridge gets the style's length and parts");
            const auto inSong = ss::sectionNamesInSong (full), fresh = ss::newSectionNames (plan.guide, full);
            check (inSong.joinIntoString (",") == "Intro,Hook,Verse,Outro" && fresh.contains ("Bridge") && fresh.contains ("Pre-Chorus")
                   && ! fresh.contains ("Chorus") && ! fresh.contains ("Hook") && ! fresh.contains ("Verse"),
                   "what can be added: the song's own sections, and new kinds in the style's words (a trap song has a Hook, not a Chorus): "
                   + fresh.joinIntoString (", "));
        }

        // a Key Compass song's own sections and chords
        ss::KeyCompassShape kc { "Back Roads", { "Verse", "Chorus" }, { { "Am", "F", "C", "G" }, { "F", "G", "Am" } } };
        const auto kcArr = ss::makeArrangement (plan, parts, kc, ss::SongShape::keyCompass);
        check (kcArr.sections.size() == 2 && kcArr.sections[1].name == "Chorus" && kcArr.sections[1].modeFor (drumsRole) == "full"
               && ss::sectionChords (plan, kcArr.sections[1])[2].name == "Am" && ss::songShapeNames (kc).contains ("Key Compass: Back Roads"),
               "a Key Compass song's sections and chords");

        // the song session keeps it, and makes it again when the style changes
        ss::SongSession session;
        session.form.description = "trap 142 BPM in A minor";
        session.updateArrangement (parts);
        ss::toggleArrangementCell (session.arrangement, 0, parts[0]);
        const auto mine = session.arrangement.sections[0].play;
        session.updateArrangement (parts);
        check (session.arrangement.sections[0].play == mine, "your changes stay while the song stays the same");
        session.form.description = "modern country";
        session.updateArrangement (parts);
        check (session.arrangement.sections.size() == 8, "a new style gets its own shape");
        ss::SongSession restored;
        restored.fromXml (*session.toXml());
        check (restored.arrangement.sections.size() == 8 && restored.arrangement.signature == session.arrangement.signature, "saved and restored with the song");

        const ss::ArrangementPart* bassPart = nullptr;
        for (auto& p : parts) if (p.type == ss::PartType::bass) bassPart = &p;
        const auto gm = ss::generalMidiDrums();

        // a blank song: one empty section to start from, nothing suggested, the sections you add empty too
        if (bassPart != nullptr)
        {
            auto blank = ss::makeArrangement (plan, parts, none, ss::SongShape::blank);
            bool allOff = true;
            for (auto& p : parts) allOff = allOff && blank.sections[0].modeFor (p.role).isEmpty();
            check (blank.sections.size() == 1 && blank.sections[0].bars == 8 && blank.shape == ss::SongShape::blank && allOff,
                   "a blank song: one empty 8-bar section, every part off");
            blank.sections[0].play[bassRole] = "on";
            check (ss::sectionNotes (plan, blank, 0, *bassPart, gm, nullptr).empty() && ! ss::suggestedNotes (plan, blank.sections[0], *bassPart, gm).empty(),
                   "a blank song: a part switched on plays nothing until you write it");
            ss::addSection (blank, 1, "Bridge", plan, parts);
            ss::addSection (blank, 0, "Verse", plan, parts);
            bool bridgeOff = true;
            for (auto& p : parts) bridgeOff = bridgeOff && blank.sections[2].modeFor (p.role).isEmpty();
            check (blank.sections.size() == 3 && blank.sections[2].name == "Bridge" && bridgeOff && blank.sections[0].modeFor (bassRole) == "on",
                   "a blank song: a new kind of section starts empty; one more verse plays like your verse");
            check (ss::arrangementSignature (ss::readBrief ("modern country"), {}, none, ss::SongShape::blank)
                       == ss::arrangementSignature (brief, parts, none, ss::SongShape::blank)
                   && ss::songShapeNames (none).contains ("A blank song") && ss::songShapes (none).back() == ss::SongShape::blank
                   && ss::Arrangement::fromXml (*blank.toXml()).shape == ss::SongShape::blank,
                   "a blank song stays yours when the style or the parts change; it's in the shape box; it's saved");
        }

        // your own chords: a bar of a section, in every section of that name; Song Savant's parts follow them
        if (bassPart != nullptr)
        {
            auto own = full;                                         // Intro, Hook, Verse, Hook, Verse, Hook, Outro
            const auto before = ss::sectionChords (plan, own.sections[1]);
            ss::setSectionChord (own, plan, 1, 2, "Dm7");
            const auto after = ss::sectionChords (plan, own.sections[1]);
            const auto nextHook = ss::sectionChords (plan, own.sections[3]);
            check (after.size() == before.size() && after[2].name == "Dm7" && after[0].name == before[0].name && nextHook[2].name == "Dm7"
                   && ss::hasOwnChords (own, 3) && ! ss::hasOwnChords (own, 2)
                   && ss::sectionChords (plan, own.sections[2])[2].name == ss::sectionChords (plan, full.sections[2])[2].name,
                   "your own chord for a bar: in every hook, nowhere else (" + before[2].name + " -> " + after[2].name + ")");
            bool followsD = false, beforeD = false;
            for (auto& n : ss::sectionNotes (plan, own, 1, *bassPart, gm, nullptr))
                if (n.start >= 8.0 && n.start < 12.0 && ((n.note % 12) + 12) % 12 == 2) followsD = true;
            for (auto& n : ss::sectionNotes (plan, full, 1, *bassPart, gm, nullptr))
                if (n.start >= 8.0 && n.start < 12.0 && ((n.note % 12) + 12) % 12 == 2) beforeD = true;
            check (followsD && ! beforeD, "Song Savant's bass follows your chord (a D under the Dm7)");
            const auto saved = ss::Arrangement::fromXml (*own.toXml());
            check (ss::hasOwnChords (saved, 1) && ss::sectionChords (plan, saved.sections[1])[2].name == "Dm7", "your chords are saved with the song");
            ss::setSectionChord (own, plan, 1, 2, {});
            check (ss::sectionChords (plan, own.sections[1])[2].name == before[2].name, "Song Savant's chord for that bar again");
            ss::setSectionChord (own, plan, 1, 0, "E");
            ss::clearSectionChords (own, 1);
            check (! ss::hasOwnChords (own, 1) && ! ss::hasOwnChords (own, 3) && ss::sectionChords (plan, own.sections[1])[0].name == before[0].name,
                   "all of Song Savant's chords again");
            ss::setSectionChord (own, plan, 1, 99, "E");             // (no such bar: nothing)
            check (! ss::hasOwnChords (own, 1), "a bar past the section's end changes nothing");
        }

        // a blank song keeps its own notes and map: the full song's go aside, and come back
        if (bassPart != nullptr)
        {
            ss::SongSession ses;
            ses.form.description = "trap 142 BPM in A minor";
            ses.updateArrangement (parts);
            ss::Pattern pat;
            pat.bars = 8;
            pat.notes = { { 0.0, 1.0, 45, 100 } };
            ses.storePattern (1, *bassPart, pat);
            ses.setSongShape (ss::SongShape::blank);
            ses.updateArrangement (parts);
            const bool blankNow = ses.patterns.empty() && ses.arrangement.sections.size() == 1 && ses.arrangement.shape == ss::SongShape::blank
                                  && ses.patternAt (0, *bassPart, gm).notes.empty();
            ses.storePattern (0, *bassPart, pat);
            const bool wrote = ses.isMine (0, bassRole) && ses.arrangement.sections[0].modeFor (bassRole) == "on";
            ss::SongSession reread;
            reread.fromXml (*ses.toXml());
            const bool savedBoth = reread.songShape == ss::SongShape::blank && ! reread.patterns.empty() && ! reread.patternsAside.empty()
                                   && reread.arrangementAside.sections.size() == 7 && reread.arrangement.sections.size() == 1;
            ses.setSongShape (ss::SongShape::full);
            ses.updateArrangement (parts);
            const bool fullAgain = ses.arrangement.sections.size() == 7 && ses.isMine (1, bassRole) && ! ses.patternsAside.empty();
            ses.setSongShape (ss::SongShape::blank);
            ses.updateArrangement (parts);
            check (blankNow && wrote && savedBoth && fullAgain && ses.isMine (0, bassRole) && ses.arrangement.sections.size() == 1,
                   "a blank song keeps its own map and notes; the full song's come back when you go back to it");
        }

        // a sound that isn't in your library: never suggested again (and back when you say so)
        {
            const auto firstKey = [&cat] (const ss::Palette& p) { return p.slots.size() < 2 || ! p.slots[1].current().isValid() ? juce::String()
                                                                          : ss::soundKey (cat.sounds[(size_t) p.slots[1].current().sound]); };
            auto everywhere = [&cat] (const std::vector<ss::Palette>& ps, const juce::String& key)
            {
                for (auto& p : ps)
                    for (auto& sl : p.slots)
                    {
                        if (sl.pick.isValid() && ss::soundKey (cat.sounds[(size_t) sl.pick.sound]) == key) return true;
                        for (auto& a : sl.alternatives) if (ss::soundKey (cat.sounds[(size_t) a.sound]) == key) return true;
                    }
                return false;
            };
            const auto key = firstKey (pals[0]);
            const int idx = ss::findSoundByKey (cat, key);
            if (key.isNotEmpty() && idx >= 0)
            {
                const auto& snd = cat.sounds[(size_t) idx];
                ss::SongSession ses;
                ses.palettes = pals;
                ses.forgetSound (cat, key);
                const bool gone = ! everywhere (ses.palettes, key) && ses.palettes[0].slots[1].current().isValid() == (pals[0].slots[1].numOptions() > 1);
                ss::hidden::hide (snd);
                const bool hid = ss::hidden::isHidden (snd) && ss::hidden::count() >= 1 && ss::hidden::file().existsAsFile();
                const bool notSuggested = ! everywhere (ss::makePalettes (cat, brief), key);
                ss::hidden::useFileForTests (ss::hidden::file());     // (read again from the file)
                const bool remembered = ss::hidden::isHidden (snd);
                ss::hidden::show (snd);
                check (gone && hid && notSuggested && remembered && ! ss::hidden::isHidden (snd) && everywhere (ss::makePalettes (cat, brief), key),
                       "NOT IN MY LIBRARY: \"" + snd.name + "\" leaves the palettes, isn't suggested again, is remembered, and SUGGEST IT AGAIN brings it back");
            }
            check (ss::retiredArturiaPresets().contains ("Smoker"), "Analog Lab's Smoker (gone from Analog Lab V) is left out");
        }
    }


    //==============================================================================
    // The Grabber Audio Cloud (working away from home): the home list, the laptop's suggestions, songs both ways
    namespace cloudtest
    {
        juce::String moduleAccount (const juce::String& code)
        {
            return ga::Connection::hashOf (juce::MemoryBlock (code.toRawUTF8(), code.getNumBytesAsUTF8())).substring (0, 16);
        }

        // As if these came down from the cloud: written straight into Song Savant's copy (Cloud/ss/sync.json)
        void editCopy (const std::function<void (juce::Array<juce::var>& items, juce::Array<juce::var>& clashes)>& fn)
        {
            const auto file = ga::sharedFolder().getChildFile ("Cloud/ss/sync.json");
            auto v = juce::JSON::parse (file);
            if (! v.isObject()) v = juce::var (new juce::DynamicObject());
            auto* o = v.getDynamicObject();
            o->setProperty ("account", moduleAccount (ga::loadSettings().code));
            juce::Array<juce::var> items, clashes;
            if (auto* a = o->getProperty ("items").getArray()) items = *a;
            if (auto* a = o->getProperty ("clashes").getArray()) clashes = *a;
            fn (items, clashes);
            o->setProperty ("items", items);
            o->setProperty ("clashes", clashes);
            if (! o->getProperty ("outbox").isArray()) o->setProperty ("outbox", juce::Array<juce::var>());
            file.getParentDirectory().createDirectory();
            file.replaceWithText (juce::JSON::toString (v, true));
        }

        void putItem (juce::Array<juce::var>& items, const ga::Item& item)
        {
            for (int i = items.size(); --i >= 0;)
                if (items[i].getProperty ("kind", {}) == item.kind && items[i].getProperty ("id", {}) == item.id) items.remove (i);
            items.add (item.toVar());
        }

        ga::Item songItem (const juce::String& id, const juce::String& name, int rev, const juce::String& text, bool deleted = false)
        {
            ga::Item i;
            i.kind = "ss.song";
            i.id = id;
            i.name = name;
            i.rev = rev;
            i.device = "the-laptop";
            i.modified = juce::Time::currentTimeMillis();
            i.data = text;
            i.deleted = deleted;
            return i;
        }

        // a saved song's text with another name, id and tempo (what the other computer would send)
        juce::String songText (const juce::String& base, const juce::String& name, const juce::String& id, int bpm)
        {
            auto x = juce::XmlDocument::parse (base);
            x->setAttribute ("name", name);
            x->setAttribute ("songId", id);
            x->setAttribute ("bpm", bpm);
            return x->toString();
        }

        int backupsWhy (const juce::String& why)
        {
            int n = 0;
            for (auto& b : ss::mysongs::backups()) if (b.why == why) ++n;
            return n;
        }
    }

    void testCloud (const sstest::FakeComputer& fc)
    {
        section ("The Grabber Audio Cloud: working away from home");
        namespace cl = ss::cloud;
        namespace ms = ss::mysongs;
        using cloudtest::songItem;
        using cloudtest::songText;
        std::atomic<bool> cancel { false };
        const auto cat = ss::buildCatalog (fc.loc, cancel);

        // nothing happens until it's turned on; nothing is offered for an app that isn't on this computer
        check (! cl::Link::isOn() && ! cl::Link::isAway(), "the cloud starts off");
        check (! ga::isInstalled (ga::apps::koolaidMan) && ! ga::isInstalled (ga::apps::grooveGrabber),
               "apps that aren't on this computer aren't installed (so nothing offers them)");

        // ---- the home list: every sound you own and haven't hidden, packed small
        int owned = 0;
        for (auto& snd : cat.sounds) if (snd.owned) ++owned;
        const ss::Sound* hideMe = nullptr;
        for (auto& snd : cat.sounds) if (snd.owned && hideMe == nullptr) hideMe = &snd;
        ss::hidden::hide (*hideMe);
        const auto bytes = cl::packLibrary (cat, "Home PC");
        ss::hidden::show (*hideMe);
        const auto home = cl::unpackLibrary (bytes);
        bool same = home.has_value() && (int) home->sounds.size() == owned - 1;
        bool hiddenGone = true;
        if (home)
            for (auto& snd : home->sounds)
            {
                if (ss::soundKey (snd) == ss::soundKey (*hideMe)) hiddenGone = false;
                for (auto& orig : cat.sounds)
                    if (ss::soundKey (orig) == ss::soundKey (snd) && orig.kind == snd.kind)   // (a plug-in is there once per kind)
                        same = same && orig.detail == snd.detail && orig.styles == snd.styles && orig.character == snd.character
                                    && orig.yours == snd.yours && snd.searchText == orig.searchText;
            }
        check (same && home->computer == "Home PC", "the home list: every sound you own, with its kind, styles and character ("
                                                      + juce::String (home ? (int) home->sounds.size() : -1) + " of " + juce::String (owned) + ")");
        check (hiddenGone, "a sound you hid (NOT IN MY LIBRARY) isn't in the home list");
        check (bytes.getSize() < 64 * 1024, "the list is small (" + juce::String ((int) bytes.getSize()) + " bytes)");

        // ---- the laptop: suggests from the home list; what it doesn't have itself is "at home"
        ss::Catalog laptop;
        for (size_t i = 0; i < cat.sounds.size(); i += 2) laptop.sounds.push_back (cat.sounds[i]);
        cl::HomeLibrary h = *home;
        ss::Sound far;
        far.name = "Far Away Pad"; far.instrument = "HALion Sonic"; far.library = "Home Only"; far.kind = ss::Kind::pad;
        far.source = "MediaBay"; far.styles = { "Pop" };
        ss::prepareForSearch (far);
        h.sounds.push_back (far);
        const auto away = cl::awayCatalog (laptop, h);
        std::set<juce::String> onLaptop;
        for (auto& snd : laptop.sounds) onLaptop.insert (ss::soundKey (snd));
        bool flags = (int) away.sounds.size() == (int) h.sounds.size();
        int atHome = 0;
        for (auto& snd : away.sounds)
        {
            flags = flags && snd.atHome == (onLaptop.count (ss::soundKey (snd)) == 0);
            if (snd.atHome) ++atHome;
        }
        check (flags && atHome > 0 && atHome < (int) away.sounds.size(), "away: the home computer's sounds, the ones only at home marked ("
                                                                             + juce::String (atHome) + " of " + juce::String ((int) away.sounds.size()) + ")");
        check (! away.sources.empty() && away.sources[0].name.contains ("Home PC"), "away: the LIBRARY says the list is your home computer's");
        {
            ss::SongSession s;
            s.form.description = "warm worship pad 72 bpm";
            s.find (away);
            check (s.currentPalette() != nullptr && ! s.currentPalette()->slots.empty(), "away: palettes are made from the home list");
        }

        // ---- the songs plan (both computers' changes, nothing lost)
        {
            using SP = cl::SongStates;
            std::vector<ga::Item> cloudSongs { songItem ("a", "A", 2, "A2"), songItem ("b", "B", 1, "B1"), songItem ("c", "C", 3, "C3"),
                                               songItem ("d", "D", 1, "D1"), songItem ("e", "E", 4, "E4"), songItem ("x", "X", 1, "X1") };
            std::map<juce::String, juce::String> here { { "a", "A1" }, { "b", "B2" }, { "c", "C2" }, { "e", "E4" }, { "f", "F1" },
                                                       { "g", "G1" }, { "h", "H2" }, { "x", "Xmine" } };
            SP st { { "a", { 1, cl::hashOf ("A1") } }, { "b", { 1, cl::hashOf ("B1") } }, { "c", { 2, cl::hashOf ("C1") } },
                    { "e", { 4, cl::hashOf ("E4") } }, { "g", { 1, cl::hashOf ("G1") } }, { "h", { 1, cl::hashOf ("H1") } } };
            const auto plan = cl::planSongs (cloudSongs, here, st, { "x" });
            auto downloads = [&plan] (const juce::String& id) { for (auto& i : plan.download) if (i.id == id) return true; return false; };
            check (downloads ("a"), "changed on the other computer only: it comes down");
            check (plan.upload.contains ("b"), "changed here only: it goes up");
            check (plan.keepBoth.contains ("c"), "changed on both: both are kept");
            check (downloads ("d"), "new on the other computer: it comes down");
            check (! downloads ("e") && ! plan.upload.contains ("e"), "the same on both: nothing to do");
            check (plan.upload.contains ("f"), "new here: it goes up");
            check (plan.removeHere.contains ("g"), "deleted on the other computer, not changed here: it goes here too");
            check (plan.upload.contains ("h") && ! plan.removeHere.contains ("h"), "deleted there but changed here: yours is kept (and goes up)");
            check (! downloads ("x") && ! plan.upload.contains ("x"), "a song waiting for you to choose is left alone");
        }

        // ---- turned on (offline here: nothing reaches a real cloud)
        auto settings = ga::loadSettings();
        settings.code = ga::newSyncCode();
        settings.serverUrl = "http://127.0.0.1:9";
        settings.role = ga::Role::home;
        settings.deviceName = "Home PC";
        ga::saveSettings (settings);
        check (cl::Link::isOn() && cl::Link::isHome(), "on, as the home computer");
        {
            cl::Link link;
            ss::SongSession song;
            song.form.description = "dark moody trap, 142 BPM in A minor";
            song.find (cat);
            const auto f = ms::save (song, "Cloud Test");
            link.songSaved (f);
            const auto id = ms::songId (f);
            auto item = link.sync.item ("ss.song", id);
            check (id.isNotEmpty() && item && item->data == f.loadFileAsString() && item->name == "Cloud Test",
                   "SAVE SONG puts the song in the cloud (kept here until it's online)");
            const auto renamed = ms::rename (f, "Cloud Test Renamed");
            link.songSaved (renamed);
            item = link.sync.item ("ss.song", id);
            check (ms::songId (renamed) == id && item && item->name == "Cloud Test Renamed", "a rename keeps the song's id (the same song in the cloud)");
            const auto again = ms::save (song, "Cloud Test Renamed");
            check (ms::songId (again) == id, "saving over a song keeps its id");
            const auto base = again.loadFileAsString();

            // the home list goes up after the library is read (the home computer only)
            link.publishLibrary (std::make_shared<const ss::Catalog> (cat));
            const auto lib = link.sync.item ("ss.library", "home");
            check (lib && (int) juce::JSON::parse (lib->data).getProperty ("count", 0) == (int) cat.sounds.size(), "the home computer puts its list in the cloud");

            // a song made on the laptop comes down into My Songs
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-1", "Beach Song", 1, songText (base, "Beach Song", "lap-1", 100))); });
            link.keepInStep();
            auto beach = ms::find ("Beach Song");
            check (beach.has_value() && ms::songId (beach->file) == "lap-1" && beach->bpm == 100, "a song made on the laptop is in My Songs at home");

            // changed there: the new copy comes down, the old one goes to BACKUPS
            const int before = cloudtest::backupsWhy ("before the cloud brought a newer copy");
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-1", "Beach Song", 2, songText (base, "Beach Song", "lap-1", 104))); });
            link.keepInStep();
            beach = ms::find ("Beach Song");
            check (beach.has_value() && beach->bpm == 104 && cloudtest::backupsWhy ("before the cloud brought a newer copy") == before + 1,
                   "changed on the laptop: the new copy comes down (the old one is in BACKUPS)");

            // renamed there: the file follows
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-1", "Beach Song 2026", 3, songText (base, "Beach Song 2026", "lap-1", 104))); });
            link.keepInStep();
            check (ms::find ("Beach Song 2026").has_value() && ! ms::find ("Beach Song").has_value(), "renamed on the laptop: renamed here");

            // a song by the same name made on both computers: both kept ("Name 2")
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-2", "Cloud Test Renamed", 1, songText (base, "Cloud Test Renamed", "lap-2", 90))); });
            link.keepInStep();
            check (ms::find ("Cloud Test Renamed 2").has_value() && ms::songId (ms::find ("Cloud Test Renamed")->file) == id,
                   "two different songs with the same name: both kept (the newcomer is \"Cloud Test Renamed 2\")");

            // deleted there: gone here too (a copy in BACKUPS)
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-1", "Beach Song 2026", 4, songText (base, "Beach Song 2026", "lap-1", 104), true)); });
            link.keepInStep();
            check (! ms::find ("Beach Song 2026").has_value() && ms::backups().front().name == "Beach Song 2026", "deleted on the laptop: deleted here, with a copy in BACKUPS");

            // changed on both before either synced: yours stays as "Name (Home PC)", the laptop's takes its place
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-3", "Road Trip", 1, songText (base, "Road Trip", "lap-3", 80))); });
            link.keepInStep();
            const auto road = ms::find ("Road Trip");
            if (road) road->file.replaceWithText (songText (base, "Road Trip", "lap-3", 81));   // (changed here, the cloud not told)
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, songItem ("lap-3", "Road Trip", 2, songText (base, "Road Trip", "lap-3", 82))); });
            link.keepInStep();
            const auto mineCopy = ms::find ("Road Trip (Home PC)");
            check (road.has_value() && mineCopy.has_value() && mineCopy->bpm == 81 && ms::find ("Road Trip")->bpm == 82
                     && ms::songId (mineCopy->file) != "lap-3",
                   "changed on both computers: yours is kept as \"Road Trip (Home PC)\", the laptop's as \"Road Trip\"");

            // a clash (saved on both, the cloud said so): you choose; nothing is lost
            auto clash = [&] (const juce::String& cid, const juce::String& name, int mine, int theirs)
            {
                cloudtest::editCopy ([&] (auto& items, auto& clashes)
                {
                    auto t = songItem (cid, name, 2, songText (base, name, cid, theirs));
                    cloudtest::putItem (items, t);
                    juce::DynamicObject::Ptr c = new juce::DynamicObject();
                    auto m = songItem (cid, name, 1, songText (base, name, cid, mine));
                    m.device = ga::loadSettings().deviceId;
                    c->setProperty ("mine", m.toVar());
                    c->setProperty ("files", juce::Array<juce::var>());
                    c->setProperty ("theirs", t.toVar());
                    clashes.add (juce::var (c.get()));
                });
                ms::folder().getChildFile (name + ".songsavant").replaceWithText (songText (base, name, cid, mine));
            };
            clash ("lap-4", "Clash One", 70, 75);
            link.keepInStep();
            auto list = link.clashes();
            check (list.size() == 1 && list[0].name == "Clash One" && ms::find ("Clash One")->bpm == 70,
                   "saved on both computers at once: it waits for you (your copy untouched)");
            link.keep ("lap-4", cl::Link::Keep::theirs);
            check (link.clashes().empty() && ms::find ("Clash One")->bpm == 75, "KEEP THE OTHER ONE: the laptop's copy (yours is in BACKUPS)");
            clash ("lap-5", "Clash Two", 60, 65);
            link.keep ("lap-5", cl::Link::Keep::both);
            check (ms::find ("Clash Two")->bpm == 65 && ms::find ("Clash Two (Home PC)").has_value() && ms::find ("Clash Two (Home PC)")->bpm == 60,
                   "KEEP BOTH: yours as \"Clash Two (Home PC)\", theirs as \"Clash Two\"");
            clash ("lap-6", "Clash Three", 50, 55);
            link.keep ("lap-6", cl::Link::Keep::mine);
            auto kept = link.sync.item ("ss.song", "lap-6");
            check (ms::find ("Clash Three")->bpm == 50 && kept && kept->rev == 2 && kept->data.contains ("bpm=\"50\""),
                   "KEEP THIS COMPUTER'S: yours goes up over theirs");

            // deleting a song here tells the cloud
            const auto beforeDelete = link.sync.waiting();
            const auto delId = ms::songId (ms::find ("Clash Three")->file);
            ms::remove (ms::find ("Clash Three")->file);
            link.songDeleted (delId);
            check (! link.sync.item ("ss.song", delId).has_value() && link.sync.waiting() >= beforeDelete, "DELETE: gone from the cloud too");
            check (link.sync.waiting() > 0 && ! link.sync.syncNow() && link.sync.lastError() == "offline",
                   "no internet: it all waits on this computer and goes up later");

            // the songs this test made go again (the other tests and the screenshots keep theirs)
            for (auto& s : ms::list())
                if (s.name.startsWith ("Cloud Test") || s.name.startsWith ("Road Trip") || s.name.startsWith ("Clash ")) s.file.deleteFile();
        }

        // ---- the laptop's Song Savant: the catalog is the home list (it came down earlier and is kept on disk)
        settings.role = ga::Role::away;
        ga::saveSettings (settings);
        {
            juce::MemoryBlock withFar;
            {
                auto hl = h;   // (the home list with "Far Away Pad")
                ss::Catalog c2;
                c2.sounds = hl.sounds;
                c2.built = juce::Time::getCurrentTime();
                withFar = cl::packLibrary (c2, "Home PC");
            }
            ga::sharedFolder().getChildFile ("Cloud/ss/home-library.json.gz").replaceWithData (withFar.getData(), withFar.getSize());
            SongSavantProcessor proc;
            proc.catalog.setCatalog (laptop);
            const auto used = proc.catalog.catalog();
            const ss::Sound* farOne = nullptr;
            const ss::Sound* mineOne = nullptr;
            for (auto& snd : used->sounds)
            {
                if (snd.name == "Far Away Pad") farOne = &snd;
                if (mineOne == nullptr && onLaptop.count (ss::soundKey (snd)) > 0) mineOne = &snd;
            }
            check (farOne != nullptr && farOne->atHome && mineOne != nullptr && ! mineOne->atHome && proc.catalog.ownCatalog()->sounds.size() == laptop.sounds.size(),
                   "the laptop's Song Savant suggests from the home list (\"at home\" where the laptop doesn't have it)");
            proc.cloud->setRole (ga::Role::home);
            check (proc.catalog.catalog()->sounds.size() == laptop.sounds.size(), "switched to home: its own sounds again");
            proc.cloud->turnOff();
            check (! cl::Link::isOn() && ga::loadSettings().code.isEmpty(), "TURN OFF HERE: off on this computer");
        }
        ga::sharedFolder().getChildFile ("Cloud").deleteRecursively();

        // ---- the drive rule: a folder you added on the SanDisk is found whatever its letter
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ss-drives");
            root.deleteRecursively();
            const auto e = root.getChildFile ("E"), d = root.getChildFile ("D");
            e.getChildFile ("Samples").createDirectory();
            ga::setHomeForTests (root.getChildFile ("Home"));   // (the Mac's temporary folder is inside the real home folder)
            ga::setVolumesForTests ([e] { return std::vector<ga::Volume> { { "1A2B-3C4D", "SanDisk Extreme", e, false, true } }; });
            juce::MemoryBlock state;
            {
                SongSavantProcessor p;
                p.extraFolders.add (e.getChildFile ("Samples"));
                p.getStateInformation (state);
            }
            e.moveFileTo (d);
            ga::setVolumesForTests ([d] { return std::vector<ga::Volume> { { "1A2B-3C4D", "SanDisk Extreme", d, false, true } }; });
            {
                SongSavantProcessor p;
                p.setStateInformation (state.getData(), (int) state.getSize());
                check (p.extraFolders.size() == 1 && p.extraFolders[0] == d.getChildFile ("Samples"), "a folder you added on the SanDisk: found as D: on the laptop (E: at home)");
            }
            ga::setVolumesForTests ([] { return std::vector<ga::Volume> {}; });
            {
                SongSavantProcessor p;
                p.setStateInformation (state.getData(), (int) state.getSize());
                juce::MemoryBlock again;
                p.getStateInformation (again);
                SongSavantProcessor q;
                ga::setVolumesForTests ([d] { return std::vector<ga::Volume> { { "1A2B-3C4D", "SanDisk Extreme", d, false, true } }; });
                q.setStateInformation (again.getData(), (int) again.getSize());
                check (p.extraFolders.isEmpty() && p.extraFoldersNotHere.size() == 1 && q.extraFolders.size() == 1,
                       "the SanDisk unplugged: its folder is kept (not lost), and found again when it's back");
            }
            ga::setVolumesForTests (nullptr);
            ga::setHomeForTests ({});
            root.deleteRecursively();
        }
    }

    void testKoolaidMan (const sstest::FakeComputer& fc)
    {
        section ("For Koolaid Man: a saved song's audio and map (only when Koolaid Man is here)");
        namespace km = ss::koolaid;
        namespace ms = ss::mysongs;
        std::atomic<bool> cancel { false };
        const auto cat = std::make_shared<const ss::Catalog> (ss::buildCatalog (fc.loc, cancel));

        ss::SongSession song;
        song.form.description = "upbeat pop, 120 BPM in C major";
        song.find (*cat);
        const auto file = ms::save (song, "Koolaid Test");
        const auto id = ms::songId (file);

        // not installed: nothing is written
        {
            km::Sender sender;
            sender.send (file, cat);
            sender.waitUntilDone (30000);
            check (! km::isHere() && ! km::folderFor (id).exists(), "Koolaid Man isn't on this computer: nothing is made for it");
        }

        // installed (a made-up copy of it)
        const auto fakeKm = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ss-fake-km/Koolaid Man.vst3");
        fakeKm.createDirectory();
        ga::markInstalled (ga::apps::koolaidMan, "1.0.0", ga::Format::vst3, fakeKm);
        check (km::isHere(), "Koolaid Man installed: Song Savant knows");

        const auto x = km::exportOf (file, *cat);
        check (x.has_value() && x->songId == id && x->name == "Koolaid Test" && ! x->arrangement.empty() && std::abs (x->song.bpm - 120.0) < 0.01,
               "the saved song, the way ARRANGE plays it (" + juce::String (x ? (int) x->arrangement.sections.size() : 0) + " sections at 120 BPM)");
        if (! x) return;
        const auto problem = km::write (*x);
        const auto dir = km::folderFor (id);
        check (problem.isEmpty() && dir.getChildFile ("song.wav").existsAsFile() && dir.getChildFile ("drums.wav").existsAsFile()
               && dir.getChildFile ("map.json").existsAsFile() && dir.getParentDirectory() == ss::paths::documentsDir().getChildFile ("For Koolaid Man"),
               "song.wav, drums.wav and map.json in Documents/Song Savant/For Koolaid Man/<the song's id> " + problem);

        // the audio: the whole song from bar 1, the drums alone the same length
        const int bars = x->arrangement.totalBars();
        juce::WavAudioFormat fmt;
        auto read = [&fmt] (const juce::File& f)
        {
            juce::AudioBuffer<float> b;
            if (std::unique_ptr<juce::AudioFormatReader> r (fmt.createReaderFor (new juce::FileInputStream (f), true)); r != nullptr)
            {
                b.setSize ((int) r->numChannels, (int) r->lengthInSamples);
                r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
            }
            return b;
        };
        const auto all = read (dir.getChildFile ("song.wav"));
        const auto drums = read (dir.getChildFile ("drums.wav"));
        const int expected = (int) std::ceil ((bars * 4 * 60.0 / 120.0 + 1.0) * 44100.0);
        check (all.getNumChannels() == 2 && all.getNumSamples() == expected && drums.getNumSamples() == expected,
               "both last the whole song (" + juce::String (bars) + " bars at 120 BPM, plus a second for the last notes)");
        const int firstBar = (int) (2.0 * 44100.0);
        const float allPeak = all.getMagnitude (0, all.getNumSamples()), drumsPeak = drums.getMagnitude (0, drums.getNumSamples());
        check (allPeak > 0.05f && allPeak <= 1.0f && drumsPeak > 0.05f && drums.getRMSLevel (0, 0, drums.getNumSamples()) < all.getRMSLevel (0, 0, all.getNumSamples()),
               "the song has sound (peak " + juce::String (allPeak, 2) + ", never clipped), the drums alone are quieter than the whole song");
        check (all.getRMSLevel (0, 0, firstBar) > 0.0f || all.getRMSLevel (0, firstBar, firstBar) > 0.0f, "it starts at bar 1");

        // the map
        const auto map = juce::JSON::parse (dir.getChildFile ("map.json"));
        bool sectionsRight = map["sections"].size() == (int) x->arrangement.sections.size();
        int at = 1, chorusEnergy = 0, verseEnergy = 9;
        for (int i = 0; sectionsRight && i < map["sections"].size(); ++i)
        {
            const auto s = map["sections"][i];
            const auto& real = x->arrangement.sections[(size_t) i];
            const int e = s["energy"];
            sectionsRight = s["name"].toString() == real.name && (int) s["startBar"] == at && (int) s["bars"] == real.bars && e >= 1 && e <= 5;
            if (real.name.startsWithIgnoreCase ("Chorus")) chorusEnergy = juce::jmax (chorusEnergy, e);
            if (real.name.startsWithIgnoreCase ("Verse")) verseEnergy = juce::jmin (verseEnergy, e);
            at += real.bars;
        }
        check (map["songId"].toString() == id && map["name"].toString() == "Koolaid Test" && std::abs ((double) map["bpm"] - 120.0) < 0.01
               && map["timeSignature"].toString() == "4/4" && (int) map["bars"] == bars && map["key"].toString() == "C Major",
               "map.json: the song's id, name, tempo, key, time signature and bars");
        check (sectionsRight, "map.json: every section, its start bar, its bars and its energy (1 to 5)");
        check (chorusEnergy == 0 || verseEnergy == 9 || chorusEnergy >= verseEnergy,
               "a chorus is at least as big as a verse (" + juce::String (chorusEnergy) + " vs " + juce::String (verseEnergy) + ")");
        int kicks = 0, snares = 0, hats = 0, outside = 0, sketchKicks = 0;
        const juce::Array<juce::var> noHits;
        const auto* hitList = map["hits"].getArray();
        for (auto& h : hitList != nullptr ? *hitList : noHits)
        {
            const auto d = h["drum"].toString();
            kicks += d == "kick";
            snares += d == "snare";
            hats += d == "hat";
            const int b = h["bar"];
            const double beat = h["beat"];
            if (b < 1 || b > bars || beat < 1.0 || beat >= 5.0) ++outside;
        }
        for (auto& n : x->song.notes)
            if (x->song.parts[(size_t) n.part].type == ss::PartType::drums && n.note == 36) ++sketchKicks;
        check (kicks > 0 && snares > 0 && hats > 0 && kicks == sketchKicks && outside == 0,
               "map.json: every kick (" + juce::String (kicks) + "), snare (" + juce::String (snares) + ") and hat (" + juce::String (hats)
               + "), by bar and beat (from 1)");

        // in the background (what SAVE SONG does), a rename and a delete
        {
            dir.deleteRecursively();
            km::Sender sender;
            sender.send (file, cat);
            sender.send (file, cat);              // (twice: written once)
            check (sender.waitUntilDone (60000) && sender.lastError().isEmpty() && dir.getChildFile ("map.json").existsAsFile(),
                   "SAVE SONG sends it in the background");
        }
        km::rename (id, "Koolaid Renamed");
        check (juce::JSON::parse (dir.getChildFile ("map.json"))["name"].toString() == "Koolaid Renamed", "RENAME: Koolaid Man sees the new name");
        km::remove (id);
        check (! dir.exists(), "DELETE: its folder goes too");

        // a song that comes down from the cloud is made ready for Koolaid Man too
        {
            auto settings = ga::loadSettings();
            settings.code = ga::newSyncCode();
            settings.serverUrl = "http://127.0.0.1:9";
            settings.role = ga::Role::home;
            settings.deviceName = "Home PC";
            ga::saveSettings (settings);
            SongSavantProcessor proc;
            proc.catalog.setCatalog (*cat);
            const auto base = file.loadFileAsString();
            cloudtest::editCopy ([&] (auto& items, auto&)
            {
                cloudtest::putItem (items, cloudtest::songItem ("km-lap-1", "Laptop Groove", 1, cloudtest::songText (base, "Laptop Groove", "km-lap-1", 120)));
            });
            proc.cloud->keepInStep();
            check (proc.koolaid->waitUntilDone (60000) && km::folderFor ("km-lap-1").getChildFile ("map.json").existsAsFile()
                   && juce::JSON::parse (km::folderFor ("km-lap-1").getChildFile ("map.json"))["name"].toString() == "Laptop Groove",
                   "a song made on the laptop: ready for Koolaid Man at home too");
            cloudtest::editCopy ([&] (auto& items, auto&)
            {
                cloudtest::putItem (items, cloudtest::songItem ("km-lap-1", "Laptop Groove", 2, {}, true));
            });
            proc.cloud->keepInStep();
            check (! km::folderFor ("km-lap-1").exists(), "deleted on the laptop: gone here too");
            proc.cloud->turnOff();
        }
        ga::sharedFolder().getChildFile ("Cloud").deleteRecursively();
        if (auto f = ms::find ("Laptop Groove")) ms::remove (f->file);
        ms::remove (file);
        ga::sharedFolder().getChildFile ("Installed").getChildFile ("km.json").deleteFile();
        fakeKm.getParentDirectory().deleteRecursively();
        check (! km::isHere(), "(Koolaid Man gone again)");
        km::folder().deleteRecursively();
    }

    void testFavorites (const sstest::FakeComputer& fc)
    {
        section ("FAVORITES: your sounds and your saved songs");
        namespace fav = ss::favorites;
        namespace ms = ss::mysongs;
        std::atomic<bool> cancel { false };
        const auto cat = ss::buildCatalog (fc.loc, cancel);
        fav::file().deleteFile();
        fav::reloadForTests();

        // hearts: in and out; kept on disk with what the sound is
        const ss::Sound* bass = nullptr;
        const ss::Sound* pad = nullptr;
        for (auto& snd : cat.sounds)
        {
            if (bass == nullptr && snd.kind == ss::Kind::bass) bass = &snd;
            if (pad == nullptr && snd.kind == ss::Kind::pad) pad = &snd;
        }
        if (bass != nullptr && pad != nullptr)
        {
            const bool inOut = ! fav::isFavorite (*bass) && fav::toggle (*bass) && fav::isFavorite (*bass) && ! fav::toggle (*bass) && ! fav::isFavorite (*bass);
            fav::add (*pad);
            fav::add (*bass);
            fav::add (*bass);
            fav::reloadForTests();
            const auto list = fav::sounds();
            check (inOut && list.size() == 2 && list[0].kind == ss::Kind::bass && list[0].name == bass->name && list[0].instrument == bass->instrument
                   && list[1].name == pad->name && fav::file().existsAsFile(),
                   "a heart: in, out, and in again; kept on disk by kind with the sound's name and instrument");
            fav::remove (ss::soundKey (*pad));
            check (fav::sounds().size() == 1 && ! fav::isFavorite (*pad), "REMOVE: out of your favorites");
        }

        // a saved song: everything about it comes back
        ss::SongSession song;
        song.form.description = "dark moody trap, 142 BPM in A minor";
        song.find (cat);
        const auto parts = ss::arrangementParts (*song.currentPalette(), &cat);
        song.updateArrangement (parts);
        const ss::ArrangementPart* bassPart = nullptr;
        for (auto& p : parts) if (p.type == ss::PartType::bass) bassPart = &p;
        ss::Pattern pat;
        pat.bars = 8;
        pat.notes = { { 0.0, 1.0, 45, 100 }, { 4.0, 1.0, 41, 90 } };
        if (bassPart != nullptr) song.storePattern (1, *bassPart, pat);
        ss::toggleArrangementCell (song.arrangement, 0, parts[0]);
        song.palettes[0].slots[1].cycle (1);                  // another bass sound
        song.palettes[0].slots[1].locked = true;
        song.palettes[0].slots[1].keepKey = ss::soundKey (cat.sounds[(size_t) song.palettes[0].slots[1].current().sound]);
        const int chosenBass = song.palettes[0].slots[1].current().sound;

        for (auto& f : ms::folder().findChildFiles (juce::File::findFiles, false, "*.songsavant")) f.deleteFile();
        ms::backupFolder().deleteRecursively();
        check (ms::suggestedName (song) == "Dark moody trap", "a new song's name: the description's first words (" + ms::suggestedName (song) + ")");
        song.savedAs = "Back Roads";
        const auto file = ms::save (song, "Back Roads");
        const auto listed = ms::list();
        check (file.existsAsFile() && listed.size() == 1 && listed[0].name == "Back Roads" && listed[0].style.contains ("Trap") && listed[0].key == 21
               && std::abs (listed[0].bpm - 142.0) < 0.01 && listed[0].sections == 7 && listed[0].bars == 72 && ! listed[0].blank,
               "SAVE SONG: a file in My Songs, with its style, key, tempo and size");
        ss::SongSession back;
        if (auto x = ms::load (file)) back.fromXml (*x);
        back.restore (cat);
        check (back.form.description == song.form.description && back.arrangement.sections.size() == 7 && back.savedAs == "Back Roads"
               && (bassPart == nullptr || back.isMine (1, bassPart->role))
               && back.arrangement.sections[0].modeFor (parts[0].role) == song.arrangement.sections[0].modeFor (parts[0].role)
               && ! back.palettes.empty() && back.palettes[0].slots[1].current().sound == chosenBass && back.palettes[0].slots[1].locked,
               "OPEN: the description, the map, your notes and the sounds you picked all come back");

        // saved over: a copy of the old one first; names; rename; delete; bring back
        song.form.description = "dark moody trap, 140 BPM in A minor";
        const auto again = ms::save (song, "Back Roads");
        check (again == file && ms::list().size() == 1 && ms::backups().size() == 1 && ms::backups()[0].why == "before saving over"
               && ms::freeName ("Back Roads") == "Back Roads 2" && ms::freeName ("Something New") == "Something New",
               "saving over a song keeps a copy of the old one in Backups; a new song gets a name of its own");
        ms::save (song, "Second");
        const auto renamed = ms::rename (file, "Night Drive");
        const auto clash = ms::rename (renamed, "Second");
        bool savedAsFollows = false;
        if (auto x = ms::load (renamed)) savedAsFollows = x->getStringAttribute ("savedAs") == "Night Drive";
        check (renamed.existsAsFile() && ! file.existsAsFile() && ms::find ("Night Drive").has_value() && ! ms::find ("Back Roads").has_value()
               && clash == juce::File() && savedAsFollows, "RENAME: a new name (not one another song has)");
        const auto backupsBefore = ms::backups().size();
        check (ms::remove (renamed) && ! renamed.exists() && ms::backups().size() == backupsBefore + 1 && ms::backups()[0].why == "deleted"
               && ms::list().size() == 1, "DELETE: gone from My Songs, a copy in Backups");
        const auto restored = ms::restore (ms::backups()[0]);
        check (restored.existsAsFile() && ms::find ("Night Drive (restored)").has_value() && ms::list().size() == 2, "BACKUPS: a song back, as its own");

        // USE IT: a favorite on a card, locked; it stays there when the song is saved and opened again
        if (pad != nullptr)
        {
            const int padIdx = ss::findSoundByKey (cat, ss::soundKey (*pad));
            ss::SongSession s2;
            s2.form.description = "dark moody trap, 142 BPM in A minor";
            s2.find (cat);
            juce::String role;
            for (auto& sl : s2.palettes[0].slots) if (sl.part.role.containsIgnoreCase ("Pad")) role = sl.part.role;
            if (role.isEmpty()) role = s2.palettes[0].slots.back().part.role;
            const bool put = s2.putSound (cat, padIdx, role);
            const ss::PaletteSlot* slot = nullptr;
            for (auto& sl : s2.palettes[0].slots) if (sl.part.role == role) slot = &sl;
            ss::SongSession s3;
            s3.fromXml (*s2.toXml());
            s3.restore (cat);
            const ss::PaletteSlot* slot3 = nullptr;
            for (auto& sl : s3.palettes[0].slots) if (sl.part.role == role) slot3 = &sl;
            check (put && slot != nullptr && slot->current().sound == padIdx && slot->locked && slot3 != nullptr && slot3->current().sound == padIdx
                   && ! s2.putSound (cat, padIdx, "No Such Card"),
                   "USE IT: a favorite on a card, locked, and still there after saving and opening");
        }
    }

    void testGrooveGrabberLink (const sstest::FakeComputer& fc)
    {
        section ("Groove Grabber hand-off");
        std::atomic<bool> cancel { false };
        const auto cat = ss::buildCatalog (fc.loc, cancel);

        // the kits you saved in Groove Grabber are drum kits here
        const ss::Sound* kit = nullptr;
        for (auto& snd : cat.sounds) if (ss::isGrooveGrabberKit (snd)) kit = &snd;
        check (kit != nullptr && kit->name == "Nashville Knock" && kit->kind == ss::Kind::drums && kit->instrument == "Groove Grabber"
               && kit->library == "Country kits" && kit->yours, "a saved Groove Grabber kit is in the library");
        if (kit != nullptr)
        {
            check (kit->styles.contains ("Country") && kit->styles.contains ("Modern Nashville") && kit->styles.contains ("Today"), "its genre, style and era");
            check (kit->character.contains ("Punchy") && kit->character.contains ("Warm") && kit->character.contains ("Dry")
                   && kit->character.contains ("Live") && kit->character.contains ("808"), "its character, from Groove Grabber's sliders: "
                   + kit->character.joinIntoString (", "));
            check (ss::drumForm (*kit) == ss::DrumForm::kit && kit->description.contains ("A Major"), "a kit, tuned to its key");
            check (ss::howToLoad (*kit).contains ("MY KITS") && ss::whereToPaste (*kit).contains ("MY KITS"), "how to load it: Groove Grabber's MY KITS");
            {
                // its sounds, so the drum piano roll's rows are its own (1.25.0)
                const auto d = ss::grooveGrabberDrums (kit->pads);
                check (kit->pads.size() == 3 && kit->pads.contains ("808") && d.rows.joinIntoString (",") == "kick,808,snare",
                       "the kit's own sounds are its drum rows: " + d.rows.joinIntoString (","));
            }

            // made for this very style, your own kit is the drums pick
            const auto brief = ss::readBrief ("modern country, warm", ss::Genre::country, "country.modern");
            const auto pals = ss::makePalettes (cat, brief);
            juce::String drumsPick;
            for (auto& slot : pals[0].slots)
                if (ss::partTypeFor (slot.part) == ss::PartType::drums && slot.current().isValid())
                    drumsPick = cat.sounds[(size_t) slot.current().sound].name;
            check (drumsPick == "Nashville Knock", "your Groove Grabber kit for the style is the drums pick, got " + drumsPick);
            check (ss::drumNotesFor (pals[0], &cat).source == "Groove Grabber's pads", "the starter drums play Groove Grabber's pads");
            ss::PartSpec drumPart;
            drumPart.role = "Drums";
            drumPart.kinds = { ss::Kind::drums };
            check (ss::scoreSound (*kit, drumPart, ss::readBrief ("pop")) + 6.0f < ss::scoreSound (*kit, drumPart, brief),
                   "a kit made for another genre counts for much less");
            for (auto& slot : pals[0].slots)
                if (ss::partTypeFor (slot.part) == ss::PartType::drums)
                    check (ss::whyItWorksPoints (cat, slot).joinIntoString ("|").contains ("Your own kit, built in Groove Grabber from your samples (made for Country)"),
                           "why it works: your own kit from Groove Grabber");
        }
        {
            const auto dir = ss::paths::tempDir().getChildFile ("gg kits");
            dir.getChildFile ("Rock/Empty.ggkit").create();
            dir.getChildFile ("Rock/Empty.ggkit").replaceWithText (R"({"name": "Empty", "genre": "rock", "slots": {}})");
            dir.getChildFile ("Rock/Broken.ggkit").replaceWithText ("{ not json");
            check (ss::readGrooveGrabberKits (dir).empty(), "an empty or damaged kit file is left out");
            dir.deleteRecursively();
        }

        // Groove Grabber's pads: the 808 plays with the kick in a style built on the 808
        {
            const auto gg = ss::grooveGrabberDrums();
            check (gg.note ("kick") == 36 && gg.note ("snare") == 38 && gg.note ("hat") == 42 && gg.note ("808") == 52 && gg.note ("tomlow") == 43,
                   "Groove Grabber's pad layout");
            const auto trap = ss::planParts (ss::readBrief ("trap 140 BPM in A minor"));
            int kicks = 0, eights = 0;
            for (auto* e : ss::makePart (trap, ss::PartType::drums, gg))
                if (e->message.isNoteOn()) { kicks += e->message.getNoteNumber() == 36; eights += e->message.getNoteNumber() == 52; }
            check (eights > 0 && eights <= kicks, "trap: the kit's 808 plays with the kick (" + juce::String (eights) + " of " + juce::String (kicks) + ")");
            check (ss::describePart (trap, ss::PartType::drums, gg).contains ("808 (E2)"), "and the part says so: " + ss::describePart (trap, ss::PartType::drums, gg));
            const auto rock = ss::planParts (ss::readBrief ("classic rock"));
            int rock808 = 0;
            for (auto* e : ss::makePart (rock, ss::PartType::drums, gg)) rock808 += e->message.isNoteOn() && e->message.getNoteNumber() == 52;
            check (rock808 == 0, "rock: no 808");
        }

        // SEND TO GROOVE GRABBER: the song as a file Groove Grabber reads
        {
            ss::SongSession song;
            song.form.description = "modern country like Morgan Wallen, warm";
            song.form.genre = (int) ss::Genre::country;
            song.form.styleId = "country.modern";
            song.form.key = 21;
            song.form.bpm = 92;
            check (ss::songNameFor (song) == "Modern Country Like Morgan Wallen", "a song name from the description: " + ss::songNameFor (song));
            song.form.fromSong = "Back Roads";
            check (ss::songNameFor (song) == "Back Roads", "or the Key Compass song's name");
            std::vector<ss::ArrangementPart> parts { { "Drums", "Drums - Nashville Knock", ss::PartType::drums, ss::Kind::drums, false } };
            song.updateArrangement (parts);

            const auto f = ss::sendToGrooveGrabber (song, "Nashville Knock");
            check (f.existsAsFile() && f.getParentDirectory() == ss::grooveGrabberSongsFolder() && f.getFileName() == "Back Roads.sssong"
                   && ss::grooveGrabberSongsFolder().getParentDirectory() == ss::paths::documentsDir(), "written to Documents/Song Savant/Songs");
            const auto v = juce::JSON::parse (f);
            check (v["app"] == "Song Savant" && v["name"] == "Back Roads" && v["genre"] == "country" && v["style"] == "country.modern"
                   && (int) v["key"] == 21 && (int) v["bpm"] == 92 && v["drums"] == "Nashville Knock", "the song: genre, style, key, tempo, drums");
            check (v["description"].toString() == "modern country like Morgan Wallen, warm, 92 BPM in A minor"
                       && juce::Time::fromISO8601 (v["sent"].toString()).toMilliseconds() > 0,
                   "its description, with the tempo and key so Groove Grabber's YOUR SONG shows them, and when it was sent: " + v["description"].toString());
            {
                // a tempo or key in your own words stays as you wrote it (nothing twice)
                ss::SongSession words;
                words.form.description = "dark trap, 140 bpm in Eb minor.";
                words.form.key = -1;
                words.form.bpm = 0;
                const auto both = ss::wordsForGrooveGrabber (words);
                words.form.description = "dark trap in Eb minor";
                const auto tempoAdded = ss::wordsForGrooveGrabber (words);
                words.form.description = {};
                words.form.key = 15;
                words.form.keySpelling = ss::KeySpelling::flats;
                words.form.bpm = 70;
                const auto none = ss::wordsForGrooveGrabber (words);
                check (both == "dark trap, 140 bpm in Eb minor" && tempoAdded.startsWith ("dark trap in Eb minor, ") && tempoAdded.endsWith (" BPM")
                           && none == "70 BPM in Eb minor",
                       "only what the words don't say is added: " + both + " / " + tempoAdded + " / " + none);
            }
            auto* secs = v["sections"].getArray();
            check (secs != nullptr && secs->size() == (int) song.arrangement.sections.size() && secs->size() > 2
                   && (*secs)[0]["name"] == song.arrangement.sections[0].name && (int) (*secs)[0]["bars"] > 0, "the arrangement's sections");

            // no key given: the key the starter parts were made in
            song.form.key = -1;
            song.form.description = "worship";
            song.form.genre = -1;
            song.form.styleId = {};
            song.form.fromSong = {};
            const auto v2 = juce::JSON::parse (ss::sendToGrooveGrabber (song, {}));
            check ((int) v2["key"] == song.partsPlan().key && v2["genre"] == "worship" && v2["style"] == "" && v2["name"] == "Worship",
                   "without a key: the starter parts' key (" + v2["keyName"].toString() + ")");
        }

        {
            // (1.25.0) the key a progression is in
            auto typed = [] (const juce::String& t)
            {
                std::vector<ss::Chord> v;
                juce::String bad;
                for (auto& n : ss::chordsFromTyped (t, bad)) if (auto c = ss::chordFromName (n)) v.push_back (*c);
                return v;
            };
            const int owners = ss::keyOfChords (typed ("Fm9 Bb13 Ebmaj9 Cm9 Cm9 Dm7b5 Bb7"));
            check (owners == 3 && ss::keyOfChords (typed ("C G Am F")) == 0 && ss::keyOfChords (typed ("Am F C G")) == 21
                       && ss::keyOfChords (typed ("Dm G C")) == 0 && ss::keyOfChords (typed ("Cm Fm G7 Cm")) == 12 && ss::keyOfChords ({}) == -1,
                   "the key of the chords: Fm9 Bb13 Ebmaj9 Cm9 is Eb major (" + ss::keyName (owners) + "), C G Am F C major, Am F C G A minor, "
                   "Dm G C C major, Cm Fm G7 Cm C minor");

            // a song with no key given, your own chords typed in its verse: Groove Grabber gets their key; and when you
            // then set the key, the notes under them stay as you wrote them (the rest move with the key, as before)
            ss::SongSession mine;
            mine.form.description = "neo soul";
            const ss::ArrangementPart keys { "Keys", "Keys - Rhodes", ss::PartType::chords, ss::Kind::keys, false };
            const ss::ArrangementPart bass { "Bass", "Bass - Finger Bass", ss::PartType::bass, ss::Kind::bass, false };
            mine.updateArrangement ({ keys, bass });
            const auto plan = mine.partsPlan();
            int verse = -1, other = -1;
            for (int i = 0; i < (int) mine.arrangement.sections.size(); ++i)
            {
                const auto& sec = mine.arrangement.sections[(size_t) i];
                if (verse < 0 && sec.name.startsWith ("Verse") && sec.modeFor ("Keys").isNotEmpty()) verse = i;
                else if (other < 0 && ! sec.name.startsWith ("Verse") && sec.modeFor ("Bass").isNotEmpty()) other = i;
            }
            check (! plan.keyGiven && verse >= 0 && other >= 0 && mine.ownChordsKey() == -1 && ! mine.keyGiven() && ! mine.tempoGiven(),
                   "a song with no key or tempo given (Song Savant picked " + plan.keyText() + ")");
            const juce::StringArray verseChords { "Fm9", "Bb13", "Ebmaj9", "Cm9" };
            for (int bar = 0; bar < mine.arrangement.sections[(size_t) verse].bars; ++bar)
                ss::setSectionChord (mine.arrangement, plan, verse, bar, verseChords[bar % 4]);
            const auto sent = juce::JSON::parse (ss::sendToGrooveGrabber (mine, {}));
            check (mine.ownChordsKey() == 3 && (int) sent["key"] == 3 && sent["keyName"] == "Eb Major"
                       && sent["description"].toString().endsWith ("BPM in Eb major"),
                   "Groove Grabber gets the key of the chords you typed: " + sent["keyName"].toString() + " (" + sent["description"].toString() + ")");

            ss::Pattern fm9;                                         // your Fm9, written while the song was in Song Savant's key
            fm9.bars = 1;
            fm9.key = plan.key;
            fm9.notes = { { 0, 4, 53, 90 }, { 0, 4, 56, 90 }, { 0, 4, 60, 90 }, { 0, 4, 63, 90 }, { 0, 4, 67, 90 } };
            mine.storePattern (verse, keys, fm9);
            ss::Pattern line;                                        // a bass line under Song Savant's chords
            line.bars = 1;
            line.key = plan.key;
            line.notes = { { 0, 1, 45, 100 } };
            mine.storePattern (other, bass, line);
            mine.form.key = 3;                                       // Key: Eb Major
            const auto after = mine.partsPlan();
            mine.keyChanged (plan.key, after.key);
            const auto heard = ss::playPattern (*mine.patterns.find ("Keys", mine.arrangement.sections[(size_t) verse].patternFor ("Keys")), 1, after.key);
            const auto moved = ss::playPattern (*mine.patterns.find ("Bass", mine.arrangement.sections[(size_t) other].patternFor ("Bass")), 1, after.key);
            juce::Array<int> heardNotes;
            for (auto& n : heard) heardNotes.add (n.note);
            check (heardNotes == juce::Array<int> { 53, 56, 60, 63, 67 } && moved.size() == 1 && moved[0].note != 45 && mine.keyGiven(),
                   "Key set to Eb Major: your Fm9 under the chords you typed stays an Fm9; the bass under Song Savant's chords moves with the key");
        }

        // a kit you save in Groove Grabber comes back by itself, on the drum card when it was built for this song
        {
            const auto dir = ss::paths::tempDir().getChildFile ("gg kits back");
            dir.deleteRecursively();
            auto writeKit = [&dir] (const juce::String& name, const juce::String& description)
            {
                auto f = dir.getChildFile ("Trap/" + name + ".ggkit");
                f.getParentDirectory().createDirectory();
                f.replaceWithText ("{\"name\": \"" + name + "\", \"genre\": \"trap\", \"style\": \"trap.nydrill\", \"description\": \"" + description
                                   + "\", \"slots\": {\"kick\": {\"path\": \"k.wav\"}, \"808\": {\"path\": \"808.wav\"}}}");
                return f;
            };
            writeKit ("Old Faithful", "something else");
            auto base = cat;
            base.sounds.erase (std::remove_if (base.sounds.begin(), base.sounds.end(), [] (const ss::Sound& x) { return ss::isGrooveGrabberKit (x); }),
                               base.sounds.end());
            const auto since = ss::grooveGrabberKitFiles (dir);
            const auto sentAt = juce::Time::getCurrentTime();
            writeKit ("After Dark Vault", "Modern Trap");
            check (ss::grooveGrabberKitFiles (dir) != since && ss::grooveGrabberKitFiles (dir).size() == 2, "saving a kit changes what Song Savant sees in the folder");

            const auto merged = ss::withGrooveGrabberKits (base, dir);
            int kits = 0;
            for (auto& x : merged.sounds) kits += ss::isGrooveGrabberKit (x) ? 1 : 0;
            check (kits == 2 && merged.sounds.size() == base.sounds.size() + 2, "the library gets the kits without being read again");
            bool sorted = true;
            for (size_t i = 1; i < merged.sounds.size(); ++i)
                if (merged.sounds[i - 1].kind == merged.sounds[i].kind && merged.sounds[i - 1].name.compareNatural (merged.sounds[i].name) > 0) sorted = false;
            check (sorted, "and stays in order");

            ss::SongSession song;
            song.form.description = "modern trap";
            check (ss::newKitForSong (dir, since, song) == "after dark vault|groove grabber|trap / drill kits",
                   "the kit built for this song (same description) is found: " + ss::newKitForSong (dir, since, song));
            song.form.description = "dark trap";
            check (ss::newKitForSong (dir, since, song).isEmpty(), "a kit built for another song isn't");
            check (ss::newKitForSong (dir, since, song, sentAt).isNotEmpty(), "...unless it was saved after this song was sent to Groove Grabber");
            check (ss::newKitForSong (dir, ss::grooveGrabberKitFiles (dir), song, sentAt).isEmpty(), "only kits saved since the last look");
            check (ss::newKitForSong (dir, since, song, sentAt + juce::RelativeTime::seconds (60)).isEmpty(), "and not ones saved before it was sent");

            {
                // Groove Grabber keeps the words it was sent (with the tempo and key) with the kit: still this song's
                ss::SongSession sent;
                sent.form.description = "late night drill";
                sent.form.key = 17;
                sent.form.bpm = 142;
                const auto before = ss::grooveGrabberKitFiles (dir);
                writeKit ("Night Shift", ss::wordsForGrooveGrabber (sent));
                check (ss::wordsForGrooveGrabber (sent) == "late night drill, 142 BPM in F minor"
                           && ss::newKitForSong (dir, before, sent) == "night shift|groove grabber|trap / drill kits",
                       "a kit built from the words sent (with the tempo and key) comes back to this song: " + ss::newKitForSong (dir, before, sent));
                dir.getChildFile ("Trap/Night Shift.ggkit").deleteFile();
            }

            song.form.description = "modern trap";
            song.find (merged);
            const auto key = ss::newKitForSong (dir, since, song);
            check (ss::putOnDrumCard (song, merged, key) == (int) song.palettes.size(), "it goes on every palette's drum card");
            bool onCard = true;
            for (auto& pal : song.palettes)
                for (auto& slot : pal.slots)
                    if (ss::partTypeFor (slot.part) == ss::PartType::drums)
                        onCard = onCard && slot.locked && slot.current().isValid() && merged.sounds[(size_t) slot.current().sound].name == "After Dark Vault";
            check (onCard, "locked, as the card's sound");
            song.newPalettes (merged);
            juce::String kept;
            for (auto& slot : song.palettes[0].slots)
                if (ss::partTypeFor (slot.part) == ss::PartType::drums && slot.current().isValid()) kept = merged.sounds[(size_t) slot.current().sound].name;
            check (kept == "After Dark Vault", "and it stays through NEW PALETTES (got " + kept + ")");
            check (ss::drumNotesFor (song.palettes[0], &merged).source == "Groove Grabber's pads", "so the drum parts and ARRANGE use its pads");
            dir.deleteRecursively();
        }
    }

    void testSketch()
    {
        section ("Hearing the parts (PLAY: the sketch player)");
        const auto plan = ss::planParts (ss::readBrief ("trap 140 BPM in A minor"));
        std::vector<ss::ArrangementPart> parts { { "Drums", "Drums", ss::PartType::drums, ss::Kind::drums, false },
                                                 { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false },
                                                 { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false },
                                                 { "Pad", "Pad", ss::PartType::pad, ss::Kind::pad, false },
                                                 { "Lead", "Lead", ss::PartType::hook, ss::Kind::lead, false } };
        const auto loop = ss::sketchOfParts (plan, parts);
        bool sorted = true;
        for (size_t i = 1; i < loop.notes.size(); ++i) sorted = sorted && loop.notes[i - 1].start <= loop.notes[i].start;
        int partsWithNotes = 0;
        for (int p = 0; p < 5; ++p)
            for (auto& n : loop.notes) if (n.part == p) { ++partsWithNotes; break; }
        check (loop.loop && loop.parts.size() == 5 && partsWithNotes == 5 && sorted && std::abs (loop.lengthBeats - plan.bars * 4.0) < 1e-9
               && std::abs (loop.bpm - 140.0) < 0.01, "the starter parts as a loop: every part, in order, " + juce::String (plan.bars) + " bars at 140 BPM");

        const double sr = 48000.0, samplesPerBeat = sr * 60.0 / 140.0;
        ss::SketchPlayer p;
        p.prepare (sr);
        p.setSong (std::make_shared<const ss::SketchSong> (loop));
        juce::AudioBuffer<float> buf (2, 512);
        const ss::SketchPlayer::Host app;                     // the app: no DAW
        p.process (buf, app);
        check (buf.getMagnitude (0, 512) == 0.0f && p.getPosition() < 0.0 && ! p.isPlaying(), "silent until PLAY");
        p.play();
        float peak = 0.0f;
        const int blocks = (int) (samplesPerBeat * 8.0 / 512.0);           // two bars
        for (int i = 0; i < blocks; ++i) { p.process (buf, app); peak = juce::jmax (peak, buf.getMagnitude (0, 512)); }
        const double expected = blocks * 512.0 / samplesPerBeat;
        check (peak > 0.05f && peak <= 1.0f, "PLAY makes sound (peak " + juce::String (peak, 2) + "), never louder than full scale");
        check (std::abs (p.getPosition() - expected) < 0.01, "in time: " + juce::String (p.getPosition(), 3) + " beats after " + juce::String (expected, 3));
        for (int i = 0; i < (int) (samplesPerBeat * 26.0 / 512.0); ++i) p.process (buf, app);
        check (p.getPosition() >= 0.0 && p.getPosition() < 8.0, "the starter parts loop (back at beat " + juce::String (p.getPosition(), 2) + ")");
        p.stop();
        for (int i = 0; i < 100; ++i) p.process (buf, app);
        check (! p.isPlaying() && p.getPosition() < 0.0 && buf.getMagnitude (0, 512) < 1.0e-3f, "STOP: silent again");

        // inside a DAW: its tempo and position, and it stops when the DAW stops
        ss::SketchPlayer::Host daw;
        daw.known = true;
        daw.playing = true;
        daw.bpm = 90.0;
        daw.ppq = 16.0;
        p.play();
        p.process (buf, daw);
        check (std::abs (p.getPosition() - (16.0 + 512.0 * 90.0 / 60.0 / sr)) < 1.0e-6, "follows the DAW's position and tempo");
        daw.ppq = 300.0;
        p.process (buf, daw);
        check (std::abs (p.getPosition() - std::fmod (300.0 + 512.0 * 90.0 / 60.0 / sr, loop.lengthBeats)) < 1.0e-6, "and its jumps (looping the parts)");
        daw.playing = false;
        for (int i = 0; i < 100; ++i) p.process (buf, daw);
        check (p.getPosition() < 0.0 && buf.getMagnitude (0, 512) < 1.0e-3f, "the DAW stops: so does the sketch");
        p.stop();

        // the whole song plays once, then stops by itself
        ss::SketchSong shortSong;
        shortSong.loop = false;
        shortSong.lengthBeats = 4.0;
        shortSong.bpm = 120.0;
        shortSong.parts.push_back ({ "Bass", ss::PartType::bass, ss::Kind::bass, "Bass" });
        shortSong.notes.push_back ({ 0.0, 1.0, 45, 100, 0 });
        p.setSong (std::make_shared<const ss::SketchSong> (shortSong));
        p.play();
        for (int i = 0; i < (int) (sr * 2.5 / 512.0); ++i) p.process (buf, app);
        check (! p.isPlaying(), "the whole song plays to the end, then stops");

        const auto song = ss::sketchOfSong (plan, ss::makeArrangement (plan, parts, {}, ss::SongShape::full), parts);
        check (! song.loop && song.lengthBeats >= 32.0 && song.parts.size() == 5 && ! song.notes.empty(), "the whole song (ARRANGE): "
               + juce::String (song.lengthBeats / 4.0, 0) + " bars, played once");

        {
            // ARRANGE's M / S and LOOP: a long held bass note (part 0) and a pad (part 1)
            ss::SketchSong two;
            two.bpm = 120.0;
            two.lengthBeats = 32.0;
            two.parts.push_back ({ "Bass", ss::PartType::bass, ss::Kind::bass, "Bass" });
            two.parts.push_back ({ "Pad", ss::PartType::pad, ss::Kind::pad, "Pad" });
            for (int b = 0; b < 8; ++b)
            {
                two.notes.push_back ({ b * 4.0, 4.0, 45, 100, 0 });
                two.notes.push_back ({ b * 4.0, 4.0, 69, 100, 1 });
            }
            auto level = [&buf, &app, sr] (ss::SketchPlayer& q, double seconds)
            {
                float peak = 0.0f;
                for (int i = 0; i < (int) (sr * seconds / 512.0); ++i) { q.process (buf, app); peak = juce::jmax (peak, buf.getMagnitude (0, 512)); }
                return peak;
            };
            ss::SketchPlayer q;
            q.prepare (sr);
            q.setSong (std::make_shared<const ss::SketchSong> (two));
            q.setMix (3, 0);                                      // both muted
            q.play();
            const float allMuted = level (q, 0.6);
            q.setMix (1, 0);                                      // the pad comes back in
            const float padBack = level (q, 0.6);
            q.setMix (1, 1);                                      // the bass soloed (and muted: solo wins)
            const float soloed = level (q, 0.6);
            q.stop();
            check (allMuted < 1.0e-4f && padBack > 0.01f && soloed > 0.01f, "M silences a track (and it comes back in where it is); S plays only the soloed ones");
            // LOOP from beat 4 to beat 8: playing from beat 5, after two seconds (4 beats) it's still between 4 and 8
            q.setMix (0, 0);
            q.setLoop (4.0, 8.0);
            q.play (5.0);
            level (q, 2.0);
            const double at = q.getPosition();
            q.setLoop (-1.0, -1.0);
            level (q, 2.0);
            const double free = q.getPosition();
            q.stop();
            check (at >= 4.0 && at < 8.0 && free > 8.0, "LOOP: round and round from beat 4 to beat 8 (" + juce::String (at, 2) + "); off, it plays on ("
                   + juce::String (free, 2) + ")");
        }

        // SS_SKETCH_WAV=<file>: what PLAY sounds like, 8 bars of a few styles, to listen to
        if (const auto wav = juce::SystemStats::getEnvironmentVariable ("SS_SKETCH_WAV", {}); wav.isNotEmpty())
        {
            juce::AudioBuffer<float> all (2, 0);
            for (auto* desc : { "trap 140 BPM in A minor", "modern country 112 BPM in G", "warm worship 72 BPM in D", "90s boom bap 90 BPM in C minor" })
            {
                const auto pl = ss::planParts (ss::readBrief (desc));
                std::vector<ss::ArrangementPart> ps { { "Drums", "Drums", ss::PartType::drums, ss::Kind::drums, false },
                                                      { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false },
                                                      { "Rhythm", "Rhythm", ss::PartType::chords, juce::String (desc).contains ("country") ? ss::Kind::guitar : ss::Kind::piano, false },
                                                      { "Pad", "Pad", ss::PartType::pad, ss::Kind::pad, false },
                                                      { "Lead", "Lead", ss::PartType::hook, ss::Kind::lead, false } };
                ss::SketchPlayer sp;
                sp.prepare (44100.0);
                sp.setSong (std::make_shared<const ss::SketchSong> (ss::sketchOfParts (pl, ps)));
                sp.play();
                const int total = (int) (44100.0 * 60.0 / pl.bpm * 4.0 * pl.bars);
                const int start = all.getNumSamples();
                all.setSize (2, start + total, true, true);
                juce::AudioBuffer<float> block (2, 512);
                for (int pos = 0; pos < total; pos += 512)
                {
                    sp.process (block, {});
                    const int n = juce::jmin (512, total - pos);
                    for (int c = 0; c < 2; ++c) all.copyFrom (c, start + pos, block, c, 0, n);
                }
            }
            juce::File f (wav);
            f.deleteFile();
            juce::WavAudioFormat fmt;
            if (auto out = std::unique_ptr<juce::AudioFormatWriter> (fmt.createWriterFor (new juce::FileOutputStream (f), 44100.0, 2, 16, {}, 0)))
                out->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
            std::cout << "  wrote " << f.getFullPathName() << std::endl;
        }

        // the song follows the DAW's tempo, unless the BPM box says otherwise
        ss::SongSession s;
        s.form.description = "worship";
        s.hostBpm = 128.0;
        check (std::abs (s.partsPlan().bpm - 128.0) < 0.01, "inside a DAW the song follows its tempo");
        s.form.bpm = 72.0;
        check (std::abs (s.partsPlan().bpm - 72.0) < 0.01, "unless the BPM box says otherwise");
    }

    void testPatterns()
    {
        section ("Your own parts: patterns (the piano roll)");
        using ss::PatternNote;
        // keys: a pattern moves with the song's key
        check (ss::keyShift (0, 9) == -3 && ss::keyShift (0, 2) == 2 && ss::keyShift (2, 0) == -2 && ss::keyShift (21, 14) == 5, "the nearest way between keys");
        std::vector<PatternNote> cMajor { { 0, 1, 60, 100 }, { 1, 1, 64, 100 }, { 2, 1, 67, 100 }, { 3, 1, 71, 100 } };   // C E G B
        const auto inD = ss::moveToKey (cMajor, 0, 2);
        check (inD[0].note == 62 && inD[1].note == 66 && inD[3].note == 73, "C major to D major: up a tone");
        const auto inCMinor = ss::moveToKey (cMajor, 0, 12);
        check (inCMinor[0].note == 60 && inCMinor[1].note == 63 && inCMinor[2].note == 67 && inCMinor[3].note == 70,
               "C major to C minor: the 3rd and 7th come down (C Eb G Bb)");
        const auto back = ss::moveToKey (inCMinor, 12, 0);
        check (back == cMajor, "and back to major");

        // a section longer than its pattern repeats it; a shorter one stops early
        ss::Pattern two;
        two.bars = 2;
        two.key = 2;
        two.notes = { { 0, 2, 50, 90 }, { 4, 4, 54, 90 }, { 9, 1, 57, 90 } };          // the last is past bar 2: kept, not played
        const auto four = ss::playPattern (two, 4, 2);
        check (four.size() == 4 && std::abs (four[2].start - 8.0) < 1e-9 && four[3].note == 54, "a 2-bar pattern in a 4-bar section plays twice");
        const auto one = ss::playPattern (two, 1, 2);
        check (one.size() == 1 && std::abs (one[0].length - 2.0) < 1e-9, "in a 1-bar section it stops early");
        const auto longer = ss::unrolled (two, 4);
        check (longer.bars == 4 && longer.notes.size() == 4, "made longer, the pattern repeats into the new bars");

        ss::PatternBook book;
        book.set ("Bass", "Chorus", two);
        const auto x = book.toXml();
        const auto again = ss::PatternBook::fromXml (*x);
        check (again == book && again.hasAny ("Bass") && ! again.hasAny ("Lead"), "your patterns are saved and read back");

        // the arrangement: one pattern per section name, unless a section is made different
        const auto plan = ss::planParts (ss::readBrief ("warm modern worship 72 BPM in D major"));
        std::vector<ss::ArrangementPart> parts { { "Drums", "Drums", ss::PartType::drums, ss::Kind::drums, false },
                                                 { "Bass", "Bass - Warm", ss::PartType::bass, ss::Kind::bass, false },
                                                 { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false },
                                                 { "Lead", "Lead", ss::PartType::hook, ss::Kind::lead, false } };
        auto a = ss::makeArrangement (plan, parts, {}, ss::SongShape::full);
        const auto choruses = ss::sectionsUsing (a, "Bass", "Chorus");
        check (choruses.size() >= 2 && ss::patternNames (a, "Bass").contains ("Verse") && ss::mainSection (a, "Bass") == choruses.front(),
               "every Chorus shares one pattern; a card stands for the first chorus (" + juce::String ((int) choruses.size()) + " choruses)");
        const int last = choruses.back();
        const auto own = ss::makeSectionDifferent (a, last, "Bass");
        check (own == "Chorus " + juce::String ((int) choruses.size()) && a.sections[(size_t) last].patternFor ("Bass") == own
               && a.sections[(size_t) last].patternFor ("Keys") == "Chorus" && ss::sectionsUsing (a, "Bass", "Chorus").size() == choruses.size() - 1,
               "the last chorus gets its own bass pattern (" + own + "); the keys still share theirs");
        const auto ax = a.toXml();
        check (ss::Arrangement::fromXml (*ax).sections[(size_t) last].patternFor ("Bass") == own, "and the arrangement remembers it");
        ss::setPatternBars (a, "Bass", "Chorus", 16);
        bool all16 = true;
        for (int i : ss::sectionsUsing (a, "Bass", "Chorus")) all16 = all16 && a.sections[(size_t) i].bars == 16;
        check (all16 && a.sections[(size_t) last].bars != 16, "a pattern's length: every section that plays it");

        // what plays: yours where you made it, the suggestion elsewhere
        ss::PatternBook mine;
        ss::Pattern bassline;
        bassline.bars = 4;
        bassline.key = plan.key;
        bassline.notes = { { 0, 4, 38, 101 }, { 4, 4, 45, 101 }, { 8, 4, 47, 101 }, { 12, 4, 43, 101 } };
        mine.set ("Bass", "Chorus", bassline);
        const int c1 = ss::sectionsUsing (a, "Bass", "Chorus").front();
        const auto played = ss::sectionNotes (plan, a, c1, parts[1], ss::generalMidiDrums(), &mine);
        bool yours = played.size() == 16;          // 4 bars of yours, repeated through a 16-bar chorus
        for (auto& n : played) yours = yours && n.velocity == 101;
        check (yours, "a chorus plays your pattern, repeated to fill it");
        const auto verse = ss::sectionsUsing (a, "Bass", "Verse").front();
        bool suggested = false;
        for (auto& n : ss::sectionNotes (plan, a, verse, parts[1], ss::generalMidiDrums(), &mine)) suggested = suggested || n.velocity != 101;
        check (suggested, "the verse still plays the suggestion");
        const auto song = ss::arrangeParts (plan, a, parts, ss::generalMidiDrums(), &mine);
        int ours = 0;
        for (int i = 0; i < song[1].notes.getNumEvents(); ++i)
            if (song[1].notes.getEventPointer (i)->message.isNoteOn() && song[1].notes.getEventPointer (i)->message.getVelocity() == 101) ++ours;
        check (ours == 16 * (int) ss::sectionsUsing (a, "Bass", "Chorus").size(), "WHOLE SONG has your bass in every chorus that shares it (" + juce::String (ours) + " notes)");
        const auto starter = ss::starterPart (plan, a, &mine, parts[1], ss::generalMidiDrums());
        check (starter.getNumEvents() > 0 && starter.getEventPointer (0)->message.getVelocity() == 101 && ss::starterBars (plan, a, &mine, parts) == 16,
               "the Bass card plays and drags your chorus bass");
        const auto oneBox = ss::arrangePart (plan, a, parts[1], ss::generalMidiDrums(), &mine, c1);
        check (oneBox.size() == 1 && oneBox[0].notes.getStartTime() < 1.0 && oneBox[0].notes.getEndTime() <= 16 * 1920.0 + 1.0,
               "one box on its own: that part in that section, from its first beat");

        // the song keeps them: switched on where they were off, in the song's key, through a new idea
        ss::SongSession songS;
        songS.form.description = "warm modern worship 72 BPM in D major";
        songS.arrangement = ss::makeArrangement (songS.partsPlan(), parts, {}, ss::SongShape::full);
        const auto& secs = songS.arrangement.sections;
        int intro = -1;
        for (int i = 0; i < (int) secs.size(); ++i) if (secs[(size_t) i].modeFor ("Bass").isEmpty()) { intro = i; break; }
        check (intro >= 0, "a section where the bass is off (" + (intro >= 0 ? secs[(size_t) intro].name : juce::String ("none")) + ")");
        if (intro >= 0)
        {
            auto p = songS.patternAt (intro, parts[1], ss::generalMidiDrums());
            check (! songS.isMine (intro, "Bass") && ! p.notes.empty() && p.bars == secs[(size_t) intro].bars, "where it's off, the piano roll still offers the suggestion");
            p.notes = { { 0, 2, 50, 77 } };
            songS.storePattern (intro, parts[1], p);
            check (songS.isMine (intro, "Bass") && songS.arrangement.sections[(size_t) intro].modeFor ("Bass") == "on", "drawing there brings the bass in");
            ++songS.partsSeed;                    // NEW IDEA
            check (songS.patternAt (intro, parts[1], ss::generalMidiDrums()).notes.front().velocity == 77, "NEW IDEA leaves your part alone");
            songS.form.description = "warm modern worship 72 BPM in E major";
            check (songS.patternAt (intro, parts[1], ss::generalMidiDrums()).notes.front().note == 52, "a new key moves your notes with it (D to E)");
            const auto saved = songS.toXml();
            ss::SongSession reread;
            reread.fromXml (*saved);
            check (reread.isMine (intro, "Bass") && reread.patterns == songS.patterns, "your parts are saved with the song");
            songS.forgetPattern (intro, "Bass");
            check (! songS.isMine (intro, "Bass"), "RESET: back to the suggestion");
        }
        const int lastChorus = ss::sectionsUsing (songS.arrangement, "Lead", "Chorus").back();
        auto lead = songS.patternAt (lastChorus, parts[3], ss::generalMidiDrums());
        lead.notes = { { 0, 1, 74, 88 } };
        songS.storePattern (lastChorus, parts[3], lead);
        const auto ownName = songS.makeDifferent (lastChorus, parts[3], ss::generalMidiDrums());
        check (songS.patterns.find ("Lead", ownName) != nullptr && songS.patterns.find ("Lead", ownName)->notes.size() == 1,
               "made different, the section starts with a copy of your notes (" + ownName + ")");
    }

    void testPatternEditor()
    {
        section ("The piano roll's editing");
        using ss::PatternNote;
        ss::Pattern p;
        p.bars = 2;
        p.notes = { { 0, 1, 60, 100 }, { 2, 1, 64, 100 } };
        ss::PatternEditor ed;
        ed.load (p, 2);
        ed.snap = 0.25;
        ed.lastLength = 0.5;
        const int i = ed.addNote (1.37, 67);
        check (std::abs (ed.notes()[(size_t) i].n.start - 1.25) < 1e-9 && std::abs (ed.notes()[(size_t) i].n.length - 0.5) < 1e-9 && ed.numSelected() == 1,
               "a click adds a note at the snap before it, as long as the last one");
        check (ed.noteAt (1.4, 67) == i && ed.noteAt (1.9, 67) < 0 && ed.nearEnd (i, 1.72, 0.1), "finding a note under the mouse, and its end");
        ed.beginDrag();
        ed.dragMove (1.0, 2);
        check (ed.endDrag() && ed.pattern().notes.back().note == 69, "dragging moves it (and one undo puts it back)");
        ed.undo();
        check (ed.notes()[(size_t) i].n.note == 67 && std::abs (ed.notes()[(size_t) i].n.start - 1.25) < 1e-9, "undo");
        ed.redo();
        check (ed.notes()[(size_t) i].n.note == 69, "redo");
        ed.select (i, false);
        ed.beginDrag();
        ed.dragResize (1.5);
        ed.endDrag();
        check (std::abs (ed.notes()[(size_t) i].n.length - 2.0) < 1e-9 && std::abs (ed.lastLength - 2.0) < 1e-9, "dragging its end stretches it (and new notes follow)");
        ed.dragMove (100.0, 100);
        ed.endDrag();
        check (ed.notes()[(size_t) i].n.start + 1e-9 < 8.0 && ed.notes()[(size_t) i].n.note <= 127, "a note can't be dragged out of the section");
        ed.undo();

        {
            // (1.25.0) Ctrl / Alt + drag: a copy where you let go, the notes left where they were; one UNDO takes it back
            ss::PatternEditor cp;
            ss::Pattern two;
            two.bars = 2;
            two.notes = { { 0, 1, 60, 100 }, { 0, 1, 64, 100 }, { 0, 1, 67, 100 }, { 2, 1, 50, 90 } };
            cp.load (two, 2);
            cp.selectBox (0.0, 1.0, 59, 68, false);                    // the chord
            cp.beginDrag();
            cp.setDragCopy (true);
            cp.dragMove (4.0, 0);                                       // to bar 2
            check (cp.dragCopies() && cp.notes().size() == 7, "Ctrl + drag: the chord and a copy while dragging");
            cp.setDragCopy (false);                                     // Ctrl let go: a plain move
            check (cp.notes().size() == 4 && std::abs (cp.notes()[0].n.start - 4.0) < 1e-9, "Ctrl let go while dragging: back to a move");
            cp.setDragCopy (true);
            check (cp.endDrag(), "Ctrl pressed again and let go of the mouse: a change");
            int bar1 = 0, bar2 = 0;
            for (auto& n : cp.notes())
            {
                if (n.n.note >= 60 && std::abs (n.n.start) < 1e-9 && ! n.selected) ++bar1;
                if (n.n.note >= 60 && std::abs (n.n.start - 4.0) < 1e-9 && n.selected) ++bar2;
            }
            check (cp.notes().size() == 7 && bar1 == 3 && bar2 == 3, "the chord stays in bar 1, and the copy (selected) is in bar 2");
            cp.undo();
            check (cp.pattern() == two, "one UNDO takes the copy away");
            cp.selectBox (0.0, 1.0, 59, 68, false);
            cp.beginDrag();
            cp.setDragCopy (true);
            cp.dragMove (0.0, 0);
            check (! cp.endDrag() && cp.pattern() == two, "Ctrl + drag let go where it started: no copy on top of itself");
        }

        ed.selectBox (0.0, 3.0, 59, 65, false);
        check (ed.numSelected() == 2, "a box selects the notes inside it");
        const auto clip = ed.copySelected();
        ed.paste (clip, 4.5);                    // into bar 2
        bool bar2 = false;
        for (auto& e : ed.notes()) if (e.selected && std::abs (e.n.start - 4.0) < 1e-9 && e.n.note == 60) bar2 = true;
        check (ed.notes().size() == 5 && ed.numSelected() == 2 && bar2, "Ctrl+V pastes them into the bar under the mouse, keeping their places in the bar");
        ed.selectNone();
        ed.select (0, false);
        ed.duplicateSelected();
        check (ed.notes().size() == 6 && std::abs (ed.notes().back().n.start - 1.0) < 1e-9, "Ctrl+D: a copy right after it");
        ed.transposeSelected (12);
        check (ed.notes().back().n.note == 72, "the arrow keys move selected notes up and down");
        ed.selectAll();
        ed.beginDrag();
        ed.dragVelocity (0, 60);                 // all at 100: down 40 together
        ed.endDrag();
        bool all60 = true;
        for (auto& e : ed.notes()) all60 = all60 && e.n.velocity == 60;
        ed.select (1, false);
        ed.beginDrag();
        ed.dragVelocity (1, 90);
        ed.endDrag();
        ed.selectAll();
        ed.beginDrag();
        ed.dragVelocity (0, 70);                 // up 10: the one at 90 goes to 100, the rest to 70
        ed.endDrag();
        int at70 = 0, at100 = 0;
        for (auto& e : ed.notes()) { if (e.n.velocity == 70) ++at70; if (e.n.velocity == 100) ++at100; }
        check (all60 && at100 == 1 && at70 == (int) ed.notes().size() - 1,
               "velocity: dragging one selected note's stem moves them all up or down together, keeping their differences");
        ed.eraseSelected();
        check (ed.notes().empty() && ed.canUndo(), "Delete removes them");
        ed.undo();
        check (ed.notes().size() == 6, "and undo brings them back");
        ed.clear();
        check (ed.notes().empty(), "an empty grid");

        // a section made longer: the pattern repeats into it
        ss::Pattern one;
        one.bars = 1;
        one.notes = { { 0, 1, 60, 90 } };
        ed.load (one, 1);
        ed.setVisibleBars (4);
        check (ed.bars() == 4 && ed.notes().size() == 4, "a section made longer repeats your pattern into the new bars");
        // notes past a shorter section are kept, not shown or selected
        ss::Pattern longP;
        longP.bars = 4;
        longP.notes = { { 0, 1, 60, 90 }, { 12, 1, 62, 90 } };
        ed.load (longP, 2);
        ed.selectAll();
        check (ed.numSelected() == 1 && ed.pattern().notes.size() == 2, "in a shorter section the notes after its end are kept");

        // what the roll plays: the notes on the screen, with the band or alone
        const auto plan = ss::planParts (ss::readBrief ("pop 120 BPM in C major"));
        std::vector<ss::ArrangementPart> parts { { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false },
                                                 { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false } };
        const auto a = ss::makeArrangement (plan, parts, {}, ss::SongShape::full);
        const std::vector<PatternNote> screen { { 0, 1, 40, 99 } };
        const int chorus = ss::sectionsUsing (a, "Bass", "Chorus").front();
        const auto sec = ss::sketchOfSection (plan, a, chorus, parts, nullptr, &screen, "Bass");
        int bassNotes = 0, keysNotes = 0;
        for (auto& n : sec.notes) (n.part == 0 ? bassNotes : keysNotes)++;
        check (sec.loop && bassNotes == 1 && keysNotes > 0 && std::abs (sec.lengthBeats - a.sections[(size_t) chorus].bars * 4.0) < 1e-9,
               "the piano roll plays the section looped: your notes, and the band");

        // light enough for a DAW: 30 seconds of five parts take a small part of 30 seconds to make (here it's about 5%)
        {
            const auto trap = ss::planParts (ss::readBrief ("trap 140 BPM in A minor"));
            std::vector<ss::ArrangementPart> five { { "Drums", "Drums", ss::PartType::drums, ss::Kind::drums, false },
                                                    { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false },
                                                    { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false },
                                                    { "Pad", "Pad", ss::PartType::pad, ss::Kind::pad, false },
                                                    { "Lead", "Lead", ss::PartType::hook, ss::Kind::lead, false } };
            ss::SketchPlayer sp;
            sp.prepare (48000.0);
            sp.setSong (std::make_shared<const ss::SketchSong> (ss::sketchOfParts (trap, five)));
            sp.play();
            juce::AudioBuffer<float> b (2, 512);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const int blocks = (int) (48000.0 * 30.0 / 512.0);
            for (int k = 0; k < blocks; ++k) sp.process (b, {});
            const double share = (juce::Time::getMillisecondCounterHiRes() - t0) / 30000.0;
            check (share < 0.25, "the sketch sounds are light: 30 s of five parts took " + juce::String (share * 100.0, 1) + "% of 30 s");
        }

        // a note placed is heard straight away, playing or not
        ss::SketchPlayer player;
        player.prepare (48000.0);
        juce::AudioBuffer<float> buf (2, 480);
        player.preview (60, 100, ss::PartType::hook, ss::Kind::lead);
        float peak = 0.0f;
        for (int k = 0; k < 20; ++k) { player.process (buf, {}); peak = juce::jmax (peak, buf.getMagnitude (0, 480)); }
        check (! player.isPlaying() && peak > 0.02f, "a note you place sounds straight away (" + juce::String (peak, 3) + ")");
    }

    void testFollowChord()
    {
        section ("Your notes follow a chord you change");
        using ss::PatternNote;
        auto chord = [] (const char* name) { return *ss::chordFromName (name); };
        auto pitches = [] (const std::vector<PatternNote>& v, double from, double to)
        {
            std::vector<int> out;
            for (auto& n : v) if (n.start >= from && n.start < to) out.push_back (n.note);
            std::sort (out.begin(), out.end());
            return out;
        };
        const int aMinor = 21;
        // the owner's Am9 bar: A3 C4 G4 (root, 3rd, 7th) and an E5 (5th); bar 2 stays as it was
        std::vector<PatternNote> v { { 0.0, 1.0, 57, 90 }, { 0.0, 1.0, 60, 90 }, { 0.0, 1.0, 67, 90 }, { 1.0, 0.5, 76, 90 }, { 4.0, 1.0, 57, 90 } };
        const auto dm9 = ss::followChord (v, 0.0, 4.0, chord ("Am9"), chord ("Dm9"), aMinor);
        check (pitches (dm9, 0.0, 4.0) == std::vector<int> ({ 62, 65, 72, 81 }) && pitches (dm9, 4.0, 8.0) == std::vector<int> ({ 57 }),
               "Am9 to Dm9: A3 C4 G4 E5 become D4 F4 C5 A5 (root, 3rd, 7th, 5th, each the nearest), the next bar untouched");
        const auto f = ss::followChord (v, 0.0, 4.0, chord ("Am9"), chord ("F"), aMinor);
        bool allF = true;
        for (int n : pitches (f, 0.0, 4.0)) allF = allF && (n % 12 == 5 || n % 12 == 9 || n % 12 == 0);
        check (allF && ! pitches (f, 0.0, 4.0).empty(), "Am9 to F (no 7th): every note lands on F, A or C");
        // a note in between (B, not in Am) moves with the root and stays in the key
        const auto passing = ss::followChord ({ { 0.0, 0.5, 59, 90 } }, 0.0, 4.0, chord ("Am"), chord ("Dm"), aMinor);
        check (passing.size() == 1 && passing[0].note == 64, "a passing B over Am becomes an E over Dm (moved with the root, in the key)");
        // a sus chord: its 4th takes the 3rd's place
        const auto sus = ss::followChord ({ { 0.0, 1.0, 62, 90 } }, 0.0, 4.0, chord ("Asus4"), chord ("Am"), aMinor);
        check (sus.size() == 1 && sus[0].note == 60, "Asus4 to Am: the sus D goes to the 3rd, C");

        // the piano roll: one step for UNDO, and only the bars whose chord changed
        ss::Pattern p;
        p.bars = 2;
        p.key = aMinor;
        p.notes = v;
        ss::PatternEditor ed;
        ed.load (p, 2);
        const bool moved = ed.followChords ({ chord ("Am9"), chord ("Am9") }, { chord ("Dm9"), chord ("Am9") }, aMinor);
        const auto after = ed.pattern().notes;
        ed.undo();
        check (moved && pitches (after, 0.0, 4.0) == std::vector<int> ({ 62, 65, 72, 81 }) && pitches (after, 4.0, 8.0) == std::vector<int> ({ 57 })
                   && ed.pattern().notes == p.notes && ! ed.followChords ({ chord ("Am9") }, { chord ("Am9") }, aMinor),
               "the piano roll: the changed bar follows, one UNDO takes it back, an unchanged chord moves nothing");
        p.drums = true;
        ed.load (p, 2);
        check (! ed.followChords ({ chord ("Am9") }, { chord ("Dm9") }, aMinor), "the drums never move with the chords");

        // a chord put in from the strip, in a bar where the part plays nothing (the owner's G, F and C bars)
        std::vector<ss::Chord> beats;
        for (auto* c : { "Am", "Am", "Am", "Am", "G", "G", "G", "G" }) beats.push_back (chord (c));
        const std::vector<PatternNote> keys { { 0.0, 6.0, 57, 80 }, { 0.0, 6.0, 72, 80 }, { 0.0, 6.0, 76, 80 } };   // A3 C5 E5, held into bar 2
        const auto put = ss::placeChord (keys, 4.0, 4.0, chord ("G"), false, { 0, 4, 7 }, 62, beats, aMinor, 0);
        bool trimmed = true;
        for (auto& n : put) if (n.start < 1.0) trimmed = trimmed && std::abs (n.length - 4.0) < 1e-6;
        check (pitches (put, 4.0, 8.0) == std::vector<int> ({ 55, 71, 74 }) && trimmed,
               "a G put in on bar 2 of a part that played A3 C5 E5: G3 B4 D5 (its voicing moved to G), and the Am stops there");
        const auto fresh = ss::placeChord ({}, 2.0, 2.0, chord ("G"), false, { 0, 4, 7 }, 62, beats, aMinor, 0);
        const auto single = ss::placeChord ({}, 2.0, 2.0, chord ("G"), true, { 0, 4, 7 }, 40, beats, aMinor, 0);
        check (pitches (fresh, 0.0, 8.0) == std::vector<int> ({ 55, 59, 62 }) && fresh.front().start == 2.0 && std::abs (fresh.front().length - 2.0) < 1e-6
                   && pitches (single, 0.0, 8.0) == std::vector<int> ({ 43 }),
               "an empty part: a G chord stacked at or below the part's middle (G3 B3 D4), or one note (G2 for a bass)");
        check (ss::playsChords ({}) && ss::playsChords (keys) && ! ss::playsChords ({ { 0.0, 1.0, 40, 90 }, { 1.0, 1.0, 43, 90 } })
                   && ! ss::playsChords ({ { 0.0, 1.0, 38, 90 }, { 0.0, 1.0, 50, 90 }, { 2.0, 1.0, 45, 90 } }),
               "the strip puts in what the part plays: chords for chords (and an empty part), one note for a bass line (octaves too)");

        // the owner's intro: Keys A4 C5 D5 on Am, then G, F and Dm9 picked on bars 2, 3 and 4; Am picked again on bar 1
        {
            std::vector<ss::Chord> byBar;
            for (auto* c : { "Am", "G", "F", "Dm9" }) for (int k = 0; k < 4; ++k) byBar.push_back (chord (c));
            std::vector<PatternNote> intro { { 0.0, 4.0, 69, 90 }, { 0.0, 4.0, 72, 90 }, { 0.0, 4.0, 74, 90 } };
            auto pcsAt = [] (const std::vector<PatternNote>& v, double beat)
            {
                std::vector<int> out;
                for (auto& n : v) if (std::abs (n.start - beat) < 1e-6) out.push_back (n.note % 12);
                std::sort (out.begin(), out.end());
                out.erase (std::unique (out.begin(), out.end()), out.end());
                return out;
            };
            intro = ss::placeChord (intro, 4.0, 4.0, chord ("G"), false, { 0, 4, 7 }, 70, byBar, aMinor, 0);
            intro = ss::placeChord (intro, 8.0, 4.0, chord ("F"), false, { 0, 4, 7 }, 70, byBar, aMinor, 0);
            intro = ss::placeChord (intro, 12.0, 4.0, chord ("Dm9"), false, { 0, 3, 7 }, 70, byBar, aMinor, 0);
            const auto g = pcsAt (intro, 4.0), f = pcsAt (intro, 8.0), d = pcsAt (intro, 12.0);
            intro = ss::fitToChord (intro, 0.0, chord ("Am"));
            check (g == std::vector<int> ({ 2, 7, 11 }) && f == std::vector<int> ({ 0, 5, 9 }) && pcsAt (intro, 0.0) == std::vector<int> ({ 0, 4, 9 })
                       && d.size() == 3 && std::find (d.begin(), d.end(), 2) != d.end() && std::find (d.begin(), d.end(), 5) != d.end(),
                   "the owner's intro: G is G B D, F is F A C, Dm9 has its D and F, and Am picked again makes A C D into A C E");
            check (ss::voiceAs ({ 60, 64, 67 }, chord ("G")) == std::vector<int> ({ 59, 62, 67 }),
                   "a C chord made into G moves each note to the nearest G note: C E G becomes B D G");
        }

        // the strip puts a chord in the keys you can see, in their middle; what started on that beat makes way
        {
            const auto f = ss::chordInRange (chord ("F"), { 0, 4, 7 }, false, 57, 77);    // A3..F5 in view
            const auto one = ss::chordInRange (chord ("F"), { 0, 4, 7 }, true, 57, 77);
            const auto high = ss::chordInRange (chord ("G"), { 0, 4, 7 }, false, 72, 96);
            check (f == std::vector<int> ({ 65, 69, 72 }) && one == std::vector<int> ({ 65 }) && high == std::vector<int> ({ 79, 83, 86 }),
                   "F with A3..F5 in view: F4 A4 C5 (one note: F4); G with C5..C7 in view: G5 B5 D6");
            const std::vector<PatternNote> had { { 0.0, 8.0, 50, 90 }, { 4.0, 2.0, 57, 70 }, { 4.0, 2.0, 65, 70 }, { 6.0, 1.0, 60, 90 } };
            const auto put = ss::putChord (had, 4.0, 2.0, f, 70);
            check (pitches (put, 4.0, 4.5) == std::vector<int> ({ 65, 69, 72 }) && put.front().length == 4.0 && pitches (put, 6.0, 7.0) == std::vector<int> ({ 60 }),
                   "the owner's F: the A3 and F4 on that beat make way for F4 A4 C5; a note held into it stops there; the next note stays");
        }

        // ... in the octave you've been using: the owner's verse, Am G F C Am F, then C again on bar 7
        {
            std::vector<PatternNote> verse;
            const std::vector<std::vector<int>> bars { { 57, 60, 64 }, { 55, 59, 62 }, { 53, 57, 60 }, { 48, 52, 55 }, { 57, 60, 64 }, { 53, 57, 60 } };
            for (size_t b = 0; b < bars.size(); ++b) for (int p : bars[b]) verse.push_back ({ b * 4.0, 2.0, p, 90 });
            const int c = ss::rootNear (verse, 24.0, 0, 45, 72);               // C3 up to C5 in view
            const int dm = ss::rootNear (verse, 24.0, 2, 45, 72);              // a D: near the F before it (F3)
            const int scrolled = ss::rootNear (verse, 24.0, 0, 72, 96);        // scrolled up past them all: the view's middle
            check (c == 48 && dm == 50 && scrolled == -1,
                   "C again after Am G F C Am F: C3, where the first C went; Dm: D3, next to the F before it; scrolled away: the middle of the view");
        }

        // chords pasted get their names on the strip; a paste at the playhead
        {
            auto name = [] (std::vector<int> p) { const auto c = ss::chordFromNotes (p, 0); return c.has_value() ? c->name : juce::String ("-"); };
            check (name ({ 48, 52, 55 }) == "C" && name ({ 52, 55, 60 }) == "C" && name ({ 55, 59, 62, 65 }) == "G7" && name ({ 57, 60, 64, 67, 71 }) == "Am9"
                       && name ({ 53, 57, 60 }) == "F" && name ({ 60, 67 }) == "-" && name ({ 55, 59, 62 }) == "G"
                       && name ({ 48, 52, 55, 77 }) == "C" && name ({ 48, 52, 55, 66, 74 }) == "Cadd9",
                   "the chord notes make: C E G and E G C are C; G B D F is G7; A C E G B is Am9; C E G with a stray note or two: still C; two notes, none");
            ss::Pattern p2;
            p2.bars = 4;
            p2.notes = { { 0.0, 4.0, 55, 90 }, { 0.0, 4.0, 59, 90 }, { 0.0, 4.0, 62, 90 } };
            ss::PatternEditor e2;
            e2.load (p2, 4);
            e2.selectAll();
            const auto clip = e2.copySelected();
            const double end = e2.pasteAt (clip, 6.0);
            check (std::abs (end - 10.0) < 1e-9 && pitches (e2.pattern().notes, 6.0, 6.5) == std::vector<int> ({ 55, 59, 62 }),
                   "a paste at the playhead (beat 3 of bar 2): the chord starts there, and the playhead moves to its end");
        }

        // a chord from beat 3 of a bar, remembered with the song
        const auto plan = ss::planParts (ss::readBrief ("pop 120 BPM in A minor"));
        ss::Arrangement a;
        ss::ArrangementSection sec;
        sec.name = "Verse";
        sec.bars = 2;
        sec.chords = juce::StringArray { "Am", "F" };
        a.sections = { sec, sec };
        ss::setBeatChord (a, plan, 0, 2, "G");
        const auto byBeat = ss::chordsByBeat (plan, a.sections[0]);
        const auto back = ss::Arrangement::fromXml (*a.toXml());
        ss::setSectionBars (a, 1, 1);
        check (byBeat.size() == 8 && byBeat[1].name == "Am" && byBeat[2].name == "G" && byBeat[3].name == "G" && byBeat[4].name == "F"
                   && a.sections[0].beatChords.count (2) == 1 && back.sections[1].beatChords.count (2) == 1 && ss::hasOwnChords (a, 0)
                   && a.sections[1].beatChords.count (2) == 1,
               "a G from beat 3 of bar 1 (every verse), to the bar's end; saved with the song");
        {
            // "Copy these chords to...": the verse's chords (and its mid-bar G) to every chorus; a 4-bar chorus repeats them
            auto b = a;
            ss::ArrangementSection chorus;
            chorus.name = "Chorus";
            chorus.bars = 4;
            b.sections.push_back (chorus);
            b.sections.push_back (chorus);
            const bool copied = ss::copySectionChords (b, plan, 0, "Chorus");
            const auto cb = ss::chordsByBeat (plan, b.sections[3]);
            check (copied && b.sections[2].chords == juce::StringArray ({ "Am", "F", "Am", "F" }) && b.sections[3].chords == b.sections[2].chords
                       && cb[2].name == "G" && cb[10].name == "G" && cb[12].name == "F" && ! ss::copySectionChords (b, plan, 0, "Verse")
                       && ! ss::copySectionChords (b, plan, 0, "Bridge"),
                   "Copy these chords to...: the verse's Am F (G on beat 3) in every chorus, repeated over its 4 bars");
        }
        {
            // (1.27.0) a chord between beats: an E from the "and" of beat 1 (the 3rd 16th), to the next change (the G)
            auto c = a;
            ss::setStepChord (c, plan, 0, 2, "E");
            ss::setStepChord (c, plan, 0, 12, "Dm");                     // (on a beat: the beat's chord)
            const auto steps = ss::chordsByStep (plan, c.sections[0]);
            const auto beats = ss::chordsByBeat (plan, c.sections[0]);
            const auto saved = ss::Arrangement::fromXml (*c.toXml());
            auto d = c;
            ss::ArrangementSection chorus;
            chorus.name = "Chorus";
            chorus.bars = 4;
            d.sections.push_back (chorus);
            const bool copied = ss::copySectionChords (d, plan, 0, "Chorus");
            const auto copiedSteps = ss::chordsByStep (plan, d.sections[2]);
            auto e = c;
            ss::clearSectionChords (e, 0);
            check (steps.size() == 32 && steps[0].name == "Am" && steps[1].name == "Am" && steps[2].name == "E" && steps[7].name == "E"
                       && steps[8].name == "G" && steps[12].name == "Dm" && steps[16].name == "F" && beats[0].name == "Am" && beats[1].name == "E"
                       && c.sections[0].stepChords.count (2) == 1 && c.sections[1].stepChords.count (2) == 1 && c.sections[0].beatChords.count (3) == 1
                       && saved.sections[0].stepChords == c.sections[0].stepChords && copied && copiedSteps[2].name == "E" && copiedSteps[18].name == "F" && copiedSteps[34].name == "E"
                       && ! e.sections[0].midBarChords() && ss::hasOwnChords (c, 0),
                   "a chord between beats (an E on the 'and' of beat 1): to the next change, saved, copied, cleared");
        }
        ss::setBeatChord (a, plan, 0, 2, {});
        ss::setBeatChord (a, plan, 0, 6, "C");
        ss::setSectionBars (a, 0, 1);
        check (a.sections[0].beatChords.empty() && ss::chordsByBeat (plan, a.sections[0])[2].name == "Am",
               "taken away again; and a chord past a section's new end goes with the bars");
    }

    // The harmony audit: every style, in a major and a minor key, with Song Savant's chords and with chords you pick
    // (in the key and out of it): the chords and pads play only the chord's notes, the bass starts each chord on one of
    // its notes (and mostly the root), the melody stays in the key or on the chord, and what PLAY plays is what's dragged.
    void testHarmonyAudit()
    {
        section ("Harmony audit: the notes fit the chords");
        const std::vector<ss::ArrangementPart> parts { { "Drums", "Drums", ss::PartType::drums, ss::Kind::drums, false },
                                                       { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false },
                                                       { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false },
                                                       { "Pad", "Pad", ss::PartType::pad, ss::Kind::pad, false },
                                                       { "Lead", "Lead", ss::PartType::hook, ss::Kind::lead, false } };
        const auto gm = ss::generalMidiDrums();
        auto inKey = [] (int note, int key)
        {
            static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 };
            const int d = ((note - key % 12) % 12 + 12) % 12;
            for (int i = 0; i < 7; ++i) if ((key >= 12 ? minor[i] : major[i]) == d) return true;
            return false;
        };
        int walkUps = 0, chordNotes = 0, chordWrong = 0, bassStarts = 0, bassWrong = 0, bassRoot = 0, leadNotes = 0, leadOut = 0, songs = 0, playMismatch = 0;
        juce::StringArray examples;
        std::map<juce::String, int> kinds;
        auto note = [&examples, &kinds] (const juce::String& what)
        {
            const auto kind = what.upToFirstOccurrenceOf (":", false, false);
            if (kinds[kind]++ < 8 && juce::SystemStats::getEnvironmentVariable ("SS_AUDIT_SHOW", {}).isNotEmpty()) examples.add (what);
            else if (examples.size() < 12 && juce::SystemStats::getEnvironmentVariable ("SS_AUDIT_SHOW", {}).isEmpty()) examples.add (what);
        };
        int g = 0;
        for (int genre = 0; genre < ss::numGenres; ++genre)
            for (auto* st : ss::stylesFor ((ss::Genre) genre))
                for (int pass = 0; pass < 3; ++pass)
                {
                    ++g;
                    ss::SongBrief brief;
                    brief.genre = (ss::Genre) genre;
                    brief.styleId = st->id;
                    brief.key = pass == 0 ? (g * 5) % 12 : 12 + (g * 7) % 12;     // a major key, a minor key
                    const auto plan = ss::planParts (brief, {}, (juce::uint32) (g + 1));
                    auto arr = ss::makeArrangement (plan, parts, {}, ss::SongShape::full);
                    if (pass == 2)
                    {
                        // chords you pick: one from the key, one from outside it (a bVII, a major II), one with a 7th
                        const int tonic = plan.tonic();
                        const bool flats = ss::keyUsesFlats (plan.key);
                        ss::setSectionChord (arr, plan, 0, 0, ss::pitchName ((tonic + 10) % 12, flats));
                        if (arr.sections.size() > 1) ss::setSectionChord (arr, plan, 1, 1, ss::pitchName ((tonic + 2) % 12, flats));
                        if (arr.sections.size() > 2) ss::setSectionChord (arr, plan, 2, 0, ss::pitchName ((tonic + 5) % 12, flats) + "maj7");
                        if (arr.sections.size() > 2 && juce::SystemStats::getEnvironmentVariable ("SS_AUDIT_NOMID", {}).isEmpty()) ss::setBeatChord (arr, plan, 2, 2, ss::pitchName ((tonic + 7) % 12, flats) + "7");
                    }
                    ++songs;
                    double offset = 0.0;
                    for (int si = 0; si < (int) arr.sections.size(); ++si)
                    {
                        const auto& sec = arr.sections[(size_t) si];
                        const auto byBeat = ss::chordsByBeat (plan, sec);
                        auto chordAt = [&byBeat] (double beat) { return byBeat[(size_t) juce::jlimit (0, (int) byBeat.size() - 1, (int) std::floor (beat + 1.0e-6))]; };
                        for (auto& part : parts)
                        {
                            if (part.type == ss::PartType::drums) continue;
                            const auto notes = ss::sectionNotes (plan, arr, si, part, gm, nullptr);
                            for (auto& n : notes)
                            {
                                if (n.start >= sec.bars * 4.0 - 1.0e-6) continue;
                                const auto c = chordAt (n.start);
                                const auto pcs = c.pitchClasses();
                                const bool tone = std::find (pcs.begin(), pcs.end(), n.note % 12) != pcs.end();
                                const auto where = st->id + " " + ss::keyName (plan.key) + " " + sec.name + " beat " + juce::String (n.start, 2) + " over " + c.name;
                                if (part.type == ss::PartType::chords || part.type == ss::PartType::pad)
                                {
                                    ++chordNotes;
                                    // (a gospel walk-up: on the last 8th of a bar, the next chord a half step lower)
                                    const double inBar = n.start - std::floor (n.start / 4.0 + 1.0e-9) * 4.0;
                                    const auto next = chordAt (std::floor (n.start / 4.0 + 1.0e-9) * 4.0 + 4.0);
                                    const auto nextPcs = next.pitchClasses();
                                    const bool walkUp = inBar >= 3.4 && std::find (nextPcs.begin(), nextPcs.end(), (n.note + 1) % 12) != nextPcs.end();
                                    if (walkUp) ++walkUps;
                                    else if (! tone) { ++chordWrong; note (part.role + ": " + ss::pitchName (n.note % 12, false) + " in " + where); }
                                }
                                else if (part.type == ss::PartType::bass)
                                {
                                    // a chord's first beat (a bar, or a chord you put in mid-bar): the bass is on its notes
                                    const int b = juce::roundToInt (n.start);
                                    const bool changeHere = std::abs (n.start - b) < 1.0e-6 && (b % 4 == 0 || sec.beatChords.count (b) > 0);
                                    if (! changeHere) continue;
                                    ++bassStarts;
                                    if (n.note % 12 == c.root % 12) ++bassRoot;
                                    if (! tone) { ++bassWrong; note ("Bass: " + ss::pitchName (n.note % 12, false) + " in " + where); }
                                }
                                else if (part.type == ss::PartType::hook)
                                {
                                    ++leadNotes;
                                    if (! tone && ! inKey (n.note, plan.key)) { ++leadOut; note ("Lead: " + ss::pitchName (n.note % 12, false) + " in " + where); }
                                }
                            }
                        }
                        offset += sec.bars * 4.0;
                    }
                    // PLAY plays what's dragged: the same notes, part by part (not the drums: their sounds differ by kit)
                    const auto sketch = ss::sketchOfSong (plan, arr, parts);
                    const auto dragged = ss::arrangeParts (plan, arr, parts, gm);
                    for (size_t pi = 0; pi < parts.size() && pi < dragged.size(); ++pi)
                    {
                        if (parts[pi].type == ss::PartType::drums) continue;
                        std::multiset<std::pair<long, int>> a, b;
                        for (auto& n : sketch.notes) if (n.part == (int) pi) a.insert ({ std::lround (n.start * 480.0), n.note });
                        for (auto* ev : dragged[pi].notes) if (ev->message.isNoteOn()) b.insert ({ std::lround (ev->message.getTimeStamp()), ev->message.getNoteNumber() });
                        if (a != b) { ++playMismatch; note ("PLAY vs drag differ: " + parts[pi].role + " in " + st->id + " " + ss::keyName (plan.key)); }
                    }
                }
        std::cout << "  audit: " << songs << " songs; chords and pads " << chordWrong << " of " << chordNotes << " notes off the chord; bass "
                  << bassWrong << " of " << bassStarts << " chord starts off the chord (" << (100 * bassRoot / juce::jmax (1, bassStarts)) << "% on the root); lead "
                  << leadOut << " of " << leadNotes << " out of key and off the chord; PLAY vs drag " << playMismatch << "; gospel walk-ups " << walkUps << "\n";
        for (auto& e : examples) std::cout << "    " << e << "\n";
        check (chordWrong == 0, "every chord and pad note is a note of the chord sounding (" + juce::String (chordWrong) + " of " + juce::String (chordNotes) + " off)");
        check (bassWrong == 0, "the bass starts every chord on one of its notes (" + juce::String (bassWrong) + " of " + juce::String (bassStarts) + " off)");
        check (leadOut == 0, "the melody stays in the key or on the chord (" + juce::String (leadOut) + " of " + juce::String (leadNotes) + " out)");
        check (playMismatch == 0, "what PLAY plays is what's dragged into the DAW, note for note");
        // every chord in the menus spells the right notes (C as the root)
        const std::vector<std::pair<const char*, std::vector<int>>> spelled {
            { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "7", { 0, 4, 7, 10 } }, { "maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } },
            { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } }, { "dim", { 0, 3, 6 } }, { "aug", { 0, 4, 8 } }, { "6", { 0, 4, 7, 9 } },
            { "9", { 0, 2, 4, 7, 10 } }, { "m9", { 0, 2, 3, 7, 10 } }, { "maj9", { 0, 2, 4, 7, 11 } }, { "add9", { 0, 2, 4, 7 } },
            { "m6", { 0, 3, 7, 9 } }, { "6/9", { 0, 2, 4, 7, 9 } }, { "madd9", { 0, 2, 3, 7 } }, { "m7b5", { 0, 3, 6, 10 } }, { "dim7", { 0, 3, 6, 9 } },
            { "7sus4", { 0, 5, 7, 10 } }, { "9sus4", { 0, 2, 5, 7, 10 } }, { "7b9", { 0, 1, 4, 7, 10 } }, { "7#9", { 0, 3, 4, 7, 10 } },
            { "11", { 0, 2, 4, 5, 7, 10 } }, { "m11", { 0, 2, 3, 5, 7, 10 } }, { "13", { 0, 2, 4, 7, 9, 10 } }, { "m13", { 0, 2, 3, 7, 9, 10 } },
            { "maj13", { 0, 2, 4, 7, 9, 11 } }, { "5", { 0, 7 } } };
        juce::StringArray wrongNames;
        for (int root = 0; root < 12; ++root)
            for (auto& [suffix, want] : spelled)
                for (bool flats : { false, true })
                {
                    const auto name = ss::pitchName (root, flats) + suffix;
                    const auto c = ss::chordFromName (name);
                    std::vector<int> got;
                    if (c.has_value()) for (auto pc : c->pitchClasses()) got.push_back (((pc - root) % 12 + 12) % 12);
                    std::sort (got.begin(), got.end());
                    if (! c.has_value() || got != want || c->name != name) wrongNames.add (name);
                }
        check (wrongNames.isEmpty(), "every chord in the menus (12 roots, 33 kinds, sharps and flats) spells its notes and keeps its name"
                                     + (wrongNames.isEmpty() ? juce::String() : ": " + wrongNames.joinIntoString (", ")));
    }

    void testStretchStart()
    {
        section ("A note stretched from its start");
        ss::Pattern p;
        p.bars = 2;
        p.notes = { { 1.0, 2.0, 60, 100 }, { 4.0, 1.0, 64, 100 } };
        ss::PatternEditor ed;
        ed.load (p, 2);
        ed.select (0, false);
        const bool onStart = ed.nearStart (0, 1.05, 0.1) && ! ed.nearStart (0, 2.0, 0.1) && ed.nearEnd (0, 2.95, 0.1);
        ed.beginDrag();
        ed.dragResizeStart (-0.5);
        const auto earlier = ed.notes()[0].n;
        ed.dragResizeStart (5.0);                            // (past its end: it keeps the shortest length)
        const auto latest = ed.notes()[0].n;
        ed.dragResizeStart (-3.0);                           // (before the section: from its start)
        const auto first = ed.notes()[0].n;
        const bool changed = ed.endDrag();
        ed.undo();
        check (onStart && std::abs (earlier.start - 0.5) < 1e-9 && std::abs (earlier.length - 2.5) < 1e-9
                   && std::abs (latest.start + latest.length - 3.0) < 1e-9 && latest.length < 0.1
                   && std::abs (first.start) < 1e-9 && std::abs (first.length - 3.0) < 1e-9 && changed && std::abs (ed.notes()[0].n.start - 1.0) < 1e-9,
               "a note's left end stretches its start (earlier or later, its end staying put), one UNDO");
    }

    void testNaturalize()
    {
        section ("NATURALIZE: how hard each note plays");
        ss::Pattern p;
        p.bars = 2;
        for (int i = 0; i < 32; ++i) p.notes.push_back ({ i * 0.25, 0.2, 36, 100 });   // 16ths, all at 100
        ss::PatternEditor ed;
        ed.load (p, 2);
        ed.naturalize (1);
        int downbeat = 0, beat = 0, sixteenth = 0, nDown = 0, nBeat = 0, nSix = 0;
        std::set<int> values;
        for (auto& e : ed.notes())
        {
            values.insert (e.n.velocity);
            const double inBar = std::fmod (e.n.start, 4.0);
            if (inBar < 0.01) { downbeat += e.n.velocity; ++nDown; }
            else if (std::abs (inBar - std::round (inBar)) < 0.01) { beat += e.n.velocity; ++nBeat; }
            else if (std::abs (std::fmod (inBar, 0.5) - 0.25) < 0.01) { sixteenth += e.n.velocity; ++nSix; }
        }
        const auto first = ed.pattern().notes;
        ed.naturalize (2);
        const bool another = ed.pattern().notes != first;
        ed.undo();
        ed.undo();
        bool back = true;
        for (auto& e : ed.notes()) back = back && e.n.velocity == 100;
        check (values.size() >= 6 && downbeat / juce::jmax (1, nDown) > beat / juce::jmax (1, nBeat) && beat / juce::jmax (1, nBeat) > sixteenth / juce::jmax (1, nSix)
                   && another && back,
               "NATURALIZE: no two alike, bar starts harder than beats, beats harder than 16ths; another take each click; UNDO puts them back");
    }

    void testBuildingTools()
    {
        section ("The piano roll's building tools");
        using ss::PatternNote;
        ss::Pattern p;
        p.bars = 2;
        ss::PatternEditor ed;
        ed.load (p, 2);
        ed.snap = 0.25;
        ed.lastLength = 4.0;
        // chord stamp: D major at a click on F#4 (66): its root at or below (D4, 62), the rest stacked above
        check (ed.stampChord (0.1, 66, 2, { 0, 4, 7 }) == 3 && ed.numSelected() == 3, "a chord stamp places the whole chord, selected");
        juce::Array<int> notes;
        for (auto& e : ed.notes()) notes.add (e.n.note);
        check (notes.contains (62) && notes.contains (66) && notes.contains (69) && std::abs (ed.notes()[0].n.start) < 1e-9,
               "D major from D4 (62 66 69), on the beat before the click");
        // strum: low string first, each a little later, the ends kept
        ed.strum (0.05, false);
        double starts[3] {};
        for (auto& e : ed.notes()) starts[e.n.note == 62 ? 0 : e.n.note == 66 ? 1 : 2] = e.n.start;
        check (std::abs (starts[0]) < 1e-9 && std::abs (starts[1] - 0.05) < 1e-9 && std::abs (starts[2] - 0.1) < 1e-9
               && std::abs (ed.notes()[2].n.start + ed.notes()[2].n.length - 4.0) < 1e-9, "strum down: low to high, the ends stay");
        ed.undo();
        ed.strum (0.05, true);
        for (auto& e : ed.notes()) starts[e.n.note == 62 ? 0 : e.n.note == 66 ? 1 : 2] = e.n.start;
        check (std::abs (starts[2]) < 1e-9 && std::abs (starts[0] - 0.1) < 1e-9, "strum up: high to low");
        ed.undo();
        // arpeggiate: a 4-beat chord in 16ths, going up: 16 notes, D F# A D F# A...
        ed.arpeggiate (0.25, 1);
        auto pat = ed.pattern();
        check (pat.notes.size() == 16 && pat.notes[0].note == 62 && pat.notes[1].note == 66 && pat.notes[2].note == 69 && pat.notes[3].note == 62
               && std::abs (pat.notes[5].start - 1.25) < 1e-9 && std::abs (pat.notes[5].length - 0.25) < 1e-9, "arpeggiate up in 16ths");
        ed.undo();
        ed.arpeggiate (0.5, 0);
        pat = ed.pattern();
        check (pat.notes.size() == 8 && pat.notes[2].note == 69 && pat.notes[3].note == 66 && pat.notes[4].note == 62, "up and back down (in 8ths)");
        ed.undo();
        ed.arpeggiate (1.0, -1);
        pat = ed.pattern();
        check (pat.notes.size() == 4 && pat.notes[0].note == 69 && pat.notes[2].note == 62, "down, in beats");
        ed.undo();

        // quantize, humanize, legato on a loose line
        ss::Pattern loose;
        loose.bars = 1;
        loose.notes = { { 0.07, 0.3, 60, 90 }, { 1.12, 0.3, 62, 90 }, { 1.9, 0.3, 64, 90 }, { 3.03, 0.3, 65, 90 } };
        ed.load (loose, 1);
        ed.quantize (0.25, 1.0);
        pat = ed.pattern();
        check (std::abs (pat.notes[0].start) < 1e-9 && std::abs (pat.notes[1].start - 1.0) < 1e-9 && std::abs (pat.notes[2].start - 2.0) < 1e-9
               && std::abs (pat.notes[3].start - 3.0) < 1e-9, "quantize: every note onto the grid");
        ed.undo();
        ed.quantize (0.25, 0.5);
        check (std::abs (ed.pattern().notes[0].start - 0.035) < 1e-9, "quantize halfway keeps some feel");
        ed.undo();
        ed.humanize (0.02, 8, 7);
        bool moved = false, inRange = true;
        pat = ed.pattern();
        for (size_t k = 0; k < pat.notes.size(); ++k)
        {
            moved = moved || std::abs (pat.notes[k].start - loose.notes[k].start) > 1e-6 || pat.notes[k].velocity != 90;
            inRange = inRange && std::abs (pat.notes[k].start - loose.notes[k].start) <= 0.02 + 1e-9 && std::abs (pat.notes[k].velocity - 90) <= 8;
        }
        check (moved && inRange, "humanize: a little looser, never far");
        ed.undo();
        ed.legato();
        pat = ed.pattern();
        check (std::abs (pat.notes[0].length - 1.05) < 1e-9 && std::abs (pat.notes[1].length - 0.78) < 1e-9 && std::abs (pat.notes[3].length - 0.3) < 1e-9,
               "legato: each note lasts until the next one");
        ed.undo();

        // move in key (C major): C D E F up one step: D E F G; B-flat (out of key) goes to B
        ed.moveInKey (1, 0);
        pat = ed.pattern();
        check (pat.notes[0].note == 62 && pat.notes[1].note == 64 && pat.notes[2].note == 65 && pat.notes[3].note == 67, "move in key: up the scale");
        ed.moveInKey (-2, 0);
        check (ed.pattern().notes[0].note == 59, "and down (D down two steps: B)");
        ed.undo();
        ed.undo();
        // only the selected notes, when some are
        ed.select (0, false);
        ed.moveInKey (1, 9 + 12);                  // A minor
        pat = ed.pattern();
        check (pat.notes[0].note == 62 && pat.notes[1].note == 62, "a tool works on the selected notes only, when some are selected");
        ed.undo();
        ed.selectNone();

        // chop, flip
        ss::Pattern held;
        held.bars = 1;
        held.notes = { { 0, 2, 60, 90 }, { 2, 2, 67, 90 } };
        ed.load (held, 1);
        ed.chop (0.5);
        check (ed.pattern().notes.size() == 8 && std::abs (ed.pattern().notes[1].start - 0.5) < 1e-9, "chop: long notes into 8ths");
        ed.undo();
        ed.flipTime();
        pat = ed.pattern();
        check (pat.notes[0].note == 67 && std::abs (pat.notes[1].start - 2.0) < 1e-9, "flip back to front");
        ed.undo();
        ed.flipPitch (0);
        pat = ed.pattern();
        check (pat.notes[0].note == 67 && pat.notes[1].note == 60, "flip upside down (in key)");
        ed.undo();
        check (ed.pattern() == held, "and undo puts it all back");
    }

    void testDrumPatterns()
    {
        section ("Drums in the piano roll, and drum patterns between the apps");
        using ss::PatternNote;
        // the drums, by name: Groove Grabber's pads, General MIDI, and files that don't say
        check (ss::laneForNote (52) == "808" && ss::laneForNote (53) == "perc" && ss::laneForNote (54) == "shaker" && ss::laneForNote (42) == "hat",
               "Groove Grabber's pads: 52 is the 808, 53 and 54 its percussion");
        check (ss::laneForNote (52, "General MIDI") == "crash" && ss::laneForNote (70) == "shaker" && ss::laneForNote (99).isEmpty(),
               "a General MIDI file: 52 is a cymbal; notes that aren't drums are left out");
        {
            // Groove Grabber 1.0.26's 23- and 32-sound kits: the second sounds sit on 58-68 (and 40, 41, 45, 48)
            const juce::String pads = "Groove Grabber's pads";
            bool all = true;
            for (auto [note, lane] : std::initializer_list<std::pair<int, const char*>> {
                     { 40, "snare2" }, { 41, "tomlow2" }, { 45, "tommid2" }, { 48, "tomhigh2" }, { 55, "perc3" }, { 56, "fx1" }, { 57, "fx2" },
                     { 58, "kick2" }, { 59, "8082" }, { 60, "hat2" }, { 61, "openhat2" }, { 62, "fx3" }, { 63, "clap2" }, { 64, "rim2" },
                     { 65, "crash2" }, { 66, "ride2" }, { 67, "perc4" }, { 68, "fx4" } })
                all = all && ss::laneForNote (note, pads) == lane;
            check (all, "Groove Grabber's bigger kits (1.25.0): Kick 2 (58), 808 2, Snare 2, the second toms, Closed and Open Hat 2, "
                        "Clap 2, Rim 2, Crash 2, Ride 2, Perc 3 and 4 and FX 1 to 4 each land on their own row");
            // Groove Grabber 1.0.31's Song FX bank: notes 69-76, each its own row (General MIDI keeps 69 / 70 shakers)
            bool songFx = true;
            for (int note = 69; note <= 76; ++note) songFx = songFx && ss::laneForNote (note, pads) == "songfx" + juce::String (note - 68);
            check (songFx && ss::laneForNote (69, "General MIDI") == "shaker" && ss::laneForNote (70) == "shaker",
                   "Groove Grabber's Song FX (69 to 76) land on their own rows; in General MIDI 69 / 70 stay shakers");
            check (ss::laneForNote (59) == "ride" && ss::laneForNote (60) == "perc" && ss::laneForNote (59, "General MIDI") == "ride"
                     && ss::laneForNote (45) == "tomlow",
                   "a file that doesn't say it's Groove Grabber's keeps the usual layout above 57 (59 a ride, 60 up hand percussion)");
            ss::DrumNotes from;
            from.source = pads;
            const std::vector<PatternNote> second { { 0, 0.25, 58, 110 }, { 0.5, 0.25, 60, 80 }, { 1, 0.25, 63, 100 }, { 1.5, 0.25, 61, 90 } };
            const auto rows = ss::drumsToLanes (second, from);
            check (rows.size() == 4 && rows[0].note == ss::laneNote ("kick2") && rows[1].note == ss::laneNote ("hat2")
                     && rows[2].note == ss::laneNote ("clap2") && rows[3].note == ss::laneNote ("openhat2"),
                   "a pattern from a 32-sound Groove Grabber kit, dropped in: every hit on its own drum's row");
            // and out again: on Groove Grabber's pads, note for note; on a kit with one kick, the second sounds play the first
            juce::Array<int> back, onGm;
            for (auto& n : ss::drumsFromLanes (rows, ss::grooveGrabberDrums())) back.add (n.note);
            for (auto& n : ss::drumsFromLanes (rows, ss::generalMidiDrums())) onGm.add (n.note);
            check (back == juce::Array<int> { 58, 60, 63, 61 } && onGm == juce::Array<int> { 36, 42, 39, 46 },
                   "Kick 2, Closed Hat 2, Clap 2, Open Hat 2 go back on their own pads, and on General MIDI on the kick, hat, clap and open hat");

            // the rows: a Groove Grabber kit's own sounds, in its order, named as it names them, with the key each plays
            const auto kit32 = ss::grooveGrabberDrums ({ "kick", "kick2", "808", "snare", "snare2", "clap", "rim", "closedhat", "openhat",
                                                         "crash", "ride", "tomlow", "tommid", "tomhigh", "perc1", "perc2", "perc3", "perc4", "fx1", "fx4" });
            juce::StringArray names, keys;
            for (int n : ss::drumRowsFor (kit32)) { names.add (ss::drumRowName (kit32, n)); keys.add (ss::drumRowKey (kit32, n)); }
            check (names.joinIntoString (",") == "Kick,Kick 2,808,Snare,Snare 2,Clap,Rim,Closed Hat,Open Hat,Crash,Ride,Tom Low,Tom Mid,"
                                                  "Tom High,Perc 1,Perc 2,Perc 3,Perc 4,FX 1,FX 4"
                       && keys[0] == "C1 (36)" && keys[1] == "A#2 (58)" && keys[2] == "E2 (52)" && keys[4] == "E1 (40)" && keys[14] == "F2 (53)"
                       && keys[15] == "F#2 (54)" && keys[19] == "G#3 (68)",
                   "a Groove Grabber kit's rows: its own sounds in its order, with their keys: " + names.joinIntoString (",") + " / " + keys.joinIntoString (","));
            // (1.25.1) no Pedal Hat row: Groove Grabber's pad 44 is its closed hat played softer, not a sound of the kit; a
            // pattern with a pedal hat hit still shows the row
            const auto withPedal = ss::drumRowsFor (kit32, { { 0.0, 0.25, ss::laneNote ("pedalhat"), 80 } });
            check (std::find (withPedal.begin(), withPedal.end(), ss::laneNote ("pedalhat")) != withPedal.end()
                       && ss::drumRowName (kit32, ss::laneNote ("pedalhat")) == "Pedal Hat" && ss::drumRowKey (kit32, ss::laneNote ("pedalhat")) == "G#1 (44)",
                   "a Groove Grabber kit has no Pedal Hat row (as on its SAUCE page), unless the pattern plays one: G#1 (44)");
            const auto usual = ss::drumRowsFor (ss::generalMidiDrums(), rows);
            check (usual.size() == ss::drumLanes().size() + 4 && ss::drumRowName (ss::generalMidiDrums(), usual.back()) == "Open Hat 2"
                       && ss::drumRowKey (ss::generalMidiDrums(), ss::laneNote ("kick2")) == "C1 (36)",
                   "another kit: the usual rows, and any second sound the pattern plays below them (Kick 2 plays its kick, C1)");
        }
        {
            // (1.26.0) one drum on its own DAW track: a kit's notes kept by drum, and the drums' names for the file
            const auto kit = ss::grooveGrabberDrums();
            const int kick = ss::laneNote ("kick"), snare = ss::laneNote ("snare"), clap = ss::laneNote ("clap"), hat = ss::laneNote ("hat");
            const std::vector<PatternNote> played { { 0, 0.25, 36, 110 }, { 0, 0.25, 42, 90 }, { 1, 0.25, 38, 100 }, { 1, 0.25, 39, 100 },
                                                    { 1.5, 0.25, 58, 100 }, { 2, 0.25, 52, 100 } };
            juce::Array<int> kickOnly, snareClap;
            for (auto& n : ss::onlyDrums (played, kit, { kick })) kickOnly.add (n.note);
            for (auto& n : ss::onlyDrums (played, kit, { snare, clap })) snareClap.add (n.note);
            check (kickOnly == juce::Array<int> { 36 } && snareClap == juce::Array<int> { 38, 39 },
                   "just the kick (not Kick 2 or the 808), just the snare and clap");
            check (ss::drumsLabel (kit, { kick }) == "Kick" && ss::drumsLabel (kit, { snare, clap }) == "Snare + Clap"
                       && ss::drumsLabel (kit, { kick, snare, clap }) == "Kick + Snare + Clap" && ss::drumsLabel (kit, { kick, snare, clap, hat }) == "4 drums",
                   "a file says which drums it has: Kick, Snare + Clap, 4 drums");
        }
        const auto gg = ss::grooveGrabberDrums(), gm = ss::generalMidiDrums();
        const std::vector<PatternNote> onPads { { 0, 0.25, 36, 110 }, { 0, 0.25, 52, 100 }, { 1, 0.25, 38, 100 }, { 0.5, 0.25, 54, 70 } };
        const auto lanes = ss::drumsToLanes (onPads, gg);
        juce::Array<int> laneNotes;
        for (auto& n : lanes) laneNotes.add (n.note);
        check (lanes.size() == 4 && laneNotes.contains (35) && laneNotes.contains (70), "a Groove Grabber pattern kept by drum (the 808, the shaker)");
        auto backOnPads = ss::drumsFromLanes (lanes, gg);
        ss::sortNotes (backOnPads);
        auto sortedPads = onPads;
        ss::sortNotes (sortedPads);
        check (backOnPads == sortedPads, "and back on the pads, note for note");
        juce::Array<int> onGm;
        for (auto& n : ss::drumsFromLanes (lanes, gm)) onGm.add (n.note);
        check (onGm.contains (36) && onGm.contains (70) && ! onGm.contains (52) && onGm.size() == 4,
               "on a General MIDI kit the 808 plays on the kick, the shaker on GM's shaker");

        // a dropped MIDI file: its drum map, its notes from its first bar, how long it is
        const auto plan = ss::planParts (ss::readBrief ("trap 140 BPM in A minor"));
        auto dir = ss::paths::tempDir().getChildFile ("tests/drops");
        dir.createDirectory();
        const auto file = dir.getChildFile ("From Groove Grabber.mid");
        ss::NamedPart np { "Drums", ss::sequenceFromNotes (onPads, 16.0), ss::drumTag (gg) };      // starting at bar 5
        check (ss::writeMidiFile (plan, { np }, file, {}, 8), "a drum pattern written with its drum map");
        const auto dropped = ss::readMidiFile (file);
        check (dropped.has_value() && dropped->drumSource == "Groove Grabber's pads" && dropped->notes.size() == 4
               && std::abs (dropped->notes.front().start) < 1e-9 && dropped->bars == 1,
               "read back: Groove Grabber's pads, from its first bar, 1 bar long");
        check (! ss::readMidiFile (dir.getChildFile ("nothing.mid")).has_value() && ss::isMidiFile (file) && ! ss::isMidiFile (dir.getChildFile ("a.wav")),
               "only MIDI files are taken");

        // the drums' rows in the editor: up and down a drum at a time
        ss::PatternEditor ed;
        std::vector<int> rows;
        for (auto& l : ss::drumLanes()) rows.push_back (l.note);
        ed.setRows (rows);
        ss::Pattern p;
        p.bars = 2;
        p.drums = true;
        p.notes = { { 0, 0.25, 36, 100 }, { 1, 0.25, 38, 100 } };
        ed.load (p, 2);
        ed.select (0, false);
        ed.transposeSelected (1);
        check (ed.notes()[0].n.note == 37, "a kick moved up one row is the rim (the row above)");
        ed.beginDrag();
        ed.dragMove (0.0, 50);
        ed.endDrag();
        check (ed.notes()[0].n.note == 49, "dragged right up it stops on the top row (the crash)");
        ed.selectBox (0.0, 8.0, std::vector<int> { 38 }, false);
        check (ed.numSelected() == 1 && ed.notes()[1].selected, "a box over the snare's row selects the snare");
        ed.pasteOver (lanes, 1, 4.0);
        check (ed.notes().size() == 2 + 4, "a dropped pattern goes into the bar it lands on (bar 2)");
        ed.pasteOver (lanes, 1, 0.0);
        check (ed.notes().size() == 4 + 4, "dropped on bar 1, it replaces what was there");

        // the song: a drum pattern is kept by drum, plays on the drum card's kit, and never moves with the key
        std::vector<ss::ArrangementPart> parts { { "Drums", "Drums - Nashville Knock", ss::PartType::drums, ss::Kind::drums, false },
                                                 { "Bass", "Bass", ss::PartType::bass, ss::Kind::bass, false } };
        ss::SongSession song;
        song.form.description = "trap 140 BPM in A minor";
        song.arrangement = ss::makeArrangement (song.partsPlan(), parts, {}, ss::SongShape::full);
        const int chorus = ss::mainSection (song.arrangement, "Drums");
        auto drums = song.patternAt (chorus, parts[0], gg);
        bool byDrum = drums.drums && ! drums.notes.empty();
        for (auto& n : drums.notes) byDrum = byDrum && ss::laneName (n.note).isNotEmpty();
        check (byDrum, "the drum card's suggestion opens kept by drum (" + juce::String ((int) drums.notes.size()) + " hits)");
        drums.notes = lanes;
        song.storePattern (chorus, parts[0], drums);
        song.form.description = "trap 140 BPM in C minor";
        check (song.patternAt (chorus, parts[0], gg).notes == lanes, "a new key leaves the drums alone");
        const auto onKit = ss::sectionNotes (song.partsPlan(), song.arrangement, chorus, parts[0], gg, &song.patterns);
        juce::Array<int> kitNotes;
        for (auto& n : onKit) kitNotes.add (n.note);
        check (kitNotes.contains (52) && kitNotes.contains (54), "ARRANGE and WHOLE SONG play your drums on the kit's pads (808 on 52)");
        const auto whole = ss::arrangePart (song.partsPlan(), song.arrangement, parts[0], gg, &song.patterns);
        check (whole.front().text == "drums: Groove Grabber's pads", "a drum track says which drum map it's on (for Groove Grabber to read)");
        dir.deleteRecursively();
    }

    void testTransport()
    {
        section ("The transport (ARRANGE) and one part on its own (SONG)");
        const double sr = 48000.0;
        juce::AudioBuffer<float> buf (2, 480);
        const ss::SketchPlayer::Host app;
        auto loudness = [&] (ss::SketchPlayer& p, int blocks)
        {
            float peak = 0.0f;
            for (int i = 0; i < blocks; ++i) { p.process (buf, app); peak = juce::jmax (peak, buf.getMagnitude (0, buf.getNumSamples())); }
            return peak;
        };

        // two parts that take turns: the bass on beats 0-2, the keys on beats 2-4 (120 BPM: a beat is 0.5 s, 50 blocks)
        ss::SketchSong turns;
        turns.loop = true;
        turns.lengthBeats = 4.0;
        turns.bpm = 120.0;
        turns.parts.push_back ({ "Bass", ss::PartType::bass, ss::Kind::bass, "Bass" });
        turns.parts.push_back ({ "Keys", ss::PartType::pad, ss::Kind::pad, "Keys" });
        turns.notes.push_back ({ 0.0, 1.9, 45, 110, 0 });
        turns.notes.push_back ({ 2.0, 1.9, 69, 110, 1 });
        ss::SketchPlayer p;
        p.prepare (sr);
        p.setSong (std::make_shared<const ss::SketchSong> (turns));

        p.setSolo (1);
        p.play();
        const float soloQuiet = loudness (p, 90);            // beats 0-1.8: only the bass plays here, and it's left out
        const float soloKeys = loudness (p, 80);             // beats 2-3.6: the keys
        check (soloQuiet < 1.0e-3f && soloKeys > 0.02f, "one part on its own: only that part sounds (" + juce::String (soloQuiet, 4) + " / " + juce::String (soloKeys, 3) + ")");
        p.setSolo (-1);
        p.play();
        check (loudness (p, 90) > 0.05f, "and every part again");
        loudness (p, 35);                                    // beat 2.5: the keys hold their note
        p.setSolo (0);                                       // the bass on its own (it has nothing until the loop comes round)
        const float cut = loudness (p, 30), after = loudness (p, 30);
        check (after < cut * 0.5f, "switching to one part while it plays: the others fade out (" + juce::String (cut, 3) + " to " + juce::String (after, 3) + ")");
        p.stop();
        p.setSolo (-1);
        loudness (p, 50);

        // starting part-way through: a note that's already held sounds from there on (a pad, a long bass note)
        p.play (1.0);                                        // halfway through the bass note
        const float held = loudness (p, 20);
        check (held > 0.02f && std::abs (p.getPosition() - (1.0 + 20 * 480.0 / 24000.0)) < 1.0e-6,
               "PLAY from beat 1: in time from there (" + juce::String (p.getPosition(), 3) + "), with the bass note it lands in (" + juce::String (held, 3) + ")");
        p.stop();
        loudness (p, 50);

        // the ARRANGE page's transport
        SongSavantProcessor proc;
        proc.sketch.prepare (sr);
        ss::SketchSong song;
        song.loop = false;
        song.lengthBeats = 32.0;                              // 8 bars
        song.bpm = 120.0;
        song.parts.push_back ({ "Bass", ss::PartType::bass, ss::Kind::bass, "Bass" });
        for (int b = 0; b < 32; ++b) song.notes.push_back ({ (double) b, 0.5, 45, 100, 0 });
        proc.updateSketch (SongSavantProcessor::SketchMode::song, std::make_shared<const ss::SketchSong> (song));
        auto run = [&] (double beats) { for (int i = 0; i < juce::roundToInt (beats * 24000.0 / 480.0); ++i) proc.sketch.process (buf, app); };
        const auto mode = SongSavantProcessor::SketchMode::song;

        check (proc.songPosition() < 1.0e-9 && ! proc.isSketchPlaying (mode), "the playhead waits at the start");
        proc.songStep (1);
        proc.songStep (1);
        check (std::abs (proc.songPosition() - 8.0) < 1.0e-9, "fast forward: a bar at a time (bar 3)");
        proc.songStep (-1);
        check (std::abs (proc.songPosition() - 4.0) < 1.0e-9, "rewind: a bar back (bar 2)");
        proc.songPlay();
        run (6.0);
        check (proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 10.0) < 0.02, "PLAY plays from the playhead (beat " + juce::String (proc.songPosition(), 2) + ")");
        proc.songPause();
        run (2.0);
        check (! proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 10.0) < 0.02, "PAUSE stops where it is");
        proc.songPlay();
        run (2.0);
        check (std::abs (proc.songPosition() - 12.0) < 0.02, "and PLAY carries on from there");
        proc.songStop();
        run (1.0);
        check (! proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 10.0) < 1.0e-9, "STOP goes back to where it started playing");
        proc.songPlay();
        run (1.1);
        proc.songStep (-1);                                   // most of the way through bar 3 (beat 11.1): back to where it starts
        check (std::abs (proc.songPosition() - 8.0) < 0.02, "rewind while it plays: back to the bar line (" + juce::String (proc.songPosition(), 2) + ")");
        proc.songStep (-1);                                   // right on it: the bar before
        run (0.5);
        check (proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 4.5) < 0.02, "again: the bar before, and it carries on playing (" + juce::String (proc.songPosition(), 2) + ")");
        proc.songMoveTo (0.0);
        run (0.5);
        check (std::abs (proc.songPosition() - 0.5) < 0.02, "to the start while it plays: from the top");
        proc.songMoveTo (proc.songLength());
        run (0.5);
        check (! proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 32.0) < 1.0e-9, "to the end: the song's over, the playhead waits at the end");
        proc.songPlay();
        run (1.0);
        check (proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 1.0) < 0.02, "PLAY at the end plays from the top");
        proc.songMoveTo (28.0);
        run (5.0);
        check (! proc.isSketchPlaying (mode) && std::abs (proc.songPosition() - 28.0) < 1.0e-9, "the song plays to its end, then the playhead goes back");

        // the Song page's PLAY ALL and one card: the loop, every part or one
        auto loop = turns;
        proc.updateSketch (SongSavantProcessor::SketchMode::loop, std::make_shared<const ss::SketchSong> (loop));
        check (proc.sketchHasPart ("Keys") && ! proc.sketchHasPart ("FX") && ! proc.setSketchSolo ("FX"), "a card with no starter part has nothing to play");
        check (proc.setSketchSolo ("Keys"), "one card's part");
        proc.playSketch (SongSavantProcessor::SketchMode::loop);
        check (proc.sketch.getSolo() == 1, "plays that part on its own");
        proc.playSketch (mode);
        check (proc.sketch.getSolo() == -1, "while the whole song plays every part");
        proc.stopSketch();
    }

    void testMusic()
    {
        section ("Music knowledge");
        check (ss::allStyles().size() == 50, "50 styles from Groove Grabber, got " + juce::String ((int) ss::allStyles().size()));
        check (ss::stylesFor (ss::Genre::country).front()->isGeneral() && ss::stylesFor (ss::Genre::country).size() == 5, "country: General + 4 styles");
        check (ss::styleById ("country.modern") != nullptr && ss::styleById ("country.modern")->name == "Modern Nashville", "style by id");
        check (ss::genreId (ss::Genre::hiphop) == "boombap" && ss::genreFromId ("worship") == ss::Genre::worship, "genre ids match Groove Grabber");
        check (ss::allReferences().size() > 350, "artists and songs, got " + juce::String ((int) ss::allReferences().size()));

        check (ss::parseKey ("Am") == 21 && ss::parseKey ("F# major") == 6 && ss::parseKey ("in Bb") == 10 && ss::parseKey ("key of A") == 9
               && ss::parseKey ("C minor") == 12 && ss::parseKey ("in a hurry") == -1 && ss::parseKey ("Db major") == 1, "reading keys");
        check (ss::keyName (21) == "A Minor" && ss::keyName (-1) == "no key", "key names");

        // a key keeps the name you gave it (1.24.2): "Db" stays Db, "C#" stays C#
        {
            using ss::KeySpelling;
            KeySpelling a {}, b2 {}, c {}, d {}, e {}, f {};
            const bool read = ss::parseKey ("in Db major", &a) == 1 && a == KeySpelling::flats
                           && ss::parseKey ("C# major", &b2) == 1 && b2 == KeySpelling::sharps
                           && ss::parseKey ("G# minor", &c) == 20 && c == KeySpelling::sharps
                           && ss::parseKey ("Abm", &d) == 20 && d == KeySpelling::flats
                           && ss::parseKey ("key of E", &e) == 4 && e == KeySpelling::usual
                           && ss::parseKey ("in G flat", &f) == 6 && f == KeySpelling::flats;
            check (read, "reading a key keeps how it's spelled: Db (flats), C# (sharps), G#m, Abm, E (one name), G flat");
            check (ss::keyName (1, KeySpelling::flats) == "Db Major" && ss::keyName (1, KeySpelling::sharps) == "C# Major"
                       && ss::keyName (15, KeySpelling::sharps) == "D# Minor" && ss::keyName (6, KeySpelling::flats) == "Gb Major"
                       && ss::keyName (9, KeySpelling::flats) == "A Major",
                   "key names as spelled: Db / C# Major, D# Minor, Gb Major (a white note's key has one name)");
            check (ss::keyName (1) == "Db Major" && ss::keyName (6) == "F# Major" && ss::keyName (13) == "C# Minor" && ss::keyName (15) == "Eb Minor"
                       && ss::keyName (20) == "G# Minor" && ss::keyName (10) == "Bb Major",
                   "the usual names, when you didn't say: Db and F# Major, C#, Eb and G# Minor, Bb Major");

            const auto planOf = [] (const char* words) { return ss::planParts (ss::readBrief (words)); };
            const auto dFlat = planOf ("pop in Db major"), cSharp = planOf ("pop in C# major"), gFlat = planOf ("pop in Gb major"),
                       dSharp = planOf ("trap in D# minor"), eFlat = planOf ("trap in Eb minor");
            auto roots = [] (const ss::PartsPlan& p)
            {
                juce::StringArray out;
                for (auto& ch : p.chords)      // (the root's name: a chord's kind can have a b in it, m7b5)
                    out.addIfNotAlreadyThere (ch.name.substring (0, ch.name.length() > 1 && (ch.name[1] == '#' || ch.name[1] == 'b') ? 2 : 1));
                return out.joinIntoString (" ");
            };
            check (dFlat.keyText() == "Db Major" && cSharp.keyText() == "C# Major" && gFlat.keyText() == "Gb Major"
                       && dSharp.keyText() == "D# Minor" && eFlat.keyText() == "Eb Minor",
                   "a song typed in Db, C#, Gb, D#m, Ebm shows that name");
            check (! roots (dFlat).contains ("#") && ! roots (cSharp).contains ("b") && ! roots (gFlat).contains ("#")
                       && ! roots (dSharp).contains ("b") && ! roots (eFlat).contains ("#"),
                   "and its chords are spelled the same way: " + roots (dFlat) + " / " + roots (cSharp) + " / " + roots (dSharp) + " / " + roots (eFlat));

            // a note from outside the key, the way musicians write it there
            check (ss::noteNameInKey (10, 0) == "Bb" && ss::noteNameInKey (3, 0) == "Eb" && ss::noteNameInKey (8, 0) == "Ab"
                       && ss::noteNameInKey (1, 0) == "Db" && ss::noteNameInKey (6, 0) == "F#" && ss::noteNameInKey (5, 7) == "F"
                       && ss::noteNameInKey (1, 14) == "C#" && ss::noteNameInKey (8, 21) == "G#" && ss::noteNameInKey (10, 21) == "Bb"
                       && ss::noteNameInKey (6, 5) == "Gb" && ss::noteNameInKey (1, 2) == "C#",
                   "outside the key: Bb Eb Ab Db and F# in C major; C# in D minor, G# and Bb in A minor; inside it, the key's own (Gb in F, C# in D)");
            const auto bFlat = ss::chordFromNotes ({ 46, 50, 53 }, 0), cSharpDim = ss::chordFromNotes ({ 49, 52, 55 }, 14),
                       aFlat = ss::chordFromNotes ({ 44, 48, 51 }, 7);
            check (bFlat && bFlat->name == "Bb" && cSharpDim && cSharpDim->name == "C#dim" && aFlat && aFlat->name == "Ab",
                   "a chord you play outside the key: Bb in C major (not A#), C#dim in D minor (not Dbdim), Ab in G major");
            const auto dSharpDim = ss::chordFromNotes ({ 51, 54, 57 }, 21), eFlatMaj = ss::chordFromNotes ({ 51, 55, 58 }, 21);
            check (dSharpDim && dSharpDim->name == "D#dim" && eFlatMaj && eFlatMaj->name == "Eb",
                   "in A minor: D#dim (its raised 4th) but Eb (not D#) for a chord on that note");
            {
                const auto typed = ss::chordFromName ("Ebmaj9"), heardThere = ss::chordFromNotes ({ 51, 55, 62 }, 21);   // Eb G D
                const auto respelled = heardThere ? ss::spelledLike (*heardThere, *typed, {}) : ss::Chord();
                const auto sharpSong = ss::spelledLike (*ss::chordFromName ("Ebmaj7"), ss::Chord(), { *ss::chordFromName ("D#m") });
                check (respelled.name == "Ebmaj7" && sharpSong.name == "D#maj7"
                           && ss::notesOfChord ({ 51, 55, 62 }, *typed) && ! ss::notesOfChord ({ 51, 55, 61 }, *typed),
                       "a chord read from your notes is spelled the way the song writes that note (Ebmaj7 by your Ebmaj9; D#maj7 "
                       "beside a D#m), and some of the chord's own notes played again are not a new chord");
            }
            const auto r1 = ss::chordFromRoman ("bVII", 0, false, false), r2 = ss::chordFromRoman (juce::String::fromUTF8 ("#iv\xc2\xb0"), 5, false, true);
            check (r1 && r1->name == "Bb" && r2 && r2->name == "Bdim", "numerals: bVII in C is Bb, #iv dim in F is Bdim");

            ss::SongSession song, back;
            song.form.key = 6;
            song.form.keySpelling = KeySpelling::flats;
            back.fromXml (*song.toXml());
            check (back.form.key == 6 && back.form.keySpelling == KeySpelling::flats && back.partsPlan().keyText() == "Gb Major",
                   "a song picked in Gb Major opens in Gb Major");
        }

        auto b = ss::readBrief ("Modern country like Morgan Wallen, warm, 120 BPM in A minor");
        bool wallen = false;
        for (int r : b.references) if (ss::allReferences()[(size_t) r].name == "Morgan Wallen") wallen = true;
        check (b.genre == ss::Genre::country && b.styleId == "country.modern" && std::abs (b.bpm - 120.0) < 0.01 && b.key == 21 && wallen && b.sound.contains ("warm"),
               "a full description: genre, style, artist, BPM, key, sound (" + b.understood.joinIntoString (", ") + ")");

        b = ss::readBrief ("Elevation Worship");
        check (b.genre == ss::Genre::worship && b.styleId.startsWith ("worship") && b.bpm > 0, "an artist alone sets the genre and style: " + b.styleId);
        b = ss::readBrief ("dark trap 140bpm");
        check (b.genre == ss::Genre::trap && std::abs (b.bpm - 140.0) < 0.01 && b.sound.contains ("dark"), "genre word, BPM written together, sound word");
        b = ss::readBrief ("80s pop");
        check (b.genre == ss::Genre::pop && b.era == 2, "decade");
        b = ss::readBrief ("future bass drop");
        bool future = false;
        for (int r : b.references) if (ss::allReferences()[(size_t) r].name == "Future") future = true;
        check (! future, "an artist named like an ordinary word needs a cue");
        b = ss::readBrief ("like Morgan Wallen", ss::Genre::rock);
        check (b.genre == ss::Genre::rock, "the genre you pick wins over the artist's");
        b = ss::readBrief ("", ss::Genre::worship, "worship.gospel");
        check (b.styleId == "worship.gospel" && b.bpm > 0, "a picked style, with its tempo");

        auto parts = ss::partsFor (ss::readBrief ("warm modern country"));
        juce::StringArray roles;
        for (auto& p : parts) roles.add (p.role);
        check (roles.contains ("Drums") && roles.contains ("Bass") && roles.contains ("Rhythm 1") && roles.contains ("Lead"), "country band: " + roles.joinIntoString (", "));
        bool warmFirst = true, coldAvoided = true, fiddleOptional = false;
        for (auto& p : parts)
        {
            if (p.want[0] != "warm") warmFirst = false;
            if (! p.avoid.contains ("cold")) coldAvoided = false;
            if (p.role == "Fiddle") fiddleOptional = p.optional;
        }
        check (warmFirst && coldAvoided && fiddleOptional, "your words shape every part; extras are optional");
        auto gospel = ss::partsFor (ss::readBrief ("", ss::Genre::worship, "worship.gospel"));
        for (auto& p : gospel) if (p.role == "Keys") check (p.kinds.front() == ss::Kind::organ, "gospel keys lean on organ");
        auto countryRap = ss::partsFor (ss::readBrief ("country rap"));
        for (auto& p : countryRap)
        {
            if (p.role == "Drums") check (p.want.contains ("808") && ! p.avoid.contains ("808"), "country rap: the 808 is in the drums");
            if (p.role == "Bass") check (p.avoid.contains ("808") && p.alsoOffer.contains ("sub"), "country rap: the bass sits above the 808");
        }
        juce::StringArray trapRoles;
        for (auto& p : ss::partsFor (ss::readBrief ("modern trap"))) trapRoles.add (p.role);
        check (trapRoles.contains ("Bass") && ! trapRoles.contains ("808"), "trap has a Bass card (the 808 goes with the drums): " + trapRoles.joinIntoString (", "));
        for (int g = 0; g < ss::numGenres; ++g)
        {
            ss::SongBrief gb;
            gb.genre = (ss::Genre) g;
            auto ps = ss::partsFor (gb);
            int core = 0;
            for (auto& p : ps) if (! p.optional) ++core;
            check (core >= 5, ss::genreName ((ss::Genre) g) + " has a full band (" + juce::String (core) + " core parts)");
        }
    }

    void testBassAbove808 (const ss::Catalog& base)
    {
        // a trap bass sits above the kit's 808; deep subs are still offered
        auto cat = base;
        auto bass = [&cat] (const juce::String& name, const juce::String& detail, const juce::String& words)
        {
            ss::Sound s;
            s.name = name;
            s.instrument = "Analog Lab V";
            s.source = "Arturia";
            s.kind = ss::Kind::bass;
            s.detail = detail;
            s.searchText = " " + (name + " " + detail + " " + words).toLowerCase() + " ";
            cat.sounds.push_back (s);
        };
        bass ("Italian 808", "Sub Bass", "808 deep hard");
        bass ("Floor Sub", "Sub Bass", "deep dark");
        bass ("Night Pluck Bass", "Plucked Bass", "punchy short dark");
        bass ("Rubber Line", "Bass Line", "punchy");
        const auto brief = ss::readBrief ("modern trap");
        auto pals = ss::makePalettes (cat, brief);
        const ss::PaletteSlot* b = nullptr;
        for (auto& sl : pals[0].slots) if (sl.part.role == "Bass") b = &sl;
        check (b != nullptr && b->pick.isValid(), "trap palette has a bass");
        if (b == nullptr || ! b->pick.isValid()) return;
        auto isSub = [&cat] (const ss::Pick& x) { return cat.sounds[(size_t) x.sound].detail == "Sub Bass"; };
        int subs = 0;
        for (auto& a : b->alternatives) if (isSub (a)) ++subs;
        check (! isSub (b->pick), "the first choice sits above the 808: " + cat.sounds[(size_t) b->pick.sound].name);
        check (subs == 2, "both deep subs are still among the choices (" + juce::String (subs) + ")");
        check (ss::whyItWorksPoints (cat, *b).contains ("Sits above the 808 in your drums, leaving it the deep low end"), "why it works says why");
        for (auto& a : b->alternatives)
            if (isSub (a))
            {
                ss::PaletteSlot alt = *b;
                alt.pick = a;
                alt.alternatives.clear();
                check (ss::whyItWorksPoints (cat, alt).joinIntoString (" ").contains ("play the same notes as your 808"), "a deep sub says how to use it with the 808");
                break;
            }
    }

    void testCoach (const sstest::FakeComputer& fc)
    {
        section ("Coach my song");
        using namespace ss::coach;
        std::atomic<bool> cancel { false };
        const auto cat = ss::buildCatalog (fc.loc, cancel);
        auto songFor = [&cat] (const juce::String& words)
        {
            ss::SongSession s;
            s.form.description = words;
            s.find (cat);
            s.updateArrangement (ss::arrangementParts (*s.currentPalette(), &cat));
            return s;
        };
        auto tipFor = [] (const Report& r, const juce::String& idStart) -> const Tip*
        {
            for (auto& t : r.tips) if (t.id.startsWith (idStart)) return &t;
            return nullptr;
        };
        auto sectionNamed = [] (const ss::Arrangement& a, const juce::String& name, bool last = false)
        {
            int found = -1;
            for (int i = 0; i < (int) a.sections.size(); ++i)
                if (a.sections[(size_t) i].name == name) { found = i; if (! last) break; }
            return found;
        };
        auto partOf = [] (const std::vector<ss::ArrangementPart>& parts, ss::PartType t) -> const ss::ArrangementPart*
        {
            for (auto& p : parts) if (p.type == t) return &p;
            return nullptr;
        };

        {
            const auto r = tempoRanges ("130-160 BPM, felt in half time (like 65-80)");
            check (r.size() == 2 && r[0].first == 130 && r[0].second == 160 && r[1].first == 65 && r[1].second == 80 && timeText (125) == "2:05",
                   "the style's usual tempos are read from its notes");
        }

        // ---- trap: tempo, I MEANT THAT, a late hook, a hook that doesn't lift, the snare
        {
            auto s = songFor ("trap 142 BPM in A minor");
            const auto parts = ss::arrangementParts (*s.currentPalette(), &cat);
            check (! isYours (s, &cat) && ! coachSong (s, &cat).yours, "a song Song Savant made, untouched: nothing of yours to coach");
            ss::toggleArrangementCell (s.arrangement, 0, parts[0]);
            check (isYours (s, &cat) && coachSong (s, &cat).yours, "a change of yours on the map: it's yours to coach");

            s.form.bpm = 100;
            auto r = coachSong (s, &cat);
            const auto* t = tipFor (r, "tempo");
            check (t != nullptr && t->fix.kind == FixKind::setBpm && t->fix.value == 130 && t->fixLabel == "SET 130 BPM" && t->why.contains ("130-160"),
                   "100 BPM for trap: the tempo tip, with FIX IT to the nearest usual tempo (130)");
            const auto before = snapshot (s);
            check (t != nullptr && applyFix (s, &cat, t->fix) && s.form.bpm == 130 && tipFor (coachSong (s, &cat), "tempo") == nullptr,
                   "FIX IT sets the tempo, and the tip goes");
            restore (s, before);
            check (s.form.bpm == 100 && sameSong (snapshot (s), before), "UNDO puts the tempo back");
            s.coachDismissed.add ("tempo");
            r = coachSong (s, &cat);
            ss::SongSession back;
            back.fromXml (*s.toXml());
            check (tipFor (r, "tempo") == nullptr && r.dismissed == 1 && back.coachDismissed.contains ("tempo"),
                   "I MEANT THAT puts the tip away for this song (saved with it)");
            s.coachDismissed.clear();
            s.form.bpm = 70;
            r = coachSong (s, &cat);
            bool halfTime = false;
            for (auto& w : r.working) halfTime = halfTime || (w.area == Area::tempoKey && w.text.contains ("70 BPM"));
            check (tipFor (r, "tempo") == nullptr && halfTime, "70 BPM is trap's half-time feel: no tip, it's working");
            s.form.bpm = 0;

            // a 32-bar intro: the hook comes in at 0:54
            ss::setSectionBars (s.arrangement, 0, 32);
            r = coachSong (s, &cat);
            t = tipFor (r, "shape.latechorus");
            check (t != nullptr && t->section == 1 && t->fix.kind == FixKind::setBars && t->fix.section == 0 && t->fix.value == 4 && t->why.contains ("0:54"),
                   "a hook that comes in at 0:54 (a 32-bar intro): the tip, FIX IT shortens the intro to 4 bars");
            check (t != nullptr && applyFix (s, &cat, t->fix) && s.arrangement.sections[0].bars == 4, "FIX IT: the intro is 4 bars");

            // verses and hooks playing the same: the hook doesn't lift
            const auto* drumsPart = partOf (parts, ss::PartType::drums);
            const auto* bassPart = partOf (parts, ss::PartType::bass);
            check (drumsPart != nullptr && bassPart != nullptr, "the trap palette has drums and a bass");
            if (drumsPart != nullptr && bassPart != nullptr)
            {
                for (auto& sec : s.arrangement.sections)
                    if (sec.name == "Verse" || sec.name == "Hook") sec.play = { { drumsPart->role, "groove" }, { bassPart->role, "on" } };
                r = coachSong (s, &cat);
                t = tipFor (r, "energy.chorus");
                check (t != nullptr && t->fix.kind == FixKind::liftChoruses && t->fixLabel == "LIFT EVERY HOOK", "a hook that plays what the verse plays: the tip");
                bool lifted = t != nullptr && applyFix (s, &cat, t->fix);
                for (auto& sec : s.arrangement.sections)
                    if (sec.name == "Hook")
                        for (auto& p : parts) lifted = lifted && sec.modeFor (p.role) == (p.type == ss::PartType::drums ? "full" : "on");
                check (lifted && tipFor (coachSong (s, &cat), "energy.chorus") == nullptr, "FIX IT brings every part into every hook, the drums full");

                // your drums with a rock backbeat (2 and 4); trap puts its clap on 3
                ss::Pattern p;
                p.bars = 4;
                p.drums = true;
                for (int b = 0; b < 4; ++b)
                {
                    p.notes.push_back ({ b * 4.0, 0.25, ss::laneNote ("kick"), 110 });
                    p.notes.push_back ({ b * 4.0 + 1.0, 0.25, ss::laneNote ("snare"), 110 });
                    p.notes.push_back ({ b * 4.0 + 3.0, 0.25, ss::laneNote ("snare"), 110 });
                }
                const int hook = sectionNamed (s.arrangement, "Hook");
                s.storePattern (hook, *drumsPart, p);
                r = coachSong (s, &cat);
                t = tipFor (r, "drums.backbeat");
                check (t != nullptr && t->role == drumsPart->role && t->section == hook && t->why.contains ("beat 3") && t->why.contains ("beats 2 and 4"),
                       "your snare on 2 and 4 in trap: the tip says trap puts it on beat 3");
                bool onThree = t != nullptr && applyFix (s, &cat, t->fix);
                const auto fixed = s.patternAt (hook, *drumsPart, ss::generalMidiDrums());
                int backbeats = 0;
                for (auto& n : fixed.notes)
                    if (n.note == ss::laneNote ("snare") || n.note == ss::laneNote ("clap"))
                    {
                        ++backbeats;
                        onThree = onThree && std::abs (std::fmod (n.start, 4.0) - 2.0) < 0.01;
                    }
                check (onThree && backbeats == 4, "FIX IT: the snare on beat 3 of every bar (on the snare you used)");
            }
        }

        // ---- country: a missing bridge, a chord from outside the key, a wide melody, the bass off the roots
        {
            auto s = songFor ("modern country 96 BPM in G major");
            const auto parts = ss::arrangementParts (*s.currentPalette(), &cat);
            const auto plan = s.partsPlan();
            const int bridge = sectionNamed (s.arrangement, "Bridge");
            check (bridge > 0, "the country song has a bridge");
            ss::removeSection (s.arrangement, bridge);
            auto r = coachSong (s, &cat);
            const auto* t = tipFor (r, "shape.missing.Bridge");
            check (t != nullptr && t->fixLabel == "ADD A BRIDGE" && t->fix.value == sectionNamed (s.arrangement, "Chorus", true),
                   "no bridge in a country song with its choruses: the tip, FIX IT adds one before the last chorus");
            check (t != nullptr && applyFix (s, &cat, t->fix) && sectionNamed (s.arrangement, "Bridge") == sectionNamed (s.arrangement, "Chorus", true) - 1,
                   "FIX IT: a bridge right before the last chorus");

            const int chorus = sectionNamed (s.arrangement, "Chorus");
            ss::setSectionChord (s.arrangement, plan, chorus, 0, "C#");
            r = coachSong (s, &cat);
            t = tipFor (r, "chords.outside.Chorus.0");
            check (t != nullptr && t->title.startsWith ("C# is outside the key") && t->fixLabel.startsWith ("USE "), "C# in G major (your chord): the tip");
            check (t != nullptr && applyFix (s, &cat, t->fix) && ss::sectionChords (plan, s.arrangement.sections[(size_t) chorus])[0].name != "C#",
                   "FIX IT puts Song Savant's chord back in that bar");

            const auto drums = ss::drumNotesFor (*s.currentPalette(), &cat);
            if (const auto* hook = partOf (parts, ss::PartType::hook))
            {
                ss::Pattern p;
                p.bars = 8;
                p.key = plan.key;
                int i = 0;
                for (int note : { 48, 55, 62, 67, 72, 74 }) p.notes.push_back ({ (double) i++, 1.0, note, 100 });
                s.storePattern (chorus, *hook, p);
                r = coachSong (s, &cat);
                t = tipFor (r, "melody.range." + hook->role);
                check (t != nullptr && t->fixLabel == "BRING IT IN" && t->why.contains ("26 semitones"), "a melody 26 semitones wide: the tip");
                applyFix (s, &cat, t != nullptr ? t->fix : Fix());
                int lo = 127, hi = 0;
                for (auto& n : s.patternAt (chorus, *hook, drums).notes) { lo = juce::jmin (lo, n.note); hi = juce::jmax (hi, n.note); }
                check (hi - lo <= 19 && tipFor (coachSong (s, &cat), "melody.range") == nullptr, "FIX IT brings the far notes an octave closer");
            }
            else check (false, "the country palette has a melody part");

            if (const auto* bass = partOf (parts, ss::PartType::bass))
            {
                const auto chords = ss::sectionChords (plan, s.arrangement.sections[(size_t) chorus]);
                ss::Pattern p;
                p.bars = 8;
                p.key = plan.key;
                for (int b = 0; b < 8; ++b) p.notes.push_back ({ b * 4.0, 1.0, 36 + (chords[(size_t) b % chords.size()].root + 2) % 12, 100 });
                s.storePattern (chorus, *bass, p);
                r = coachSong (s, &cat);
                t = tipFor (r, "bass.roots." + bass->role);
                check (t != nullptr && t->fixLabel == "ROOTS ON THE ONE", "a bass that never starts the bar on the root: the tip");
                applyFix (s, &cat, t != nullptr ? t->fix : Fix());
                bool roots = true;
                const auto fixed = s.patternAt (chorus, *bass, drums);
                for (int b = 0; b < 8; ++b) roots = roots && fixed.notes[(size_t) b].note % 12 == chords[(size_t) b % chords.size()].root % 12;
                check (roots, "FIX IT: every bar starts on its chord's root");
            }
            else check (false, "the country palette has a bass");
        }

        // ---- boom bap: straight hats where the style swings
        {
            auto s = songFor ("boom bap 90 BPM in A minor");
            const auto parts = ss::arrangementParts (*s.currentPalette(), &cat);
            const auto* drumsPart = partOf (parts, ss::PartType::drums);
            const int swing = s.partsPlan().guide.groove.swing;
            check (drumsPart != nullptr && swing >= 55, "boom bap swings (" + juce::String (swing) + "%)");
            if (drumsPart != nullptr)
            {
                ss::Pattern p;
                p.bars = 2;
                p.drums = true;
                for (int step = 0; step < 32; ++step) p.notes.push_back ({ step / 4.0, 0.2, ss::laneNote ("hat"), 80 });
                for (int b = 0; b < 2; ++b)
                {
                    p.notes.push_back ({ b * 4.0 + 1.0, 0.25, ss::laneNote ("snare"), 110 });
                    p.notes.push_back ({ b * 4.0 + 3.0, 0.25, ss::laneNote ("snare"), 110 });
                }
                ss::sortNotes (p.notes);
                const int verse = sectionNamed (s.arrangement, "Verse");
                s.storePattern (verse, *drumsPart, p);
                auto r = coachSong (s, &cat);
                const auto* t = tipFor (r, "drums.swing");
                bool snareFine = false;
                for (auto& w : r.working) snareFine = snareFine || w.text.startsWith ("Your snare sits where");
                check (t != nullptr && t->fixLabel == "SWING THE HATS" && tipFor (r, "drums.backbeat") == nullptr && snareFine,
                       "straight 16th hats in boom bap: the swing tip (and the snare on 2 and 4 is working)");
                applyFix (s, &cat, t != nullptr ? t->fix : Fix());
                bool swung = true;
                int moved = 0;
                for (auto& n : s.patternAt (verse, *drumsPart, ss::generalMidiDrums()).notes)
                {
                    if (n.note != ss::laneNote ("hat")) continue;
                    const double at16 = n.start * 4.0;
                    const int step = (int) std::floor (at16 + 0.001);
                    if (step % 2 == 1) { ++moved; swung = swung && at16 - step > 0.1; }
                    else swung = swung && std::abs (at16 - step) < 0.01;
                }
                check (swung && moved == 16, "FIX IT swings the in-between hats late, and leaves the rest on the beat");
            }
        }

        // ---- a blank song, just started
        {
            auto s = songFor ("pop 110 BPM in C major");
            s.setSongShape (ss::SongShape::blank);
            s.updateArrangement (ss::arrangementParts (*s.currentPalette(), &cat));
            const auto r = coachSong (s, &cat);
            check (isYours (s, &cat) && r.yours && r.empty && r.tips.empty(), "a blank song with nothing playing yet: yours, just getting started");
        }
    }

    void testKeyboard()
    {
        section ("A MIDI keyboard: held notes, the metronome, RECORD and STEP INPUT");
        const double sr = 48000.0;
        juce::AudioBuffer<float> buf (2, 512);
        const ss::SketchPlayer::Host app;
        {
            ss::SketchPlayer p;
            p.prepare (sr);
            p.liveNoteOn (60, 100, ss::PartType::chords, ss::Kind::piano, 100);
            p.process (buf, app);
            const bool sounding = buf.getMagnitude (0, 512) > 0.001f && p.liveVoices() == 1;
            p.liveNoteOff (60);
            check (sounding && p.liveVoices() == 0, "a key down plays the card's sound until it's let go");
            p.liveSustain (true);
            p.liveNoteOn (62, 100, ss::PartType::bass, ss::Kind::bass, 0);
            p.liveNoteOff (62);
            const bool held = p.liveVoices() == 1;
            p.liveSustain (false);
            check (held && p.liveVoices() == 0, "the sustain pedal holds a note after the key is let go, until it's lifted");
            p.liveNoteOn (64, 100, ss::PartType::chords, ss::Kind::piano, 0);
            p.play();
            p.process (buf, app);
            const bool kept = p.liveVoices() == 1;
            p.stop();
            p.process (buf, app);
            check (kept && p.liveVoices() == 1, "pressing PLAY or STOP doesn't cut off the key you're holding");
            p.liveAllOff();
        }
        {
            // the metronome and RECORD's count-in: a bar of clicks before the section starts
            const auto plan = ss::planParts (ss::readBrief ("pop 120 BPM in C major"));
            std::vector<ss::ArrangementPart> parts { { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false } };
            ss::SketchPlayer p;
            p.prepare (sr);
            p.setSong (std::make_shared<const ss::SketchSong> (ss::sketchOfParts (plan, parts)));
            p.metronome = true;
            p.play (0.0, 4.0);
            p.process (buf, app);
            const double first = p.getPosition();
            const bool clicks = buf.getMagnitude (0, 512) > 0.01f;
            const int blocksPerBar = (int) std::ceil (4.0 * 60.0 / 120.0 * sr / 512.0);
            for (int i = 0; i < blocksPerBar; ++i) p.process (buf, app);
            check (first < 0.0 && first > -4.0 && clicks && p.getPosition() >= 0.0 && p.getPosition() < 0.5,
                   "RECORD's count-in: a bar of clicks (the position runs from -4 beats to 0), then the section from its start");
            ss::SketchPlayer q;
            q.prepare (sr);
            q.setSong (std::make_shared<const ss::SketchSong> (ss::sketchOfParts (plan, {})));
            q.play();
            q.process (buf, app);
            const bool silentOff = buf.getMagnitude (0, 512) < 1.0e-6;
            q.metronome = true;
            float peak = 0.0f;
            for (int i = 0; i < blocksPerBar; ++i) { q.process (buf, app); peak = juce::jmax (peak, buf.getMagnitude (0, 512)); }
            check (silentOff && peak > 0.01f, "METRONOME off: no clicks; on: a click on every beat");
        }
        {
            // a take is one step to undo; an empty one leaves nothing behind
            ss::PatternEditor ed;
            ss::Pattern pat;
            pat.bars = 2;
            pat.notes.push_back ({ 0.0, 1.0, 60, 100 });
            ed.load (pat, 2);
            ed.beginTake (false);
            ed.addTakeNote ({ 1.0, 0.5, 64, 90 });
            ed.addTakeNote ({ 2.0, 0.5, 67, 90 });
            ed.addTakeNote ({ 7.9, 2.0, 72, 90 });              // (held past the end: up to the end)
            ed.endTake();
            const auto taken = ed.pattern().notes;
            ed.undo();
            check (taken.size() == 4 && std::abs (taken.back().start + taken.back().length - 8.0) < 1.0e-6 && ed.pattern().notes.size() == 1,
                   "RECORD: a take's notes come in together, and UNDO takes the whole take back");
            const bool couldUndo = ed.canUndo();
            ed.beginTake (false);
            ed.endTake();
            check (ed.canUndo() == couldUndo && ed.pattern().notes.size() == 1, "a take where nothing was played leaves nothing to undo");
            ed.addStep ({ 60, 64, 67 }, 4.0, 0.5, 80);
            int at4 = 0;
            for (auto& n : ed.pattern().notes) if (std::abs (n.start - 4.0) < 1e-9 && std::abs (n.length - 0.5) < 1e-9 && n.velocity == 80) ++at4;
            ed.undo();
            check (at4 == 3 && ed.pattern().notes.size() == 1, "STEP INPUT: the chord held goes in at the cursor, the step's length, one UNDO");
        }
        {
            // the processor: notes from the keyboard play and reach the piano roll, with where the playback was
            SongSavantProcessor proc;
            proc.prepareToPlay (sr, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 100);
            proc.processBlock (buf, midi);
            SongSavantProcessor::KeyEvent e;
            const bool got = proc.nextKeyEvent (e);
            check (got && e.note == 60 && e.velocity == 100 && e.beat <= -999.0 && proc.keyboardActivity() == 1 && proc.sketch.liveVoices() == 1
                       && midi.isEmpty(),
                   "a key from the keyboard plays the sound and reaches the page (nothing playing: no place in the song)");
            midi.clear();
            midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            proc.processBlock (buf, midi);
            check (proc.nextKeyEvent (e) && e.velocity == 0 && proc.sketch.liveVoices() == 0, "letting go of it stops it");

            proc.setKeyboardPart (ss::PartType::drums, ss::Kind::drums);
            check (proc.keyboardDrum (36) == ss::laneNote ("kick") && proc.keyboardDrum (38) == ss::laneNote ("snare")
                     && proc.keyboardDrum (42) == ss::laneNote ("hat") && proc.keyboardDrum (52) == ss::laneNote ("crash") && proc.keyboardDrum (20) < 0,
                   "the drum card: C1 the kick, D1 the snare, F#1 the hi-hat (General MIDI)");
            const auto gg = ss::grooveGrabberDrums();
            proc.setKeyboardPart (ss::PartType::drums, ss::Kind::drums, &gg);
            check (proc.keyboardDrum (52) == ss::laneNote ("808") && proc.keyboardDrum (36) == ss::laneNote ("kick"),
                   "a Groove Grabber kit: its pads (52 the 808)");

            // the beat a note comes at, while a section plays
            const auto plan = ss::planParts (ss::readBrief ("pop 120 BPM in C major"));
            std::vector<ss::ArrangementPart> parts { { "Keys", "Keys", ss::PartType::chords, ss::Kind::piano, false } };
            auto loop = ss::sketchOfParts (plan, parts);
            proc.updateSketch (SongSavantProcessor::SketchMode::section, std::make_shared<const ss::SketchSong> (loop));
            proc.setKeyboardPart (ss::PartType::chords, ss::Kind::piano);
            proc.playSection (0.0);
            midi.clear();
            for (int i = 0; i < 10; ++i) proc.processBlock (buf, midi);
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 256);
            proc.processBlock (buf, midi);
            const double spb = sr * 60.0 / 120.0;
            const double expected = (10.0 * 512.0 + 256.0) / spb;
            check (proc.nextKeyEvent (e) && e.note == 64 && std::abs (e.beat - expected) < 0.01,
                   "a note played while it loops knows its beat (" + juce::String (e.beat, 3) + ", expected " + juce::String (expected, 3) + ")");
            proc.stopSketch();
            {
                // ARRANGE's M and S carry into the piano roll WITH THE BAND; ALONE plays just its part
                proc.song.mutedParts = { "Keys" };
                proc.playSection (0.0);
                const bool mutedHere = proc.sketch.getMutedParts() == 1;
                proc.stopSketch();
                proc.song.mutedParts.clear();
                proc.song.soloedParts = { "Keys" };
                proc.playSection (0.0);
                const bool soloHere = proc.sketch.getSoloedParts() == 1;
                proc.stopSketch();
                proc.setSectionSolo ("Keys");
                proc.song.mutedParts = { "Keys" };
                proc.playSection (0.0);
                const bool alone = proc.sketch.getMutedParts() == 0 && proc.sketch.getSoloedParts() == 0;
                proc.stopSketch();
                proc.setSectionSolo ({});
                proc.song.mutedParts.clear();
                proc.song.soloedParts.clear();
                check (mutedHere && soloHere && alone, "the piano roll WITH THE BAND keeps ARRANGE's M and S; ALONE plays its part anyway");
            }
            midi.clear();
            midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            proc.processBlock (buf, midi);
        }
    }

    void testDrumKits (const ss::Catalog& base)
    {
        // a drum part wants a whole kit you play yourself, not a loop or a single drum
        auto cat = base;
        auto drum = [&cat] (const juce::String& name, const juce::String& instrument, const juce::String& source, const juce::String& detail,
                            const juce::String& styles, const juce::String& character, bool yours, bool guessed)
        {
            ss::Sound s;
            s.name = name;
            s.instrument = instrument;
            s.source = source;
            s.kind = ss::Kind::drums;
            s.detail = detail;
            s.styles = juce::StringArray::fromTokens (styles, ",", "");
            s.character = juce::StringArray::fromTokens (character, ",", "");
            s.yours = yours;
            s.guessed = guessed;
            ss::prepareForSearch (s);
            cat.sounds.push_back (s);
            return (int) cat.sounds.size() - 1;
        };
        const int loop = drum ("Backstreet Girls", "HALion Sonic", "MediaBay", "Beats", "Urban (Hip-Hop / R&B)", "Percussive,Loop,Modern", false, false);
        const int kick = drum ("808 Kick", "Analog Lab V", "Arturia", "Kick", "Hip Hop/Trap", "Punchy", false, false);
        const int mine = drum ("DK Casette808", "Groove Agent SE", "MediaBay", "", "", "", true, true);
        const int kit = drum ("Trap Room Kit", "HALion Sonic", "MediaBay", "Drumset", "Urban (Hip-Hop / R&B)", "Modern,Processed", false, false);

        const int analogKit = drum ("Beat Box", "Analog Lab V", "Arturia", "", "Hip Hop/Trap", "Punchy", false, false);
        check (ss::drumForm (cat.sounds[(size_t) analogKit]) == ss::DrumForm::kit && ss::howToLoad (cat.sounds[(size_t) analogKit]).contains ("MAKE A DRUM MAP"),
               "an Analog Lab kit counts as a kit too (MAKE A DRUM MAP names its pads)");
        {
            // Groove Agent and Groove Grabber kits name their own pads in Cubase: they come first
            auto ga = cat.sounds[(size_t) kit];
            ga.instrument = "Groove Agent SE";
            auto gg = cat.sounds[(size_t) kit];
            gg.instrument = "Groove Grabber";
            gg.source = "Groove Grabber";
            const auto part = ss::partsFor (ss::readBrief ("modern trap")).front();
            const auto br = ss::readBrief ("modern trap");
            check (ss::namesItsPads (cat.sounds[(size_t) mine]) && ss::namesItsPads (ga) && ss::namesItsPads (gg)
                   && ! ss::namesItsPads (cat.sounds[(size_t) analogKit]) && ! ss::namesItsPads (cat.sounds[(size_t) kit])
                   && std::abs (ss::scoreSound (ga, part, br) - ss::scoreSound (cat.sounds[(size_t) kit], part, br) - 3.0f) < 0.01f
                   && ! ss::howToLoad (ga).contains ("DRUM MAP"),
                   "a kit that names its pads in Cubase (Groove Agent, Groove Grabber) ranks higher than the same kit that doesn't");
        }
        check (ss::drumForm (cat.sounds[(size_t) loop]) == ss::DrumForm::loop && ss::drumForm (cat.sounds[(size_t) kick]) == ss::DrumForm::single
               && ss::drumForm (cat.sounds[(size_t) mine]) == ss::DrumForm::kit && ss::drumForm (cat.sounds[(size_t) kit]) == ss::DrumForm::kit,
               "loops, single drums and kits are told apart");
        check (cat.sounds[(size_t) mine].searchText.contains (" 808 "), "\"Casette808\" also counts as \"808\"");

        const auto brief = ss::readBrief ("modern trap");
        auto pals = ss::makePalettes (cat, brief);
        const ss::PaletteSlot* d = nullptr;
        for (auto& sl : pals[0].slots) if (sl.part.role == "Drums") d = &sl;
        check (d != nullptr && d->pick.isValid(), "trap palette has drums");
        if (d == nullptr || ! d->pick.isValid()) return;
        auto rank = [d] (int sound)
        {
            if (d->pick.sound == sound) return 0;
            for (size_t i = 0; i < d->alternatives.size(); ++i) if (d->alternatives[i].sound == sound) return (int) i + 1;
            return 99;
        };
        check (ss::drumForm (cat.sounds[(size_t) d->pick.sound]) == ss::DrumForm::kit, "the first choice is a kit: " + cat.sounds[(size_t) d->pick.sound].name);
        juce::String scores;
        for (int i : { mine, kit, loop, kick })
            scores << cat.sounds[(size_t) i].name << " " << juce::String (ss::scoreSound (cat.sounds[(size_t) i], d->part, brief), 1) << " (#" << rank (i) << ")  ";
        check (rank (mine) < rank (loop) && rank (kit) < rank (loop) && rank (mine) < rank (kick), "your Groove Agent kit comes before loops and single drums: " + scores);
        check (ss::whyItWorksPoints (cat, *d).contains ("A full kit: you play your own beat on it"), "why it works says it's a kit");

        // sounds that fit equally well aren't picked in alphabetical order
        auto ties = base;
        for (auto* n : { "Aaa Pad", "Bbb Pad", "Ccc Pad", "Ddd Pad", "Eee Pad", "Fff Pad" })
        {
            ss::Sound s;
            s.name = n;
            s.instrument = "Padshop";
            s.source = "MediaBay";
            s.kind = ss::Kind::pad;
            s.detail = "Synth Pad";
            s.character = { "Warm", "Ambient", "Wide" };
            ss::prepareForSearch (s);
            ties.sounds.push_back (s);
        }
        juce::StringArray firstPicks;
        for (juce::uint32 seed = 1; seed <= 6; ++seed)
        {
            auto tp = ss::makePalettes (ties, ss::readBrief ("ambient worship"), { 1, 6, seed });
            for (auto& sl : tp[0].slots)
                if (sl.part.role == "Pad" && sl.pick.isValid()) firstPicks.addIfNotAlreadyThere (ties.sounds[(size_t) sl.pick.sound].name);
        }
        check (firstPicks.size() > 1, "equal sounds take turns: " + firstPicks.joinIntoString (", "));
    }

    void testPalettes (const sstest::FakeComputer& fc)
    {
        section ("Palettes");
        std::atomic<bool> cancel { false };
        auto cat = ss::buildCatalog (fc.loc, cancel);
        // (the Groove Grabber kit is tested on its own: here the library has no drum presets)
        cat.sounds.erase (std::remove_if (cat.sounds.begin(), cat.sounds.end(), [] (const ss::Sound& x) { return ss::isGrooveGrabberKit (x); }),
                          cat.sounds.end());
        testBassAbove808 (cat);
        testDrumKits (cat);
        const auto brief = ss::readBrief ("warm worship");
        const auto parts = ss::partsFor (brief);
        auto pals = ss::makePalettes (cat, brief);
        check (pals.size() == 3, "three palettes");
        for (auto& p : pals) check (p.slots.size() == parts.size(), p.name + " has a slot for every part");

        auto slotFor = [] (const ss::Palette& p, const juce::String& role) -> const ss::PaletteSlot*
        {
            for (auto& s : p.slots) if (s.part.role == role) return &s;
            return nullptr;
        };
        auto* pad = slotFor (pals[0], "Pad");
        check (pad != nullptr && pad->pick.isValid() && cat.sounds[(size_t) pad->pick.sound].name == "Heaven Pad", "the pad that's tagged Worship and warm wins");
        if (pad != nullptr)
        {
            check (pad->pick.reasons.contains ("warm") && pad->pick.reasons.contains ("tagged worship"), "reasons: " + pad->pick.reasons.joinIntoString (", "));
            check (ss::whyItWorks (cat, *pad).contains ("Tagged worship"), "why it works: " + ss::whyItWorks (cat, *pad));
        }
        auto* drums = slotFor (pals[0], "Drums");
        check (drums != nullptr && drums->pick.isValid() && cat.sounds[(size_t) drums->pick.sound].source == "Plug-in",
               "no drum presets: a drum plug-in is suggested instead");
        if (drums != nullptr && drums->pick.isValid())
        {
            const auto points = ss::whyItWorksPoints (cat, *drums);
            check (points[0] == "Drums for the Drums part" && points.contains ("Pick a kit in the plug-in"), "why it works, as a list: " + points.joinIntoString (" / "));
        }
        {
            auto many = cat;          // lots of tagged drum kits that fit even better: the plug-ins are still offered
            juce::String drumWords;
            for (auto& part : parts) if (part.role == "Drums") drumWords = part.want.joinIntoString (" ");
            for (int i = 0; i < 12; ++i)
            {
                ss::Sound kit;
                kit.name = "Worship Kit " + juce::String (i);
                kit.instrument = "Groove Agent SE";
                kit.source = "MediaBay";
                kit.kind = ss::Kind::drums;
                kit.styles.add ("Worship");
                kit.character.add ("Warm");
                kit.searchText = " worship kit groove agent se warm " + drumWords.toLowerCase() + " ";
                kit.rating = 5;
                kit.stylesText = " worship ";
                many.sounds.push_back (kit);
            }
            auto manyPals = ss::makePalettes (many, brief);
            auto* d = slotFor (manyPals[0], "Drums");
            int plugins = 0;
            if (d != nullptr)
                for (auto& a : d->alternatives) if (many.sounds[(size_t) a.sound].source == "Plug-in") ++plugins;
            juce::StringArray seen;
            if (d != nullptr) for (auto& a : d->alternatives) seen.add (many.sounds[(size_t) a.sound].name + " " + juce::String (a.score, 1));
            int fitting = 0;          // drum plug-ins that suit this song at all
            if (d != nullptr)
                for (auto& x : many.sounds)
                    if (x.source == "Plug-in" && ss::scoreSound (x, d->part, brief) > 0.0f) ++fitting;
            check (d != nullptr && d->pick.isValid() && many.sounds[(size_t) d->pick.sound].source == "MediaBay" && fitting >= 1
                   && plugins == juce::jmin (2, fitting),
                   "a real kit comes first, and the drum plug-ins are still offered: " + seen.joinIntoString (", "));
        }
        {
            auto bare = cat;          // no drum plug-ins either
            bare.sounds.erase (std::remove_if (bare.sounds.begin(), bare.sounds.end(), [] (const ss::Sound& x) { return x.source == "Plug-in"; }),
                               bare.sounds.end());
            auto barePals = ss::makePalettes (bare, brief);
            auto* none = slotFor (barePals[0], "Drums");
            check (none != nullptr && ! none->pick.isValid() && ss::whyItWorks (bare, *none).startsWith ("Nothing in your library"), "no drums at all: said plainly");
        }
        auto* keys1 = slotFor (pals[0], "Keys");
        auto* keys2 = slotFor (pals[1], "Keys");
        check (keys1 != nullptr && keys2 != nullptr && keys1->pick.isValid() && keys2->pick.isValid() && keys1->pick.sound != keys2->pick.sound,
               "each palette is a different take");
        check (keys1 != nullptr && keys1->alternatives.size() >= 6 && keys1->alternatives.size() <= 8, "alternatives for each part (6, plus up to 2 plug-ins)");
        if (keys1 != nullptr)
            for (auto& a : keys1->alternatives) check (a.sound != keys1->pick.sound, "an alternative is never the pick itself");

        // lock the keys and ask for new palettes: the keys stay
        if (keys1 != nullptr)
        {
            auto locked = *keys1;
            locked.locked = true;
            ss::PaletteOptions o;
            o.seed = 42;
            auto again = ss::makePalettes (cat, brief, o, { locked });
            bool kept = true;
            for (auto& p : again)
                if (auto* k = slotFor (p, "Keys"); k == nullptr || k->pick.sound != keys1->pick.sound || ! k->locked) kept = false;
            check (kept, "a locked part keeps its sound in every new palette");
        }
        const ss::Sound* notOwned = nullptr;
        for (auto& snd : cat.sounds) if (! snd.owned) notOwned = &snd;
        check (notOwned != nullptr && ss::scoreSound (*notOwned, parts[0], brief) < 0, "sounds you'd have to buy are never suggested");
        check (ss::findSoundByKey (cat, ss::soundKey (cat.sounds[3])) == 3, "a sound's identity survives a rebuilt catalog");

        // the song is saved and comes back the same: palettes, a locked part, a switched part
        ss::SongSession song;
        song.form.description = "warm worship";
        song.form.bpm = 70;
        song.find (cat);
        song.current = 1;
        auto& keysSlot = song.palettes[1].slots[2];
        auto& bassSlot = song.palettes[1].slots[1];
        keysSlot.cycle (2);
        keysSlot.keepKey = ss::soundKey (cat.sounds[(size_t) keysSlot.current().sound]);
        keysSlot.locked = true;
        bassSlot.cycle (1);
        bassSlot.keepKey = ss::soundKey (cat.sounds[(size_t) bassSlot.current().sound]);
        const int keysSound = keysSlot.current().sound, bassSound = bassSlot.current().sound;
        auto xml = song.toXml();
        ss::SongSession again;
        again.fromXml (*xml);
        check (again.needsRestore() && again.form.description == "warm worship" && std::abs (again.form.bpm - 70.0) < 0.01, "the form comes back");
        again.restore (cat);
        check (again.palettes.size() == 3 && again.current == 1, "the palettes come back");
        if (again.palettes.size() == 3)
        {
            check (again.palettes[1].slots[2].locked && again.palettes[1].slots[2].current().sound == keysSound, "the locked part comes back");
            check (again.palettes[1].slots[1].current().sound == bassSound, "the part you switched comes back");
            check (again.brief.bpm > 69.0 && again.brief.bpm < 71.0, "the form's BPM wins");
        }
    }

    void testCancelAndJob (const sstest::FakeComputer& fc)
    {
        section ("Cancelling and the background job");
        std::atomic<bool> cancel { true };
        auto r = ss::runSetupScan (fc.loc, cancel);
        check (r.cancelled, "a cancelled scan says so");

        ss::ScanJob job;
        const int g0 = job.generation();
        job.start (fc.loc);
        for (int i = 0; i < 600 && job.generation() == g0; ++i) juce::Thread::sleep (20);
        check (job.generation() == g0 + 1, "background scan finished");
        check (job.result() != nullptr && job.result()->presets.files == 3, "background scan result");
        check (! job.isScanning(), "thread stopped");
    }

    void writeShots (const juce::File& dir, const sstest::FakeComputer& fc, const ss::ScanResult& r)
    {
        section ("Screenshots");
        dir.createDirectory();
        ss::ui::writeFlag (ss::ui::WelcomePanel::seenKey, true);     // the welcome only where it's wanted
        ss::KitMap beatBox;          // what a mapped kit looks like
        beatBox.name = "Beat Box";
        beatBox.plugin = "Analog Lab V";
        for (auto [note, kind] : std::initializer_list<std::pair<int, const char*>> { { 35, "808" }, { 36, "Kick" }, { 37, "Perc" }, { 38, "Snare" },
                 { 39, "Clap" }, { 40, "Snare" }, { 41, "Tom" }, { 42, "Closed Hat" }, { 43, "Tom" }, { 44, "Closed Hat" }, { 45, "Tom" },
                 { 46, "Open Hat" }, { 49, "Cymbal" }, { 51, "Cymbal" }, { 56, "Perc" } })
        {
            ss::KitPad pad;
            pad.note = note;
            pad.kind = kind;
            beatBox.pads.push_back (pad);
        }
        ss::nameKitPads (beatBox);
        auto shoot = [&] (const juce::String& name, bool withResult, int w, int h, int page, const juce::String& search = {}, const juce::String& song = {})
        {
            // (SS_SHOTS_ONLY=piano-roll: only the pictures whose names start with that, while working on one page)
            if (const auto only = juce::SystemStats::getEnvironmentVariable ("SS_SHOTS_ONLY", {}); only.isNotEmpty() && ! name.startsWith (only)) return;
            SongSavantProcessor proc;
            proc.locationProvider = [loc = fc.loc] { return loc; };
            proc.page = page;
            if (name.startsWith ("drum-maps-kit")) proc.kitMap.setResult (fc.loc.home.getChildFile ("Beat Box.vstpreset"), beatBox);
            std::atomic<bool> cancel { false };
            proc.catalog.setCatalog (ss::buildCatalog (fc.loc, cancel));
            if (withResult)
            {
                proc.scan.setResult (r, fc.loc);
            }
            if (name.startsWith ("welcome")) ss::ui::writeFlag (ss::ui::WelcomePanel::seenKey, false);   // as on the first run
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            if (name == "song-empty")
            {
                // the app's window (JUCE's asks for minimise and close only): Song Savant adds maximise
                juce::DocumentWindow window ("Song Savant", juce::Colours::black, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton,
                                             false);   // (not on the screen: the test's X server has no window manager)
                const bool before = window.getMaximiseButton() == nullptr;
                window.setContentNonOwned (ed.get(), true);
                const bool after = window.getMaximiseButton() != nullptr && window.getMinimiseButton() != nullptr && window.getCloseButton() != nullptr;
                window.clearContentComponent();
                check (before && after, "the app's window: minimise, maximise (full screen) and close");
            }
            ed->setSize (w, h);
            if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
            {
                if (name == "song-opening")
                    check (std::abs (e->getZoom() - 1.0f) < 0.001f && e->getView().getWidth() == 1440 && e->getView().getHeight() == 920,
                           "at the size it opens at (1440 x 920) nothing is zoomed");
                if (name == "song-full")
                    check (e->getZoom() > 1.2f && e->getView().getWidth() >= ss::ui::zoomBaseWidth && e->getView().getHeight() >= ss::ui::zoomBaseHeight
                             && e->getView().getHeight() <= ss::ui::zoomBaseHeight + 1,
                           "a maximised window (1920 x 1010) draws everything bigger (zoom " + juce::String (e->getZoom(), 2) + ", pages laid out at "
                             + juce::String (e->getView().getWidth()) + " x " + juce::String (e->getView().getHeight()) + ")");
            }
            if (name.startsWith ("welcome")) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
            {
                e->getView().getSetupCheck().refreshFromResult();
                if (search.isNotEmpty()) e->getView().getLibrary().setSearchText (search);
                e->getView().getLibrary().selectRow (0);
                if (song.isNotEmpty())
                {
                    e->getView().getSong().setDescription (song);
                    e->getView().getSong().find();
                    if (name.startsWith ("masterclass-coach"))
                    {
                        // a song made your own: a long intro, verses and hooks playing the same, a slow tempo
                        auto& mine = proc.song;
                        const auto catalog = proc.catalog.catalog();
                        const auto parts = ss::arrangementParts (*mine.currentPalette(), catalog.get());
                        mine.updateArrangement (parts);
                        ss::setSectionBars (mine.arrangement, 0, 32);
                        for (auto& sec : mine.arrangement.sections)
                            if (sec.name == "Verse" || sec.name == "Hook")
                            {
                                sec.play.clear();
                                for (auto& p : parts)
                                    if (p.type == ss::PartType::drums) sec.play[p.role] = "groove";
                                    else if (p.type == ss::PartType::bass) sec.play[p.role] = "on";
                            }
                        mine.form.bpm = 100;
                        e->getView().getSong().showForm();
                        e->getView().getMasterclass().showCoach (true);
                    }
                    if (name.startsWith ("arrange"))
                    {
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        const auto whole = ar.writeWholeSong();
                        juce::MidiFile mf;
                        juce::FileInputStream in (whole);
                        check (in.openedOk() && mf.readFrom (in) && mf.getNumTracks() >= 5 && ar.getArrangement().sections.size() >= 5,
                               "the Arrange page maps the song and writes it whole: " + whole.getFileName());
                    }
                    if ((name.startsWith ("piano-roll") && ! name.startsWith ("piano-roll-drums")) || name == "arrange-yours" || name == "song-yours")
                    {
                        // the Bass card's EDIT: the piano roll opens on its first chorus
                        auto& v = e->getView();
                        const bool opened = v.showPianoRoll ("Bass", -1);
                        auto& roll = v.getPianoRoll();
                        auto& pe = roll.getEditor();
                        const auto before = pe.notes().size();
                        const auto& a = proc.song.arrangement;
                        const bool chorus = roll.getSection() >= 0 && a.sections[(size_t) roll.getSection()].name.containsIgnoreCase ("chorus");
                        check (opened && roll.isVisible() && before > 0 && chorus && ! v.getSong().isVisible(),
                               "EDIT on the Bass card opens the piano roll on its chorus, with the suggestion in it (" + juce::String ((int) before) + " notes)");
                        pe.lastLength = 2.0;
                        pe.addNote (12.0, 45);                       // an A in bar 4
                        roll.edited();
                        check (proc.song.isMine (roll.getSection(), "Bass") && pe.notes().size() == before + 1, "a note added: the chorus bass is yours now");
                        pe.selectBox (16.0, 24.0, 20, 70, false);    // bars 5 and 6 selected
                        const auto midi = roll.writeMidi();
                        check (midi.existsAsFile() && midi.getFileName().contains ("Bass - Chorus"), "its drag chip: " + midi.getFileName());
                        {
                            // what's dragged is what's shown: every note's pitch the same in the MIDI file
                            juce::MidiFile mf;
                            juce::FileInputStream in (midi);
                            std::multiset<int> inFile, shown;
                            if (in.openedOk() && mf.readFrom (in))
                                for (int t = 0; t < mf.getNumTracks(); ++t)
                                    for (auto* ev : *mf.getTrack (t)) if (ev->message.isNoteOn()) inFile.insert (ev->message.getNoteNumber());
                            for (auto& n : pe.notes()) if (n.n.start < pe.visibleBars() * 4.0) shown.insert (n.n.note);
                            check (! shown.empty() && inFile == shown, "the dragged bass has the very notes the piano roll shows (no octave moved)");
                        }
                        roll.togglePlay();
                        check (proc.isSketchPlaying (SongSavantProcessor::SketchMode::section), "play: the section, looped");
                        roll.togglePlay();
                        if (name == "piano-roll-small")
                        {
                            // (1.25.0) the mouse on the grid itself: Ctrl + drag a note copies it; a box dragged past the right
                            // edge scrolls the view and keeps selecting
                            auto& grid = roll.getGridForTests();
                            auto mouse = [&] (int kind, juce::Point<float> at, juce::ModifierKeys mods)
                            {
                                const auto now = juce::Time::getCurrentTime();
                                juce::MouseEvent me (juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                     &grid, &grid, now, at, now, 1, kind == 1);
                                if (kind == 0) grid.mouseDown (me);
                                else if (kind == 1) grid.mouseDrag (me);
                                else grid.mouseUp (me);
                            };
                            roll.zoomGridForTests (3.0);
                            pe.selectNone();
                            const ss::EditNote* first = nullptr;
                            for (auto& n : pe.notes())
                                if (n.n.start < 2.0 && n.n.length >= 0.25 && (first == nullptr || n.n.start < first->n.start)) first = &n;
                            if (first != nullptr)
                            {
                                const auto held = pe.pattern();
                                const auto count = pe.notes().size();
                                const double start = first->n.start, mid = start + first->n.length * 0.5;
                                const int pitch = first->n.note;
                                const juce::ModifierKeys ctrl (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::ctrlModifier);
                                mouse (0, roll.gridPointFor (mid, pitch), ctrl);
                                mouse (1, roll.gridPointFor (mid + 4.0, pitch), ctrl);
                                mouse (2, roll.gridPointFor (mid + 4.0, pitch), ctrl);
                                bool stayed = false, copied = false;
                                for (auto& n : pe.notes())
                                {
                                    stayed = stayed || (std::abs (n.n.start - start) < 1e-6 && n.n.note == pitch && ! n.selected);
                                    copied = copied || (std::abs (n.n.start - start - 4.0) < 1e-6 && n.n.note == pitch && n.selected);
                                }
                                check (pe.notes().size() == count + 1 && stayed && copied,
                                       "Ctrl + drag a note one bar on: a copy there (selected), the note left where it was");
                                pe.undo();
                                roll.edited();
                                check (pe.pattern() == held, "and UNDO takes the copy away");

                                // (1.25.1) the owner: "it worked on the whole section but I can't get it to work on smaller ones"
                                {
                                    // a short note, grabbed near its start (where a plain drag stretches it): Ctrl copies it
                                    pe.lastLength = 0.25;
                                    pe.selectNone();
                                    const int shortOne = pe.addNote (6.0, 76);
                                    roll.edited();
                                    const auto n0 = pe.notes().size();
                                    mouse (0, roll.gridPointFor (6.05, 76), ctrl);
                                    mouse (1, roll.gridPointFor (7.05, 76), ctrl);
                                    mouse (2, roll.gridPointFor (7.05, 76), ctrl);
                                    int at6 = 0, at7 = 0;
                                    for (auto& n : pe.notes())
                                        if (n.n.note == 76 && std::abs (n.n.length - 0.25) < 1e-6)
                                        {
                                            if (std::abs (n.n.start - 6.0) < 1e-6) ++at6;
                                            if (std::abs (n.n.start - 7.0) < 1e-6) ++at7;
                                        }
                                    check (shortOne >= 0 && pe.notes().size() == n0 + 1 && at6 == 1 && at7 == 1,
                                           "Ctrl + drag a short note from near its end: a copy (not a longer note)");
                                    pe.undo();
                                    pe.undo();
                                    roll.edited();

                                    // a chord highlighted, Ctrl + drag from the gap between its notes: the chord is copied
                                    pe.lastLength = 1.0;
                                    pe.selectNone();
                                    pe.addNote (5.0, 72);
                                    pe.addNote (5.0, 79);
                                    roll.edited();
                                    pe.selectBox (5.0, 6.0, 72, 79, false);
                                    const auto n1 = pe.notes().size();
                                    const bool gap = pe.noteAt (5.5, 75) < 0 && pe.numSelected() == 2;
                                    const juce::ModifierKeys rightCtrl (juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::ctrlModifier);
                                    mouse (0, roll.gridPointFor (5.5, 75), rightCtrl);
                                    mouse (1, roll.gridPointFor (6.5, 75), rightCtrl);
                                    mouse (2, roll.gridPointFor (6.5, 75), rightCtrl);
                                    int copies = 0, left = 0;
                                    for (auto& n : pe.notes())
                                    {
                                        if ((n.n.note == 72 || n.n.note == 79) && std::abs (n.n.start - 6.0) < 1e-6 && n.selected) ++copies;
                                        if ((n.n.note == 72 || n.n.note == 79) && std::abs (n.n.start - 5.0) < 1e-6 && ! n.selected) ++left;
                                    }
                                    check (gap && pe.notes().size() == n1 + 2 && copies == 2 && left == 2,
                                           "right-click + Ctrl + drag from the gap inside a highlighted chord: the chord is copied a beat on");
                                    pe.undo();
                                    pe.undo();
                                    pe.undo();
                                    roll.edited();
                                    check (pe.pattern() == held, "(and the undos put it all back)");
                                }

                                // a box (right button) from the top left, dragged past the right edge and held there
                                const auto area = roll.gridNotesArea();
                                const double rightEdge = roll.gridBeatAt (area.getRight());
                                const auto [lowest, highest] = roll.visiblePitchesForTests();
                                const juce::ModifierKeys right (juce::ModifierKeys::rightButtonModifier);
                                juce::Point<float> from (area.getX() + 2.0f, area.getY() + 2.0f);
                                if (pe.noteAt (roll.gridBeatAt (from.x), highest) < 0)
                                {
                                    mouse (0, from, right);
                                    const juce::Point<float> past (area.getRight() + 40.0f, area.getBottom() - 2.0f);
                                    for (int k = 0; k < 30; ++k) mouse (1, past, right);   // the repeat while it's held there
                                    int beyond = 0, selected = 0;
                                    for (auto& n : pe.notes())
                                        if (n.selected)
                                        {
                                            ++selected;
                                            if (n.n.start > rightEdge) ++beyond;
                                        }
                                    check (roll.gridScrollBeat() > 1.0 && beyond > 0 && selected > beyond,
                                           "a box dragged past the right edge: the view scrolls on (to beat " + juce::String (roll.gridScrollBeat(), 1)
                                           + ") and the box keeps selecting, from where it started (" + juce::String (selected) + " notes, "
                                           + juce::String (beyond) + " past the old edge; " + juce::String (lowest) + "-" + juce::String (highest) + ")");
                                    mouse (2, past, right);
                                }
                                else check (false, "the grid's top left is empty, for the box test");
                            }
                            else check (false, "a bass note in the first two beats, for the mouse tests");
                            pe.selectNone();
                            v.showPianoRoll ("Bass", roll.getSection());       // the view as it opens, for the picture
                        }
                        if (name == "piano-roll-ghosts")
                        {
                            // GHOSTS' right-click: light up one part (the keys) behind the bass
                            const bool has = roll.ghostNotesOf ("Keys") > 0;
                            roll.setGhostFocus ("Keys");
                            roll.toggleGhostFocus ("Lead");                      // and the lead too
                            const bool two = roll.getGhostFocus() == juce::StringArray ({ "Keys", "Lead" });
                            roll.toggleGhostFocus ("Lead");
                            const bool backToOne = roll.getGhostFocus() == juce::StringArray ({ "Keys" });
                            roll.toggleGhostFocus ("Lead");
                            check (has && two && backToOne, "GHOSTS' menu: the Keys' and the Lead's ghost notes light up behind the bass (ticked one by one; "
                                   "unticking one leaves the other)");
                        }
                        if (name == "piano-roll-ghosts")
                        {
                            // each part its own colour: two pads, two keys, strings
                            using K = ss::Kind;
                            const auto cs = ss::ui::partColours ({ K::drums, K::bass, K::keys, K::pad, K::pad, K::strings, K::keys, K::lead });
                            bool distinct = true;
                            for (size_t a = 0; a < cs.size(); ++a) for (size_t b = a + 1; b < cs.size(); ++b) distinct = distinct && cs[a] != cs[b];
                            check (distinct && cs[3] == ss::ui::kindColour (K::pad) && cs[2] == ss::ui::kindColour (K::keys),
                                   "every part its own colour: a second pad, the strings and a second keys get spare colours; the first keep theirs");
                        }
                        if (name == "piano-roll-chords")
                        {
                            // a chord picked along the top: your notes there follow it (this part's, and your other parts')
                            const int sec = roll.getSection();
                            const auto plan = proc.song.partsPlan();
                            const auto catalog = proc.catalog.catalog();
                            const auto parts = ss::arrangementParts (*proc.song.currentPalette(), catalog.get());
                            const ss::ArrangementPart* other = nullptr;
                            for (auto& part : parts) if (part.type != ss::PartType::drums && part.role != "Bass" && other == nullptr) other = &part;
                            const auto before = ss::sectionChords (plan, proc.song.arrangement.sections[(size_t) sec]);
                            const auto old = before.front();
                            const juce::String pick = old.root == ss::chordFromName ("Em")->root ? "G" : "Em";
                            const auto target = *ss::chordFromName (pick);
                            // the other part (yours): the old chord's notes in bar 1, something in bar 2
                            if (other != nullptr)
                            {
                                ss::Pattern mine;
                                mine.bars = proc.song.arrangement.sections[(size_t) sec].bars;
                                for (auto pc : old.pitchClasses()) mine.notes.push_back ({ 0.0, 2.0, 60 + pc, 90 });
                                mine.notes.push_back ({ 4.0, 1.0, 62, 90 });
                                ss::sortNotes (mine.notes);
                                proc.song.storePattern (sec, *other, mine);
                            }
                            auto barNotes = [] (const std::vector<ss::PatternNote>& v, double from, double to)
                            {
                                std::vector<ss::PatternNote> out;
                                for (auto& n : v) if (n.start >= from - 1e-6 && n.start < to - 1e-6) out.push_back (n);
                                return out;
                            };
                            auto inChord = [] (const std::vector<ss::PatternNote>& v, const ss::Chord& c)
                            {
                                const auto pcs = c.pitchClasses();
                                for (auto& n : v) if (std::find (pcs.begin(), pcs.end(), n.note % 12) == pcs.end()) return false;
                                return ! v.empty();
                            };
                            const auto bassBefore = pe.pattern().notes;
                            bool bassToneBefore = false;
                            for (auto& n : barNotes (bassBefore, 0.0, 4.0)) if (inChord ({ n }, old)) bassToneBefore = true;
                            roll.pickChord (0, pick);
                            const auto bassAfter = pe.pattern().notes;
                            bool bassFollows = bassToneBefore;
                            for (size_t i = 0; i < bassBefore.size() && i < bassAfter.size(); ++i)
                                if (bassBefore[i].start < 4.0 - 1e-6 && inChord ({ bassBefore[i] }, old)) bassFollows = bassFollows && inChord ({ bassAfter[i] }, target);
                            const bool restSame = barNotes (bassBefore, 4.0, 1000.0) == barNotes (bassAfter, 4.0, 1000.0);
                            const auto stored = proc.song.patternAt (sec, other != nullptr ? *other : parts.front(), ss::DrumNotes());
                            const bool otherFollows = other != nullptr && inChord (barNotes (stored.notes, 0.0, 4.0), target)
                                                      && barNotes (stored.notes, 4.0, 8.0).size() == 1 && barNotes (stored.notes, 4.0, 8.0)[0].note == 62;
                            const bool savedBass = proc.song.patternAt (sec, *std::find_if (parts.begin(), parts.end(), [] (auto& x) { return x.role == "Bass"; }), ss::DrumNotes()).notes == bassAfter;
                            check (bassFollows && restSame && otherFollows && savedBass,
                                   "a chord picked in the piano roll (" + old.name + " to " + pick + "): your bass notes in that bar follow it, the rest stay; your "
                                   + (other != nullptr ? other->role : juce::String ("other part")) + " follows too");
                            pe.undo();
                            roll.edited();
                            check (pe.pattern().notes == bassBefore && ss::sectionChords (plan, proc.song.arrangement.sections[(size_t) sec]).front().name == target.name,
                                   "UNDO puts the notes back (the chord stays: pick the old one to move them back)");
                            pe.redo();
                            roll.edited();
                            // a chord on a beat inside a bar: one note on a bass line (what it plays), the chord's name on the strip
                            const int bars = proc.song.arrangement.sections[(size_t) sec].bars;
                            int free = -1;
                            for (int b = 1; b < bars * 4 && free < 0; ++b)
                            {
                                if (b % 4 == 0) continue;
                                bool used = false;
                                for (auto& n : pe.notes()) if (n.n.start >= b - 0.06 && n.n.start < b + 1.0) used = true;
                                if (! used) free = b;
                            }
                            const bool line = ! roll.putsOneNote() == false;
                            const auto countBefore = pe.notes().size();
                            if (free > 0) roll.pickChordAt (free, "C");
                            int newOnes = 0;
                            for (auto& n : pe.notes()) if (std::abs (n.n.start - free) < 1e-6 && n.n.note % 12 == 0) ++newOnes;
                            const auto& sx = proc.song.arrangement.sections[(size_t) sec];
                            check (free > 0 && line && newOnes == 1 && pe.notes().size() == countBefore + 1 && sx.beatChords.count (free) == 1
                                       && ss::chordsByBeat (plan, sx)[(size_t) free].name == "C",
                                   "a C picked on beat " + juce::String (free % 4 + 1) + " of bar " + juce::String (free / 4 + 1)
                                       + ": one C on the bass line there, and the strip says C from there (" + juce::String ((int) line) + " "
                                       + juce::String (newOnes) + " " + juce::String ((int) countBefore) + "->" + juce::String ((int) pe.notes().size()) + ")");
                            roll.setPutsOneNote (false);
                            roll.pickChordAt (free, "Am");               // a chord there now: the C makes way for Am, in the keys in view
                            const auto [low, high] = roll.visiblePitchesForTests();
                            std::vector<int> amPcs;
                            bool moved = true;
                            for (auto& n : pe.notes())
                                if (std::abs (n.n.start - free) < 1e-6)
                                {
                                    moved = moved && n.n.note >= low && n.n.note <= high;
                                    amPcs.push_back (n.n.note % 12);
                                }
                            std::sort (amPcs.begin(), amPcs.end());
                            moved = moved && amPcs == std::vector<int> ({ 0, 4, 9 });
                            roll.pickChordAt (free, {});                 // no chord change there: back to the bar's
                            // Copy these chords to... the verse: your bass there follows them
                            {
                                const auto chorusChords = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) sec]);
                                roll.showCopyChords();
                                auto& panel = roll.getCopyChordsPanel();
                                const bool shown = panel.isVisible();
                                panel.tick ("Verse", true);
                                panel.finish (true);
                                int verse = -1;
                                for (size_t i = 0; i < proc.song.arrangement.sections.size() && verse < 0; ++i) if (proc.song.arrangement.sections[i].name == "Verse") verse = (int) i;
                                const auto verseChords = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) verse]);
                                check (shown && verse >= 0 && verseChords.size() >= 8 && verseChords[0].name == chorusChords[0].name
                                           && verseChords[4].name == chorusChords[4].name && roll.getStatus().contains ("copied to: Verse"),
                                       "the piano roll: Copy these chords to... the Verse: it has the chorus's chords (" + verseChords[0].name + ", " + verseChords[4].name + ")");
                            }
                            // your own chord part names the strip: Keys playing C on bar 1 and G on bar 2 (melody lines don't)
                            {
                                const auto bassBefore = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) sec]);
                                const bool bassKept = bassBefore.size() > 8;          // (the bass line above renamed nothing)
                                if (v.showPianoRoll ("Keys", sec))
                                {
                                    auto& ke = roll.getEditor();
                                    ss::setBeatChord (proc.song.arrangement, plan, sec, 24, "Am9");
                                    ke.replaceAll ({ { 0.0, 4.0, 60, 90 }, { 0.0, 4.0, 64, 90 }, { 0.0, 4.0, 67, 90 },
                                                     { 4.0, 4.0, 55, 90 }, { 4.0, 4.0, 59, 90 }, { 4.0, 4.0, 62, 90 },
                                                     // the owner's bar 7: C3 E3 G3 twice (beats 1 and 3), one with a stray F5 out of view
                                                     { 24.0, 2.0, 48, 90 }, { 24.0, 2.0, 52, 90 }, { 24.0, 2.0, 55, 90 }, { 24.0, 2.0, 77, 90 },
                                                     { 26.0, 2.0, 48, 90 }, { 26.0, 2.0, 52, 90 }, { 26.0, 2.0, 55, 90 } });
                                    roll.edited();
                                    const auto named = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) sec]);
                                    check (named.size() > 26 && named[24].name == "C" && named[26].name == "C",
                                           "bar 7's C chords (one with a stray note): the strip says C there, not Am9 (" + (named.size() > 24 ? named[24].name : juce::String()) + ")");
                                    check (bassKept && named.size() > 8 && named[0].name == "C" && named[4].name == "G",
                                           "your Keys part plays C then G: the strip says C and G there (" + (named.size() > 4 ? named[0].name + " " + named[4].name : juce::String()) + ")");
                                    // the chords changed elsewhere; opening the bass (a line, not chords): the strip goes back to what Keys plays
                                    ss::setBeatChord (proc.song.arrangement, plan, sec, 0, "Am");
                                    v.showPianoRoll ("Bass", sec);
                                    const auto under = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) sec]);
                                    check (under.size() > 4 && under[0].name == "C",
                                           "in another part (the bass), the strip still says what your Keys play (" + (under.empty() ? juce::String() : under[0].name) + ")");
                                }
                            }
                            // the song playing from ARRANGE: the piano roll's button stops it
                            {
                                proc.songPlay();
                                roll.updateButtonsForTests();
                                const bool showsStop = proc.isSketchPlaying (SongSavantProcessor::SketchMode::song) && roll.isPlayingForTests();
                                roll.togglePlay();
                                check (showsStop && ! proc.sketch.isPlaying(), "the song playing from ARRANGE: the piano roll shows STOP, and it stops the song");
                            }
                            // a tab for every section; the DRAG chip's right-click: some of the sections, each in its place
                            {
                                const auto& a = proc.song.arrangement;
                                const auto tabs = roll.sectionTabNames();
                                int verses = 0;
                                for (auto& sx : a.sections) if (sx.name == "Verse") ++verses;
                                check ((int) tabs.size() == (int) a.sections.size() && (verses < 2 || (tabs.contains ("VERSE 1") && tabs.contains ("VERSE 2"))),
                                       "the piano roll has a tab for every section (" + tabs.joinIntoString (", ") + ")");
                                roll.setDragSections ({ 0, 2 });
                                const auto f = roll.writeChosen();
                                double end2 = 0.0, start2 = 0.0;
                                for (int k = 0; k < 2; ++k) start2 += a.sections[(size_t) k].bars * 4.0;
                                end2 = start2 + a.sections[2].bars * 4.0;
                                juce::MidiFile mf;
                                juce::FileInputStream in (f);
                                bool inside = in.openedOk() && mf.readFrom (in);
                                const double perBeat = std::abs ((double) mf.getTimeFormat());
                                int count = 0;
                                for (int t = 0; inside && t < mf.getNumTracks(); ++t)
                                    for (auto* ev : *mf.getTrack (t))
                                        if (ev->message.isNoteOn())
                                        {
                                            ++count;
                                            const double beat = ev->message.getTimeStamp() / perBeat;
                                            inside = inside && (beat < a.sections[0].bars * 4.0 + 1e-6 || (beat >= start2 - 1e-6 && beat < end2 + 1e-6));
                                        }
                                roll.setDragSections ({});
                                check (f.existsAsFile() && inside && count > 0, "the DRAG chip's sections (the 1st and 3rd): their notes in their places, nothing between ("
                                       + juce::String (count) + " notes)");
                            }
                            // LOOP in the piano roll: round bars 2 and 3, PLAY from outside it starts at its start
                            {
                                roll.setCue (0.0);
                                roll.setLooping (true);
                                const bool on = roll.isLooping() && roll.getLoopFrom() == 0.0 && roll.getLoopTo() == 8.0;
                                roll.setLoopRange (4.0, 12.0);
                                roll.setCue (20.0);
                                roll.togglePlay();
                                const double at = proc.sketch.getPosition();
                                roll.togglePlay();
                                roll.setLooping (false);
                                check (on && at >= 4.0 && at < 12.0 && ! roll.isLooping(),
                                       "the piano roll's LOOP: two bars from the playhead's bar; moved to bars 2 and 3, PLAY starts there (" + juce::String (at, 2) + ")");
                            }
                            // the playhead: shown while stopped, PLAY starts there; a paste goes there and names its chords
                            roll.setCue (8.0);
                            roll.togglePlay();
                            const bool fromCue = proc.sketch.getPosition() >= 8.0 - 1e-6;
                            roll.togglePlay();
                            {
                                // (an Em chord on the clipboard, as if copied from another section; bar 4 says G)
                                ss::NoteClip gClip;
                                gClip.notes = { { 0.0, 4.0, 40, 90 }, { 0.0, 4.0, 43, 90 }, { 0.0, 4.0, 47, 90 } };
                                proc.noteClip = gClip;
                            }
                            roll.setCue (12.0);
                            roll.pasteHere();
                            const auto namedNow = ss::chordsByBeat (plan, proc.song.arrangement.sections[(size_t) sec]);
                            check (fromCue && std::abs (roll.getCue() - 16.0) < 1e-6 && namedNow.size() > 12 && namedNow[12].name == "Em",
                                   "the playhead: PLAY starts from it (bar 3), a paste goes there (an Em chord on bar 4), the strip says Em there, and the "
                                   "playhead moves to the end of the paste");
                            check (moved && proc.song.arrangement.sections[(size_t) sec].beatChords.count (free) == 0,
                                   "Put in a chord, Am, on that beat: A C E in the keys you can see, in place of the C; No chord change here takes the name away");
                        }
                        if (name == "piano-roll-keyboard")
                        {
                            // RECORD and STEP INPUT on the bass, from a (pretend) MIDI keyboard
                            const auto before2 = pe.notes().size();
                            proc.setMetronome (false);
                            roll.toggleRecord();
                            const bool rec = roll.isRecording() && proc.isSketchPlaying (SongSavantProcessor::SketchMode::section);
                            roll.keyEvent (45, 100, 1.0);                // A1 held from beat 1...
                            roll.keyEvent (45, 0, 2.5);                  // ... to 2.5
                            roll.keyEvent (52, 90, 3.0);
                            roll.toggleRecord();                         // stopped with E1 still down: it ends where it got to
                            bool found = false;
                            for (auto& n : pe.notes()) found = found || (n.n.note == 45 && std::abs (n.n.start - 1.0) < 1e-6 && std::abs (n.n.length - 1.5) < 1e-6);
                            check (rec && ! roll.isRecording() && found && pe.notes().size() == before2 + 2 && ! proc.isSketchPlaying (SongSavantProcessor::SketchMode::section),
                                   "RECORD: the section plays, the notes you play go in where you played them; RECORD again stops");
                            pe.undo();
                            roll.edited();
                            check (pe.notes().size() == before2, "UNDO takes the whole take back");
                            roll.setStepInput (true);
                            pe.snap = 0.5;
                            roll.setStepCursor (4.0);
                            roll.keyEvent (61, 100, -1000.0);
                            roll.keyEvent (66, 100, -1000.0);            // a chord: two keys together
                            roll.keyEvent (61, 0, -1000.0);
                            const bool waits = pe.notes().size() == before2;   // (it goes in when every key is let go)
                            roll.keyEvent (66, 0, -1000.0);
                            int at4 = 0;
                            for (auto& n : pe.notes())
                                if ((n.n.note == 61 || n.n.note == 66) && std::abs (n.n.start - 4.0) < 1e-6 && std::abs (n.n.length - 0.5) < 1e-6) ++at4;
                            check (waits && at4 == 2 && std::abs (roll.getStepCursor() - 4.5) < 1e-6,
                                   "STEP INPUT: the keys held together go in at the cursor (as long as the snap), then the cursor moves on");
                            roll.keyEvent (68, 100, -1000.0);
                            roll.keyEvent (68, 0, -1000.0);
                            check (std::abs (roll.getStepCursor() - 5.0) < 1e-6, "the next key goes in a step later");
                            proc.setMetronome (true);
                            roll.updateButtonsForTests();
                        }
                        if (name.startsWith ("piano-roll-tools"))
                        {
                            // the building tools, through the page: open the keys, stamp the bar's chord, strum it
                            v.showPianoRoll ("Keys", roll.getSection());
                            auto& ke = roll.getEditor();
                            ke.clear();
                            roll.edited();
                            ke.lastLength = 4.0;
                            roll.setStamp (true);
                            roll.stampAt (0.0, 62);                       // bar 1 (D): D F# A from D4
                            juce::Array<int> stamped;
                            for (auto& n : ke.notes()) stamped.add (n.n.note);
                            check (ke.notes().size() == 3 && stamped.contains (62) && stamped.contains (66) && stamped.contains (69),
                                   "the stamp places the bar's own chord (D in bar 1)");
                            roll.stampAt (4.0, 61);                       // bar 2 (A): A from the A below
                            roll.shape (1, 1);                            // strum the selected chord, gently
                            bool strummed = false;
                            for (auto& n : ke.notes()) strummed = strummed || (n.selected && n.n.start > 4.001);
                            check (ke.notes().size() == 6 && strummed, "STRUM spreads the chord just stamped");
                            roll.pickStampChord (2);                      // the song's second chord, from the chips
                            roll.stampAt (8.0, 64);
                            check (ke.notes().size() == 9 && roll.numStampChords() >= 3, "a chord from the chips");
                            ke.selectNone();
                            roll.shape (2, 2);                            // arpeggiate everything in 16ths
                            check (ke.notes().size() > 30, "ARPEGGIATE breaks every chord up (" + juce::String ((int) ke.notes().size()) + " notes)");
                            roll.shape (3, 1);
                            roll.setStamp (false);
                            check (proc.song.isMine (roll.getSection(), "Keys"), "the keys are yours, with every tool kept with the song");
                            const auto before2 = ke.pattern();
                            roll.newIdea();
                            check (ke.pattern().notes.size() > 0 && ! (ke.pattern() == before2) && ke.canUndo(), "A NEW IDEA FOR THIS PART: another take (undo brings yours back)");
                            ke.undo();
                            roll.edited();
                            ke.selectBox (4.0, 8.0, 0, 127, false);
                        }
                        if (name == "arrange-yours" || name == "song-yours")
                        {
                            roll.makeDifferent (ss::sectionsUsing (a, "Bass", "Chorus").back());
                            v.showPage (name == "arrange-yours" ? 5 : 0);
                            if (name == "arrange-yours") v.getArrange().refresh();
                            check (! roll.isVisible(), "DONE: back to the page");
                            if (name == "arrange-yours")
                            {
                                const auto bit = v.getArrange().writeBit (roll.getSection(), 1);
                                check (bit.existsAsFile() && bit.getFileName().contains ("Bass - Chorus (bar"), "one box drags as MIDI: " + bit.getFileName());
                            }
                        }
                    }
                    if (name.startsWith ("piano-roll-drums"))
                    {
                        // the drum card's EDIT: the drums by name; then a Groove Grabber pattern dropped on bar 3
                        auto& v = e->getView();
                        const bool opened = v.showPianoRoll ("Drums", -1);
                        auto& roll = v.getPianoRoll();
                        auto& de = roll.getEditor();
                        bool byDrum = ! de.notes().empty();
                        const auto& shownRows = de.getRows();
                        for (auto& n : de.notes())
                            byDrum = byDrum && ss::laneName (n.n.note).isNotEmpty()
                                     && std::find (shownRows.begin(), shownRows.end(), n.n.note) != shownRows.end();
                        check (opened && roll.isDrums() && shownRows.size() >= ss::drumLanes().size() && byDrum,
                               "the drums open in the piano roll, a row per drum, every hit on a row shown (" + juce::String ((int) de.notes().size()) + " hits)");
                        const auto pads = ss::grooveGrabberDrums();
                        std::vector<ss::PatternNote> groove;
                        for (int k = 0; k < 8; ++k) groove.push_back ({ k * 0.5, 0.25, 42, k % 2 == 0 ? 100 : 70 });
                        for (double b : { 0.0, 2.5 }) groove.push_back ({ b, 0.25, 36, 110 });
                        groove.push_back ({ 0.0, 0.5, 52, 100 });
                        groove.push_back ({ 1.0, 0.25, 38, 110 });
                        groove.push_back ({ 3.0, 0.25, 38, 110 });
                        const auto f = ss::paths::tempDir().getChildFile ("tests/Dropped groove.mid");
                        f.getParentDirectory().createDirectory();
                        ss::writeMidiFile (proc.song.partsPlan(), { ss::NamedPart { "Groove", ss::sequenceFromNotes (groove), ss::drumTag (pads) } }, f, {}, 1);
                        const bool dropped = roll.dropFile (f, 8.5);
                        int at808 = 0;
                        for (auto& n : de.notes()) if (n.n.note == 35 && n.n.start >= 8.0 && n.n.start < 12.0) ++at808;
                        check (dropped && at808 == 1 && roll.getStatus().startsWith ("Dropped"), "a Groove Grabber pattern dropped on bar 3, its 808 and all: " + roll.getStatus());
                        check (proc.song.isMine (roll.getSection(), "Drums"), "the drums are yours now");
                        const auto midi = roll.writeMidi();
                        const auto back = ss::readMidiFile (midi);
                        check (back.has_value() && back->drumSource.isNotEmpty(), "the drums' drag tag says which drum map it's on: " + (back.has_value() ? back->drumSource : juce::String()));
                        f.deleteFile();

                        // (1.25.0) a Groove Grabber kit on the drum card: the rows are its own sounds, in its order, with the
                        // key each plays in the DAW, and the drag tag puts each hit on its pad
                        const auto kitDir = ss::paths::tempDir().getChildFile ("tests/gg kits rows");
                        kitDir.deleteRecursively();
                        juce::String slots;
                        for (auto* id : { "kick", "kick2", "808", "snare", "snare2", "clap", "clap2", "rim", "closedhat", "closedhat2", "openhat",
                                          "crash", "ride", "tomlow", "tommid", "tomhigh", "perc1", "perc2", "perc3", "perc4", "fx1", "fx2" })
                            slots << (slots.isEmpty() ? "" : ",") << "\"" << id << "\": {\"path\": \"D:/Samples/" << id << ".wav\"}";
                        const auto kf = kitDir.getChildFile ("Trap/Candle Smoke.ggkit");
                        kf.getParentDirectory().createDirectory();
                        kf.replaceWithText ("{\"format\": \"groove-grabber-kit\", \"name\": \"Candle Smoke\", \"genre\": \"trap\", \"size\": 32, "
                                            "\"slots\": {" + slots + "}}");
                        proc.catalog.setCatalog (ss::withGrooveGrabberKits (*proc.catalog.catalog(), kitDir));
                        const auto cat2 = proc.catalog.catalog();
                        proc.song.moveTo (*cat2);
                        juce::String kitKey;
                        for (auto& snd : cat2->sounds) if (snd.name == "Candle Smoke") kitKey = ss::soundKey (snd);
                        const bool onCard = kitKey.isNotEmpty() && ss::putOnDrumCard (proc.song, *cat2, kitKey) > 0;
                        v.showPianoRoll ("Drums", roll.getSection());
                        const auto& rowsNow = roll.getEditor().getRows();
                        juce::StringArray shown;
                        for (int n : rowsNow) shown.add (ss::laneId (n));
                        check (onCard && rowsNow.size() >= 22 && shown[0] == "kick" && shown[1] == "kick2" && shown[2] == "808" && shown[4] == "snare2"
                                   && shown.contains ("perc4") && shown.contains ("fx2") && ! shown.contains ("ride2") && ! shown.contains ("pedalhat"),
                               "a Groove Grabber kit on the drum card: the rows are its own sounds, in its order: " + shown.joinIntoString (","));
                        {
                            auto& de2 = roll.getEditor();
                            de2.selectNone();
                            const auto kick2 = ss::laneNote ("kick2");
                            de2.addNote (0.5, kick2);
                            roll.edited();
                            const auto out = ss::readMidiFile (roll.writeMidi());
                            bool on58 = false;
                            if (out) for (auto& n : out->notes) on58 = on58 || n.note == 58;
                            check (on58 && out->drumSource == "Groove Grabber's pads", "a Kick 2 hit drags out on Groove Grabber's Kick 2 pad (A#2, 58)");
                        }
                        {
                            // (1.26.0) each drum on its own DAW track: a drum's name pressed and dragged out (6 px) is a MIDI file
                            // of just its hits; Shift-click (Ctrl-click) lights names up, and dragging a lit one takes them all
                            auto& de3 = roll.getEditor();
                            auto& grid = roll.getGridForTests();
                            const int kick = ss::laneNote ("kick"), snare = ss::laneNote ("snare"), clap = ss::laneNote ("clap");
                            for (auto [beat, lane] : { std::pair<double, int> { 0.0, kick }, { 1.0, snare }, { 3.0, snare }, { 3.0, clap } })
                                if (de3.noteAt (beat, lane) < 0) de3.addNote (beat, lane);
                            roll.edited();
                            auto padsIn = [] (const juce::File& f)
                            {
                                std::multiset<int> out;
                                if (const auto m = ss::readMidiFile (f)) for (auto& n : m->notes) out.insert (n.note);
                                return out;
                            };
                            const auto all = padsIn (roll.writeMidi());
                            auto onPads = [&all] (std::initializer_list<int> pads)
                            {
                                std::multiset<int> out;
                                for (int n : all) if (std::find (pads.begin(), pads.end(), n) != pads.end()) out.insert (n);
                                return out;
                            };
                            juce::File got;
                            roll.onDragOutForTests = [&got] (const juce::File& f) { got = f; };
                            juce::Point<float> downAt;
                            auto mouse = [&] (int kind, juce::Point<float> at, juce::ModifierKeys mods)
                            {
                                if (kind == 0) downAt = at;
                                const auto now = juce::Time::getCurrentTime();
                                juce::MouseEvent me (juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                     &grid, &grid, now, downAt, now, 1, kind == 1);
                                if (kind == 0) grid.mouseDown (me);
                                else if (kind == 1) grid.mouseDrag (me);
                                else grid.mouseUp (me);
                            };
                            const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                            auto dragName = [&] (int lane)
                            {
                                got = juce::File();
                                const auto at = roll.gridDrumNamePoint (lane);
                                mouse (0, at, left);
                                mouse (1, at.translated (3.0f, 0.0f), left);           // (not yet: a click can wobble)
                                const bool early = got != juce::File();
                                mouse (1, at.translated (12.0f, 2.0f), left);
                                mouse (2, at.translated (12.0f, 2.0f), left);
                                return early ? juce::File() : got;
                            };
                            auto click = [&] (int lane, juce::ModifierKeys mods)
                            {
                                const auto at = roll.gridDrumNamePoint (lane);
                                mouse (0, at, mods);
                                mouse (2, at, mods);
                            };
                            const auto kickFile = dragName (kick);
                            const auto kickBack = ss::readMidiFile (kickFile);
                            check (kickFile.getFileName().contains (" - Kick ") && kickFile.getFileName().endsWith (" BPM.mid") && padsIn (kickFile) == onPads ({ 36 })
                                       && kickBack.has_value() && kickBack->drumSource == "Groove Grabber's pads",
                                   "the Kick's name dragged out: just the kick's hits, on its pad, with the drum map's text: " + kickFile.getFileName());
                            click (snare, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier));
                            click (clap, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier));
                            const bool bothLit = roll.getLitDrums() == std::vector<int> { snare, clap };
                            const auto pair = dragName (clap);
                            check (bothLit && pair.getFileName().contains (" - Snare + Clap ") && padsIn (pair) == onPads ({ 38, 39 }),
                                   "Shift-click the Snare and Ctrl-click the Clap: both lit; dragging the Clap takes both: " + pair.getFileName());
                            // (1.26.1) let go over Song Savant's own window: the file isn't taken back in (dropped on the drum
                            // roll it would paste just those drums over the rest), while it's dragged and for 5 seconds after
                            {
                                namespace dragout = ss::ui::dragout;
                                const auto before = padsIn (roll.writeMidi());
                                const auto mid = roll.getGridForTests().getBounds().getCentre();
                                const bool ignored = ! roll.isInterestedInFileDrag ({ pair.getFullPathName() });
                                roll.filesDropped ({ pair.getFullPathName() }, mid.x, mid.y);
                                const bool unchanged = padsIn (roll.writeMidi()) == before;
                                const auto outside = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SS drop test.mid");
                                pair.copyFileTo (outside);
                                const bool othersDrop = roll.isInterestedInFileDrag ({ outside.getFullPathName() });
                                dragout::ended (pair);
                                const bool justAfter = ! roll.isInterestedInFileDrag ({ pair.getFullPathName() });
                                dragout::starting (kickFile);
                                dragout::ended (kickFile, juce::Time::getMillisecondCounter() - 6000);
                                const bool later = roll.isInterestedInFileDrag ({ kickFile.getFullPathName() });
                                outside.deleteFile();
                                check (ignored && unchanged && othersDrop && justAfter && later,
                                       juce::String ("a drum dragged out and let go over Song Savant itself: not taken back in (ignored ")
                                           + (ignored ? "yes" : "no") + ", pattern unchanged " + (unchanged ? "yes" : "no") + ", another file drops "
                                           + (othersDrop ? "yes" : "no") + ", ignored just after " + (justAfter ? "yes" : "no") + ", drops again after 5 s "
                                           + (later ? "yes" : "no") + ")");
                            }
                            const auto unlit = dragName (kick);
                            check (padsIn (unlit) == onPads ({ 36 }) && roll.getLitDrums().size() == 2, "a name that isn't lit drags just its own drum");
                            de3.addNote (2.0, kick);
                            roll.edited();
                            click (clap, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier));
                            check (roll.getLitDrums() == std::vector<int> { snare }, "lit names stay lit through an edit; Shift-click again: not lit");
                            // a plain click only plays it (no file, nothing lit)
                            got = juce::File();
                            click (kick, left);
                            check (got == juce::File() && roll.getLitDrums() == std::vector<int> { snare }, "a plain click on a name: you hear it, nothing more");
                            // a drum with no hits: nothing to drag, and the line along the bottom says so
                            const int fx2 = ss::laneNote ("fx2");
                            for (int i = (int) de3.notes().size(); --i >= 0;) if (de3.notes()[(size_t) i].n.note == fx2) de3.erase (i);
                            roll.edited();
                            const auto none = dragName (fx2);
                            check (none == juce::File() && roll.getStatus().startsWith ("Nothing to drag: FX 2 has no hits"),
                                   "a drum with no hits: nothing dragged: " + roll.getStatus());
                            // the DRAG tag set to every section: a name drags that drum through the song, each section in its place
                            roll.dragEverySection (true);
                            const auto song = dragName (kick);
                            std::multiset<int> songKicks;
                            for (int n : padsIn (roll.writeChosen())) if (n == 36) songKicks.insert (n);
                            check (roll.dragsChosen() && song.getFileName().contains (" sections - Kick ") && ! songKicks.empty() && padsIn (song) == songKicks,
                                   "the DRAG tag on every section: the Kick's name drags the kick through the song (" + juce::String ((int) songKicks.size())
                                       + " hits): " + song.getFileName());
                            roll.setDragSections ({});
                            roll.onDragOutForTests = nullptr;
                            // ARRANGE's drums menu, "Each drum on its own DAW track...": the drum roll, its names taking the whole song
                            v.showPage (5);
                            {
                                // (1.26.1) ARRANGE's map doesn't take Song Savant's own drags back in either, but a box dragged
                                // onto another box still copies it there
                                namespace dragout = ss::ui::dragout;
                                auto& map = v.getArrange().getGrid();
                                const auto own = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SS map drop test.mid");
                                kickFile.copyFileTo (own);
                                const bool mapTakes = map.isInterestedInFileDrag ({ own.getFullPathName() });
                                dragout::starting (own);
                                const bool mapIgnores = ! map.isInterestedInFileDrag ({ own.getFullPathName() });
                                map.boxOut = own;
                                const bool boxCopies = map.isInterestedInFileDrag ({ own.getFullPathName() });
                                map.boxOut = juce::File();
                                dragout::ended (own, juce::Time::getMillisecondCounter() - 6000);
                                own.deleteFile();
                                check (mapTakes && mapIgnores && boxCopies,
                                       juce::String ("ARRANGE: a MIDI file drops on the map ") + (mapTakes ? "yes" : "no") + ", its own drag doesn't "
                                           + (mapIgnores ? "yes" : "no") + ", a box dragged onto another still copies " + (boxCopies ? "yes" : "no"));
                            }
                            if (v.getArrange().onDrumsOneByOne) v.getArrange().onDrumsOneByOne ("Drums");
                            check (roll.isVisible() && roll.isDrums() && roll.dragsChosen() && roll.getStatus().startsWith ("The whole song, one drum at a time")
                                       && roll.getLitDrums() == std::vector<int> { snare },
                                   "ARRANGE's drums menu, Each drum on its own DAW track: the drum roll, its names dragging the whole song: " + roll.getStatus());
                        }
                        kitDir.deleteRecursively();
                    }
                    if (name == "arrange-moving")
                    {
                        // ARRANGE: drag a section to another place, add and delete sections; UNDO and REDO each step
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        auto xml = [] (const ss::Arrangement& a) { return a.toXml()->toString(); };
                        const auto start = ar.getArrangement();
                        const auto n = start.sections.size();
                        ar.moveSectionTo (1, 3);                                  // the first hook, after the first verse
                        const bool moved = ar.getArrangement().sections[1].name == "Verse" && ar.getArrangement().sections[2].name == "Hook";
                        ar.addSectionAt (5, "Bridge");
                        ar.addSectionAt (0, "Verse");
                        const bool added = ar.getArrangement().sections.size() == n + 2 && ar.getArrangement().sections[6].name == "Bridge"
                                           && ar.getArrangement().sections[0].name == "Verse";
                        ar.deleteSection ((int) ar.getArrangement().sections.size() - 1);
                        const auto edited = xml (ar.getArrangement());
                        const bool deleted = ar.getArrangement().sections.size() == n + 1 && ar.getArrangement().sections.back().name == "Hook";
                        for (int i = 0; i < 4; ++i) ar.undo();
                        const bool undone = xml (ar.getArrangement()) == xml (start) && ! ar.canUndo() && ar.canRedo();
                        for (int i = 0; i < 4; ++i) ar.redo();
                        const bool redone = xml (ar.getArrangement()) == edited && ! ar.canRedo() && ar.canUndo();
                        check (moved && added && deleted && undone && redone,
                               "ARRANGE: a section moved, sections added and deleted; UNDO takes each back, REDO puts it back");
                        // bars added to a section and taken off (every part goes with it); one step each
                        const int bars0 = ar.getArrangement().sections[1].bars;
                        ar.changeBars (1, 1);
                        const int more = ar.getArrangement().sections[1].bars;
                        ar.changeBars (1, -4);
                        const int fewer = ar.getArrangement().sections[1].bars;
                        ar.changeBars (1, -999);                                   // (never below a bar)
                        const int least = ar.getArrangement().sections[1].bars;
                        ar.undo();
                        ar.undo();
                        ar.undo();
                        check (more == bars0 + 1 && fewer == bars0 - 3 && least == 1 && ar.getArrangement().sections[1].bars == bars0,
                               "ARRANGE: bars added and removed (" + juce::String (bars0) + " -> " + juce::String (more) + " -> " + juce::String (fewer)
                               + " -> " + juce::String (least) + "), and UNDO puts the length back");
                        // the map shows where a dragged section lands: the place between sections nearest the mouse
                        auto& grid = ar.getGrid();
                        ar.resized();
                        const int gap = grid.gapAt (grid.xAt (4.0 * 41.0) + 1.0f);  // just past the start of bar 42
                        check (gap >= 0 && gap <= (int) ar.getArrangement().sections.size(), "dragging a section: it lands between sections (" + juce::String (gap) + ")");
                        grid.showMove (2, 5, grid.xAt (4.0 * 50.0));
                    }
                    if (name == "arrange-blank")
                    {
                        auto& v = e->getView();
                        auto& sp = v.getSong();
                        // NOT IN MY LIBRARY on the selected card: the next choice takes its place, and it isn't suggested again
                        {
                            const auto* palette = proc.song.currentPalette();
                            const auto cat = proc.catalog.catalog();
                            const int before = palette != nullptr && ! palette->slots.empty() ? palette->slots.front().current().sound : -1;
                            sp.hideSelected();
                            const int after = palette != nullptr ? palette->slots.front().current().sound : -1;
                            const bool hid = before >= 0 && cat != nullptr && ss::hidden::isHidden (cat->sounds[(size_t) before]) && after != before;
                            if (before >= 0 && cat != nullptr) ss::hidden::show (cat->sounds[(size_t) before]);
                            check (hid, "the SONG page's NOT IN MY LIBRARY: the card moves on to the next choice and remembers");
                        }
                        // BLANK SONG: ARRANGE, with one empty section; add your own; your own chords and notes in the piano roll
                        v.getSong().onBlankSong();
                        auto& ar = v.getArrange();
                        ar.refresh();
                        const bool blank = ar.isVisible() && proc.song.songShape == ss::SongShape::blank && ar.getArrangement().sections.size() == 1;
                        ar.addSectionAt (1, "Hook");
                        ar.addSectionAt (0, "Intro");
                        ar.changeBars (0, -4);
                        const bool shaped = ar.getArrangement().sections.size() == 3 && ar.getArrangement().sections[2].name == "Hook"
                                            && ar.getArrangement().sections[0].bars == 4;
                        const bool opened = v.showPianoRoll ("Bass", 2);
                        auto& roll = v.getPianoRoll();
                        const bool emptyGrid = opened && roll.getEditor().notes().empty();
                        roll.pickChord (0, "Dm");
                        roll.pickChord (1, "Bb");
                        roll.getEditor().addNote (0.0, 38);
                        roll.getEditor().addNote (4.0, 46);
                        roll.edited();
                        const auto chords = ss::sectionChords (proc.song.partsPlan(), proc.song.arrangement.sections[2]);
                        const bool ownChords = chords.size() >= 2 && chords[0].name == "Dm" && chords[1].name == "Bb";
                        const bool wrote = proc.song.isMine (2, "Bass") && proc.song.arrangement.sections[2].modeFor ("Bass") == "on";
                        {
                            // (a picture of the piano roll here, before going back to ARRANGE)
                            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                            auto f = dir.getChildFile ("piano-roll-blank.png");
                            f.deleteFile();
                            juce::FileOutputStream out (f);
                            juce::PNGImageFormat png;
                            check (out.openedOk() && png.writeImageToStream (img, out), "wrote piano-roll-blank.png");
                        }
                        {
                            // TYPE A CHORD: an R&B progression typed in, one bar each, repeated to the end; the notes as typed
                            const auto plan = proc.song.partsPlan();
                            const int hookBars = proc.song.arrangement.sections[2].bars;
                            roll.showTypeChords (0);
                            auto& tp = roll.getTypeChordsPanel();
                            const bool typeOpen = tp.isVisible() && tp.isOpen();
                            tp.box.setText ("Fm9 Bb13 Cxyz", false);
                            tp.finish (true);
                            const bool refused = tp.isOpen() && tp.getProblem().contains ("Cxyz") && ! proc.song.arrangement.sections[2].chords.contains ("Fm9");
                            {
                                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                                auto f = dir.getChildFile ("piano-roll-type-chord.png");
                                f.deleteFile();
                                juce::FileOutputStream out (f);
                                juce::PNGImageFormat png;
                                check (out.openedOk() && png.writeImageToStream (img, out), "wrote piano-roll-type-chord.png");
                            }
                            roll.setPutsOneNote (false);
                            tp.box.setText ("Fm9 Bb13 EbMaj9 Cm9", false);
                            tp.setRepeat (true);
                            tp.finish (true);
                            const auto typed = ss::sectionChords (plan, proc.song.arrangement.sections[2]);
                            const char* want[] = { "Fm9", "Bb13", "Ebmaj9", "Cm9" };
                            bool asTyped = ! tp.isOpen() && (int) typed.size() == hookBars;
                            for (size_t i = 0; i < typed.size(); ++i) asTyped = asTyped && typed[i].name == want[i % 4];
                            auto notesAt = [&roll] (double beat)
                            {
                                std::set<int> pcs;
                                for (auto& n : roll.getEditor().notes()) if (std::abs (n.n.start - beat) < 1.0e-6) pcs.insert (n.n.note % 12);
                                return pcs;
                            };
                            const bool fm9 = notesAt (0.0) == std::set<int> { 5, 8, 0, 3, 7 };          // F Ab C Eb G
                            const bool bb13 = notesAt (4.0) == std::set<int> { 10, 2, 8, 0, 7 };        // Bb D Ab C G (the 5th makes room)
                            const bool ebmaj9 = notesAt (8.0) == std::set<int> { 3, 7, 10, 2, 5 };      // Eb G Bb D F
                            // typed over a bar with a chord halfway through it: that chord goes (the whole bar is what you typed)
                            roll.pickChordAt (10, "D#maj7");
                            const bool midThere = proc.song.arrangement.sections[2].beatChords.count (10) == 1;
                            tp.setRepeat (false);
                            roll.showTypeChords (8);
                            tp.box.setText ("Ebmaj9 Cm9", false);
                            tp.finish (true);
                            const auto& hook = proc.song.arrangement.sections[2];
                            bool noSharps = true;
                            for (auto& [b, name] : hook.beatChords) noSharps = noSharps && ! name.contains ("#");
                            for (auto& name : hook.chords) noSharps = noSharps && ! name.contains ("#");
                            check (midThere && hook.beatChords.count (10) == 0 && hook.chords[2] == "Ebmaj9" && hook.chords[3] == "Cm9" && noSharps,
                                   "chords typed over a bar with a chord halfway through it: that one goes, in the order typed, "
                                   "and nothing is renamed with sharps (" + hook.chords.joinIntoString (" ") + ")");
                            // the owner's last bar: Cm9 for a beat, Dm7b5 for a beat, Bb7 for two
                            roll.showTypeChords (16);
                            tp.box.setText ("Fm9, Bb13, Ebmaj9, Cm9 (1 beat), Dm7b5 (1 beat). Bb7 (2 beats)", false);
                            tp.finish (true);
                            const auto& hook2 = proc.song.arrangement.sections[2];
                            const auto byBeat = ss::chordsByBeat (proc.song.partsPlan(), hook2);
                            const bool lastBar = ! tp.isOpen() && byBeat.size() == 32 && byBeat[16].name == "Fm9" && byBeat[20].name == "Bb13"
                                                 && byBeat[24].name == "Ebmaj9" && byBeat[28].name == "Cm9" && byBeat[29].name == "Dm7b5"
                                                 && byBeat[30].name == "Bb7" && byBeat[31].name == "Bb7";
                            check (lastBar, "typed with beats: bar 8 is Cm9 (beat 1), Dm7b5 (beat 2), Bb7 (beats 3 and 4)");
                            {
                                // (1.27.0) note lengths: C for an 8th, G for a beat, Am for an 8th, in bar 7; the notes go in on
                                // the 16ths, the strip shows them, and a triplet is refused with what to type
                                roll.setPutsOneNote (false);
                                roll.showTypeChords (24);
                                tp.box.setText ("C (1/8) G (1/4) Am (1/8)", false);
                                tp.finish (true);
                                const auto said = roll.getStatus();
                                const auto& hook3 = proc.song.arrangement.sections[2];
                                const auto bySteps = ss::chordsByStep (proc.song.partsPlan(), hook3);
                                std::map<double, double> starts;                 // where the notes in bar 7 start, and how long
                                for (auto& n : roll.getEditor().notes())
                                    if (n.n.start >= 24.0 - 1e-6 && n.n.start < 28.0) starts[n.n.start] = juce::jmax (starts[n.n.start], n.n.length);
                                const bool steps = bySteps[96].name == "C" && bySteps[97].name == "C" && bySteps[98].name == "G" && bySteps[101].name == "G"
                                                   && bySteps[102].name == "Am" && bySteps[111].name == "Am" && hook3.stepChords.count (98) == 1
                                                   && hook3.stepChords.count (102) == 1;
                                const bool notes = starts.count (24.0) == 1 && starts.count (24.5) == 1 && starts.count (25.5) == 1
                                                   && std::abs (starts[24.0] - 0.5) < 1e-6 && std::abs (starts[24.5] - 1.0) < 1e-6;
                                check (! tp.isOpen() && steps && notes && said.startsWith ("C (an 8th) G (1 beat) Am (an 8th) in the Hook from bar 7"),
                                       "typed with note lengths: C (1/8) G (1/4) Am (1/8): on the 16ths, notes and strip (" + said + ")");
                                {
                                    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                                    auto f = dir.getChildFile ("piano-roll-note-lengths.png");
                                    f.deleteFile();
                                    juce::FileOutputStream out (f);
                                    juce::PNGImageFormat png;
                                    check (out.openedOk() && png.writeImageToStream (img, out), "wrote piano-roll-note-lengths.png");
                                }
                                roll.showTypeChords (24);
                                tp.box.setText ("C (1/12) G", false);
                                tp.finish (true);
                                check (tp.isOpen() && tp.getProblem().startsWith ("Song Savant can't place (1/12)") && hook3.stepChords.count (98) == 1,
                                       "a triplet length is refused, with what to type: " + tp.getProblem());
                                tp.finish (false);
                                roll.showTypeChords (24);                        // (bar 7 back as it was: Ebmaj9)
                                tp.box.setText ("Ebmaj9", false);
                                tp.finish (true);
                            }
                            check (typeOpen && refused && asTyped && fm9 && bb13 && ebmaj9,
                                   "TYPE A CHORD: Cxyz is refused and nothing changes; Fm9 Bb13 EbMaj9 Cm9 goes in one bar each, repeated, and "
                                   "plays its 9ths and 13ths (" + juce::String ((int) typeOpen) + juce::String ((int) refused) + juce::String ((int) asTyped)
                                   + juce::String ((int) fm9) + juce::String ((int) bb13) + juce::String ((int) ebmaj9) + ")");
                            {
                                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                                auto f = dir.getChildFile ("piano-roll-typed-chords.png");
                                f.deleteFile();
                                juce::FileOutputStream out (f);
                                juce::PNGImageFormat png;
                                check (out.openedOk() && png.writeImageToStream (img, out), "wrote piano-roll-typed-chords.png");
                            }
                            {
                                // (1.25.0) a song with no key given: PUT IN says which key the chords are in
                                const auto words = proc.song.form.description;
                                proc.song.form.description = "trap 142 BPM";
                                const auto picked = proc.song.partsPlan();
                                roll.showTypeChords (0);
                                tp.box.setText ("Fm9 Bb13 Ebmaj9 Cm9", false);
                                tp.finish (true);
                                const auto said = roll.getStatus();
                                proc.song.form.description = words;
                                roll.showTypeChords (0);
                                tp.box.setText ("Fm9 Bb13 Ebmaj9 Cm9", false);
                                tp.finish (true);
                                check (! picked.keyGiven && picked.key != 3
                                           && said.contains ("They're in Eb Major; the song is in " + picked.keyText() + " (Song Savant's pick): set Key on the SONG page.")
                                           && ! roll.getStatus().contains ("They're in"),
                                       "no key given: PUT IN says the chords' key and where to set it (" + said + "); with a key given, it doesn't");
                            }
                            // START OVER: the chords picked cleared, and this part's notes
                            roll.clearChordsAndNotes();
                            const bool cleared = ! ss::hasOwnChords (proc.song.arrangement, 2) && roll.getEditor().notes().empty()
                                                 && ss::sectionChords (plan, proc.song.arrangement.sections[2]).front().name != "Fm9";
                            roll.getEditor().undo();
                            roll.edited();
                            const bool undone = ! roll.getEditor().notes().empty();
                            check (cleared && undone, "START OVER: the chords I picked and this part's notes go (UNDO brings the notes back)");
                            roll.pickChord (0, "Dm");
                            roll.pickChord (1, "Bb");
                        }
                        roll.onDone();
                        v.showPage (5);
                        ar.refresh();
                        check (blank && shaped && emptyGrid && ownChords && wrote,
                               "BLANK SONG: one empty section; sections added; an empty grid; your own chords (Dm, Bb) and notes; the bass comes in");
                    }
                    if (name == "arrange-bars")
                    {
                        // a section's length typed in: its menu's "Type the number of bars...", one step for UNDO
                        auto& ar = e->getView().getArrange();
                        ar.resized();
                        const int bars0 = ar.getArrangement().sections[1].bars;
                        ar.typeBars (1, ar.getLocalArea (&ar.getGrid(), juce::Rectangle<int> ((int) ar.getGrid().sectionX (1), 0, 180, 56)));
                        auto& prompt = ar.getBarsPrompt();
                        const bool opened = prompt.isVisible() && prompt.isOpen() && prompt.box.getText() == juce::String (bars0);
                        prompt.box.setText ("12", false);
                        prompt.finish (true);
                        const int typed = ar.getArrangement().sections[1].bars;
                        ar.typeBars (1, { 300, 200, 180, 56 });
                        prompt.box.setText ("99", false);
                        prompt.finish (true);
                        const int capped = ar.getArrangement().sections[1].bars;
                        ar.typeBars (1, { 300, 200, 180, 56 });
                        prompt.box.setText ("3", false);
                        prompt.finish (false);                                    // Escape: never mind
                        const int kept = ar.getArrangement().sections[1].bars;
                        ar.undo();
                        ar.undo();
                        check (opened && typed == 12 && capped == 64 && kept == 64 && ar.getArrangement().sections[1].bars == bars0 && ! prompt.isVisible(),
                               "ARRANGE: a section's bars typed in (" + juce::String (bars0) + " -> " + juce::String (typed) + "), never past 64, Escape changes nothing, UNDO");
                        // "Copy its chords to...": the first section's chords to the hooks (one UNDO step)
                        {
                            const auto plan = proc.song.partsPlan();
                            const auto first = ar.getArrangement().sections[0].name;
                            juce::String other;
                            for (auto& sx : ar.getArrangement().sections) if (sx.name != first && other.isEmpty()) other = sx.name;
                            ar.copyChords (0, { 300, 200, 180, 56 });
                            auto& panel = ar.getCopyChordsPanel();
                            const bool shown = panel.isVisible() && panel.isOpen();
                            panel.tick (other, true);
                            panel.finish (true);
                            juce::StringArray want, got;
                            for (auto& c : ss::sectionChords (plan, ar.getArrangement().sections[0])) want.add (c.name);
                            int otherIdx = -1;
                            for (size_t i = 0; i < ar.getArrangement().sections.size() && otherIdx < 0; ++i) if (ar.getArrangement().sections[i].name == other) otherIdx = (int) i;
                            for (auto& c : ss::sectionChords (plan, ar.getArrangement().sections[(size_t) otherIdx])) got.add (c.name);
                            const bool same = got.size() > 0 && got[0] == want[0] && (want.size() < 2 || got.size() < 2 || got[1] == want[1]);
                            ar.undo();
                            check (shown && same && ! panel.isVisible() && ! ss::hasOwnChords (ar.getArrangement(), otherIdx),
                                   "ARRANGE: Copy its chords to... the " + other + ": it has the " + first + "'s chords (" + got.joinIntoString (" ") + "); UNDO takes them back");
                        }
                        // (the picture: the box open on the first verse)
                        ar.typeBars (1, ar.getLocalArea (&ar.getGrid(), juce::Rectangle<int> ((int) ar.getGrid().sectionX (1), 0, 180, 56)));
                        prompt.box.setText ("16", false);
                    }
                    if (name == "arrange-mix")
                    {
                        // M and S on the tracks; LOOP (a section's, by its menu); all kept with the song
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        ar.toggleMute (1);
                        ar.toggleSolo (2);
                        ar.toggleSolo (3);
                        const bool mixed = proc.song.mutedParts.size() == 1 && proc.song.soloedParts.size() == 2
                                           && ! ar.getGrid().partHeard (1) && ar.getGrid().partHeard (2) && ! ar.getGrid().partHeard (0);
                        ar.toggleSolo (3);
                        ar.loopSection (2);
                        double start = 0.0;
                        for (int i = 0; i < 2; ++i) start += proc.song.arrangement.sections[(size_t) i].bars * 4.0;
                        const bool looped = proc.song.looping && std::abs (proc.song.loopFrom - start) < 1e-6
                                            && std::abs (proc.song.loopTo - start - proc.song.arrangement.sections[2].bars * 4.0) < 1e-6;
                        proc.songPlay();
                        const bool fromLoop = proc.songPosition() >= start - 1e-6;
                        proc.songStop();
                        ss::SongSession back;
                        back.fromXml (*proc.song.toXml());
                        check (mixed && looped && fromLoop && back.mutedParts == proc.song.mutedParts && back.soloedParts == proc.song.soloedParts
                                   && back.looping && std::abs (back.loopTo - proc.song.loopTo) < 1e-6,
                               "ARRANGE: M mutes a track, S solos (others faint); Loop this section loops it and PLAY starts there; all saved with the song");
                    }
                    if (name == "arrange-solo")
                    {
                        // (the picture: two tracks soloed, the others' M lit softer)
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        ar.toggleSolo (2);
                        ar.toggleSolo (4);
                        check (! ar.getGrid().partHeard (0) && ar.getGrid().partHeard (2) && ar.getGrid().partHeard (4), "S on two tracks: the rest are silent");
                    }
                    if (name == "arrange-add-part")
                    {
                        // + ADD PART: a second lead (its own card of sounds), the map kept; saved; NEW PALETTES keeps it; take it away
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        auto* pal = proc.song.currentPalette();
                        const size_t before = pal != nullptr ? pal->slots.size() : 0;
                        const auto mapBefore = proc.song.arrangement.toXml()->toString();
                        const auto role = ar.addPart ("Lead");
                        pal = proc.song.currentPalette();
                        const ss::PaletteSlot* added = nullptr;
                        if (pal != nullptr) for (auto& sl : pal->slots) if (sl.part.role == role) added = &sl;
                        bool kept = proc.song.arrangement.sections.size() > 0;
                        {
                            // every section and every old part's boxes as they were
                            const auto before2 = ss::Arrangement::fromXml (*juce::parseXML (mapBefore));
                            kept = kept && before2.sections.size() == proc.song.arrangement.sections.size();
                            for (size_t i = 0; kept && i < before2.sections.size(); ++i)
                                for (auto& [r, mode] : before2.sections[i].play) kept = kept && proc.song.arrangement.sections[i].modeFor (r) == mode;
                        }
                        const bool everyPalette = [&] { for (auto& pl : proc.song.palettes) { bool has = false; for (auto& sl : pl.slots) has = has || sl.part.role == role; if (! has) return false; } return true; }();
                        check (role.startsWith ("Lead") && pal != nullptr && pal->slots.size() == before + 1 && added != nullptr && added->pick.isValid()
                                   && kept && everyPalette && ss::partTypeFor (added->part) == ss::PartType::hook,
                               "+ ADD PART: " + role + " joins every palette with sounds from the library (" + juce::String (added != nullptr ? added->numOptions() : 0)
                               + " to choose from); the map is kept");
                        ss::SongSession back;
                        back.fromXml (*proc.song.toXml());
                        const auto cat = proc.catalog.catalog();
                        proc.song.newPalettes (*cat);
                        bool afterNew = false;
                        if (auto* np = proc.song.currentPalette()) for (auto& sl : np->slots) afterNew = afterNew || sl.part.role == role;
                        check (back.addedParts.size() == 1 && back.addedParts[0].role == role && back.addedParts[0].kind == "Lead" && afterNew,
                               "the added part is saved with the song, and NEW PALETTES keeps it");
                        ar.removePart (role);
                        bool gone = true;
                        for (auto& pl : proc.song.palettes) for (auto& sl : pl.slots) gone = gone && sl.part.role != role;
                        check (gone && proc.song.addedParts.empty(), "taken away again: gone from every palette");
                        {
                            // a box dragged onto another: the bass's first hook copied to the pad's verse; drums onto keys: no; UNDO
                            const int hook = 1, verse = 2;
                            int bassI = -1, padI = -1, drumsI = -1;
                            for (size_t k = 0; k < ar.getArrangement().sections.size(); ++k) {}
                            const auto* pl = proc.song.currentPalette();
                            const auto ap = ss::arrangementParts (*pl, cat.get());
                            for (size_t k = 0; k < ap.size(); ++k)
                            {
                                if (ap[k].type == ss::PartType::bass) bassI = (int) k;
                                if (ap[k].type == ss::PartType::pad && padI < 0) padI = (int) k;
                                if (ap[k].type == ss::PartType::drums) drumsI = (int) k;
                            }
                            const auto kit = ss::drumNotesFor (*pl, cat.get());
                            const auto bassHook = proc.song.patternAt (hook, ap[(size_t) bassI], kit).notes;
                            const bool copied = bassI >= 0 && padI >= 0 && ar.copyBox (hook, bassI, verse, padI);
                            const auto padVerse = proc.song.patternAt (verse, ap[(size_t) padI], kit).notes;
                            const bool on = proc.song.arrangement.sections[verse].modeFor (ap[(size_t) padI].role).isNotEmpty();
                            const bool refused = drumsI >= 0 && ! ar.copyBox (hook, drumsI, verse, padI) && ar.getNote().contains ("drums");
                            ar.undo();
                            const bool undone = ! proc.song.isMine (verse, ap[(size_t) padI].role) || proc.song.patternAt (verse, ap[(size_t) padI], kit).notes != padVerse;
                            check (copied && padVerse == bassHook && ! bassHook.empty() && on && refused && undone,
                                   "a box dropped on another: the bass's hook copied to the pad's verse (switched on); drums don't go onto the pad; UNDO takes it back");

                            // (1.27.1) highlighted boxes dragged back onto the map: the bass in the hook and the verse and the drums in
                            // the hook, held on the hook's bass and let go on the hook's pad: the pad gets the bass in both sections,
                            // the drums are left out (they'd land on another part), one UNDO; the drum piano roll won't take it
                            namespace dragout = ss::ui::dragout;
                            auto& grid = ar.getGrid();
                            const auto& bass = ap[(size_t) bassI];
                            const auto& pad = ap[(size_t) padI];
                            const auto bassVerse = proc.song.patternAt (verse, bass, kit).notes;
                            const auto padHookBefore = proc.song.patternAt (hook, pad, kit).notes;
                            const auto padVerseBefore = proc.song.patternAt (verse, pad, kit).notes;
                            const bool bassPlaysBoth = proc.song.arrangement.sections[hook].modeFor (bass.role).isNotEmpty()
                                                       && proc.song.arrangement.sections[verse].modeFor (bass.role).isNotEmpty();
                            juce::File out;
                            ar.onDragOutForTests = [&] (const juce::File& f) { out = f; };
                            grid.picked = { { hook, bassI }, { verse, bassI }, { hook, drumsI } };
                            if (grid.onDragPicked) grid.onDragPicked (hook, bassI);
                            const bool mapTakes = out.existsAsFile() && grid.isInterestedInFileDrag ({ out.getFullPathName() });
                            const bool ours = dragout::isOurs (out.getFullPathName());
                            if (grid.onDropFile) grid.onDropFile (hook, padI, out);
                            const auto said = ar.getNote();
                            const bool both = proc.song.patternAt (hook, pad, kit).notes == bassHook && proc.song.patternAt (verse, pad, kit).notes == bassVerse
                                              && proc.song.arrangement.sections[verse].modeFor (pad.role).isNotEmpty();
                            ar.undo();
                            const bool undoneBoth = proc.song.patternAt (hook, pad, kit).notes == padHookBefore && proc.song.patternAt (verse, pad, kit).notes == padVerseBefore;
                            ar.onDragOutForTests = nullptr;
                            grid.clearPicked();
                            dragout::ended (out, juce::Time::getMillisecondCounter() - 6000);
                            check (bassPlaysBoth && mapTakes && ours && both && said.startsWith ("The " + bass.role + " copied to the " + pad.role + " in 2 sections")
                                       && said.contains ("1 box was left out") && undoneBoth && ! grid.boxOut.exists(),
                                   "highlighted boxes dropped back on the map: the " + bass.role + " in the hook and verse onto the " + pad.role
                                       + ", the drums left out, one UNDO (the map takes its own drag " + (mapTakes ? "yes" : "no") + ", still ours for the drum roll "
                                       + (ours ? "yes" : "no") + "): " + said);
                        }
                        {
                            // delete any part: the style's pad (saved, NEW PALETTES leaves it out), then bring it back in its place
                            juce::String victim;
                            int place = -1;
                            if (auto* pl0 = proc.song.currentPalette())
                                for (size_t k = 0; k < pl0->slots.size(); ++k)
                                    if (ss::partTypeFor (pl0->slots[k].part) == ss::PartType::pad && victim.isEmpty()) { victim = pl0->slots[k].part.role; place = (int) k; }
                            const auto othersBefore = proc.song.arrangement.sections.size();
                            const bool deleted = victim.isNotEmpty() && ar.deletePart (victim);
                            auto has = [&] (const juce::String& r) { if (auto* pl1 = proc.song.currentPalette()) for (auto& sl : pl1->slots) if (sl.part.role == r) return true; return false; };
                            ss::SongSession saved;
                            saved.fromXml (*proc.song.toXml());
                            proc.song.newPalettes (*cat);
                            const bool stillGone = ! has (victim) && saved.deletedParts.contains (victim);
                            ar.bringBackPart (victim);
                            int placeNow = -1;
                            if (auto* pl2 = proc.song.currentPalette())
                                for (size_t k = 0; k < pl2->slots.size(); ++k) if (pl2->slots[k].part.role == victim) placeNow = (int) k;
                            check (deleted && stillGone && placeNow == place && proc.song.deletedParts.isEmpty() && proc.song.arrangement.sections.size() == othersBefore,
                                   "Delete this part: the " + victim + " goes (saved; NEW PALETTES leaves it out; the map stays); brought back in its place");
                            const auto added2 = ar.addPart ("Lead");
                            const bool goneAdded = ar.deletePart (added2) && ! has (added2) && proc.song.addedParts.empty();
                            check (goneAdded, "a part you added, deleted the same way");
                        }
                        ar.addPart ("Strings");                              // (the picture: a strings part added)
                        ar.refresh();
                    }
                    if (name == "arrange-copy-chords")
                    {
                        // (the picture: Copy its chords to..., open on the first hook, one section ticked)
                        {
                            auto& ar = e->getView().getArrange();
                            ar.refresh();
                            // the right button highlights a part's sections; dragging one takes them all, each in its place
                            auto& grid = ar.getGrid();
                            grid.pickPart (1);
                            const int picked = (int) grid.picked.size();
                            int plays = 0;
                            for (auto& sx : ar.getArrangement().sections) if (sx.modeFor ("Bass").isNotEmpty()) ++plays;
                            const auto f = ar.writePicked();
                            const auto back = ss::readMidiFile (f);
                            grid.pickPart (1);                                   // again: none
                            check (picked == plays && plays > 0 && f.existsAsFile() && back.has_value() && grid.picked.empty(),
                                   "ARRANGE: right-click a part's name, all its sections light up (" + juce::String (picked) + "); dragged out together; again: none");
                        }
                        auto& ar = e->getView().getArrange();
                        ar.resized();
                        ar.copyChords (1, ar.getLocalArea (&ar.getGrid(), juce::Rectangle<int> ((int) ar.getGrid().sectionX (1), 0, 180, 56)));
                        ar.getCopyChordsPanel().tick ("Verse", true);
                    }
                    if (name == "arrange-blank-map")
                    {
                        // BLANK MAP: a map of your own from scratch; the song you had waits in the shape box
                        auto& ar = e->getView().getArrange();
                        const auto full = ar.getArrangement().toXml()->toString();
                        ar.blankMap();
                        ar.refresh();
                        const bool blank = proc.song.songShape == ss::SongShape::blank && ar.getArrangement().sections.size() == 1
                                           && ar.getArrangement().sections[0].modeFor ("Bass").isEmpty();
                        ar.addSectionAt (1, "Hook");
                        ar.blankMap();                                            // again: emptied
                        const bool emptied = ar.getArrangement().sections.size() == 1;
                        ar.undo();
                        const bool back = ar.getArrangement().sections.size() == 2;
                        ar.setShape (ss::SongShape::full);
                        ar.refresh();
                        const bool kept = ar.getArrangement().toXml()->toString() == full;
                        ar.setShape (ss::SongShape::blank);
                        ar.refresh();
                        check (blank && emptied && back && kept,
                               "BLANK MAP: one empty section and nothing playing; again empties it (UNDO brings it back); the full song is kept ("
                               + juce::String ((int) blank) + juce::String ((int) emptied) + juce::String ((int) back) + juce::String ((int) kept) + ")");
                    }
                    if (name == "song-drum-map")
                    {
                        // a Groove Grabber kit on the drum card: no drum map needed; a kit from another instrument: MAKE A DRUM MAP
                        auto& v = e->getView();
                        auto& sp = v.getSong();
                        auto* pal = proc.song.currentPalette();
                        const auto cat = proc.catalog.catalog();
                        bool notForNamed = false, offered = false, opened = false, back = false;
                        if (pal != nullptr && cat != nullptr)
                        {
                            auto& drums = pal->slots.front();
                            notForNamed = ss::namesItsPads (cat->sounds[(size_t) drums.current().sound]) && ! sp.drumMapOffered();
                            // another drum kit, one Cubase can't name (a drum plug-in)
                            for (int i = 0; i < drums.numOptions(); ++i)
                            {
                                drums.choice = i;
                                if (! ss::namesItsPads (cat->sounds[(size_t) drums.current().sound])) break;
                            }
                            sp.selectRole (drums.part.role);
                            const auto kitName = cat->sounds[(size_t) drums.current().sound].name;
                            offered = sp.drumMapOffered();
                            sp.makeDrumMap();
                            opened = v.getDrumMaps().isVisible() && v.getDrumMaps().getKitName() == kitName;
                            if (opened)
                            {
                                juce::Image shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                                auto f = dir.getChildFile ("drum-maps-for-kit.png");
                                f.deleteFile();
                                juce::FileOutputStream out (f);
                                juce::PNGImageFormat png;
                                png.writeImageToStream (shot, out);
                            }
                            v.getDrumMaps().onBack();
                            back = sp.isVisible();
                        }
                        check (notForNamed && offered && opened && back,
                               "MAKE A DRUM MAP: only for a kit Cubase can't name; it opens the drum map page for that kit; BACK returns ("
                               + juce::String ((int) notForNamed) + juce::String ((int) offered) + juce::String ((int) opened) + juce::String ((int) back) + ")");
                    }
                    if (name.startsWith ("favorites"))
                    {
                        // hearts on the SONG page and the LIBRARY page; SAVE SONG; a change, SAVE AS NEW; OPEN; USE IT
                        auto& v = e->getView();
                        auto& fp = v.getFavorites();
                        const int songsBefore = (int) ss::mysongs::list().size();
                        v.getSong().toggleFavorite (1);
                        v.getSong().toggleFavorite (4);
                        v.getLibrary().toggleFavorite (0);
                        const auto savedName = v.saveSong();
                        const bool saved = savedName.isNotEmpty() && proc.song.savedAs == savedName && fp.currentIsSaved()
                                           && (int) ss::mysongs::list().size() == songsBefore + 1 && v.getNote().contains (savedName);
                        proc.song.form.description << ", warm";        // a change since it was saved
                        const bool changed = ! fp.currentIsSaved();
                        const auto copy = fp.saveSong (true);
                        fp.refreshLists();
                        const bool asNew = copy.isNotEmpty() && copy != savedName && fp.numSongs() == songsBefore + 2;
                        bool opened = false;
                        if (auto first = ss::mysongs::find (savedName)) opened = fp.openSong (first->file, true) && proc.song.savedAs == savedName && v.getSong().isVisible()
                                                                                 && ! proc.song.form.description.endsWith ("warm");
                        v.showPage (6);
                        fp.refreshLists();
                        fp.selectSound (0);
                        const auto role = proc.song.currentPalette() != nullptr ? proc.song.currentPalette()->slots[1].part.role : juce::String();
                        const bool used = fp.numSounds() >= 2 && fp.useSelectedSound (role) && proc.song.currentPalette()->slots[1].locked;
                        v.showPage (6);
                        fp.selectSong (0);
                        check (saved && changed && asNew && opened && used,
                               "FAVORITES: hearts, SAVE SONG, SAVE AS NEW, OPEN and USE IT (" + juce::String ((int) saved) + juce::String ((int) changed)
                               + juce::String ((int) asNew) + juce::String ((int) opened) + juce::String ((int) used) + ")");
                    }
                    if (name == "arrange-scrolled")
                    {
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        for (int i = 0; i < 4; ++i) ar.addSectionAt (1, "Verse");   // a long song: 96 bars
                        ar.resized();
                        proc.songMoveTo (4.0 * 92.0);                 // bar 93: off the right of a small window
                        ar.togglePlay();
                        auto* vp = ar.findChildWithID ("map");
                        check (vp != nullptr && dynamic_cast<juce::Viewport*> (vp)->getViewPositionX() > 0,
                               "a long song in a small window: the map scrolls to keep the playhead in sight");
                    }
                    if (name == "arrange-playing")
                    {
                        auto& ar = e->getView().getArrange();
                        ar.refresh();
                        proc.songMoveTo (4.0 * 16.0);                 // bar 17: the first verse
                        ar.togglePlay();
                        const auto where = ar.positionText();
                        check (proc.isSketchPlaying (SongSavantProcessor::SketchMode::song) && where.startsWith ("Bar 17 of 72") && where.contains ("Verse"),
                               "ARRANGE plays from the playhead and shows where it is: " + where);
                    }
                    if (name == "song-playing")
                    {
                        auto& sp = e->getView().getSong();
                        const auto loop = SongSavantProcessor::SketchMode::loop;
                        sp.playPart (1);
                        const bool alone = proc.isSketchPlaying (loop) && proc.getSketchSolo() == "Bass";
                        sp.playAll();
                        const bool all = proc.isSketchPlaying (loop) && proc.getSketchSolo().isEmpty();
                        sp.playAll();
                        const bool stopped = ! proc.isSketchPlaying (loop);
                        sp.playPart (1);
                        check (alone && all && stopped && proc.getSketchSolo() == "Bass",
                               "the Song page: a card's play button plays its part on its own, PLAY ALL every part, and STOP stops");
                    }
                    if (name.startsWith ("masterclass"))
                    {
                        auto& mc = e->getView().getMasterclass();
                        mc.followSong();
                        juce::StringArray titles;
                        for (auto& c : mc.getLesson().getCards()) titles.add (c.title);
                        check (titles.contains ("Drums") && titles.contains ("In your library") && titles.contains ("Chords") && titles.contains ("Listen to"),
                               "the Masterclass shows its lessons: " + titles.joinIntoString (", "));
                        if (name == "masterclass")
                        {
                            bool inKey = false;
                            for (auto& c : mc.getLesson().getCards())
                                if (c.title == "Chords") inKey = c.points.joinIntoString ("|").contains ("D - A - Bm - G");
                            check (mc.isFollowingSong() && inKey, "it follows the song (worship in D major: I - V - vi - IV = D - A - Bm - G)");
                        }
                    }
                    if (name == "song")
                    {
                        const auto all = e->getView().getSong().writeStarterParts (-1);
                        juce::MidiFile mf;
                        juce::FileInputStream in (all);
                        const bool read = in.openedOk() && mf.readFrom (in);
                        check (read && mf.getNumTracks() >= 6 && all.getFileName().contains ("BPM"),
                               "the Song page writes all its starter parts: " + all.getFileName() + ", " + juce::String (mf.getNumTracks() - 1) + " parts");
                        check (e->getView().getSong().writeStarterParts (1).existsAsFile(), "and one card's part");

                        // PLAY and STOP
                        e->getView().getSong().playAll();
                        const bool started = proc.isSketchPlaying (SongSavantProcessor::SketchMode::loop);
                        e->getView().getSong().playAll();
                        check (started && ! proc.sketch.isPlaying(), "the Song page's PLAY plays the starter parts, and STOP stops them");

                        // a kit saved in Groove Grabber for this song lands on the drum card by itself
                        auto& sp = e->getView().getSong();
                        sp.checkGrooveGrabberKits();                    // the first look
                        auto kitFile = fc.loc.grooveGrabberKits.getChildFile ("Worship/Sunday Room.ggkit");
                        kitFile.getParentDirectory().createDirectory();
                        kitFile.replaceWithText ("{\"name\": \"Sunday Room\", \"genre\": \"worship\", \"description\": \"" + song
                                                 + "\", \"slots\": {\"kick\": {\"path\": \"k.wav\"}}}");
                        const bool placed = sp.checkGrooveGrabberKits();
                        juce::String onCard;
                        if (auto* pal = proc.song.currentPalette())
                            for (auto& slot : pal->slots)
                                if (ss::partTypeFor (slot.part) == ss::PartType::drums && slot.current().isValid() && slot.locked)
                                    onCard = proc.catalog.catalog()->sounds[(size_t) slot.current().sound].name;
                        check (placed && onCard == "Sunday Room", "the Song page puts a kit saved for this song on the drum card: " + onCard);
                        kitFile.getParentDirectory().deleteRecursively();
                    }
                }
                if (name.startsWith ("cloud"))
                {
                    auto& v = e->getView();
                    if (name != "cloud-off" && name != "cloud-laptop")
                    {
                        auto st = ga::loadSettings();
                        st.code = "ABCDEFGHJKLMNPQRSTUV";
                        st.serverUrl = "http://127.0.0.1:9";
                        st.role = ga::Role::home;
                        st.deviceName = "Home PC";
                        ga::saveSettings (st);
                        cloudtest::editCopy ([] (auto& items, auto& clashes)
                        {
                            ga::Item lap;
                            lap.kind = "device"; lap.id = "the-laptop"; lap.name = "Laptop"; lap.data = "{\"role\":\"away\"}";
                            lap.rev = 3; lap.modified = juce::Time::currentTimeMillis() - 3 * 3600 * 1000;
                            cloudtest::putItem (items, lap);
                            ga::Item lib;
                            lib.kind = "ss.library"; lib.id = "home"; lib.name = "Sounds on Home PC"; lib.data = "{\"count\":1284}"; lib.rev = 2;
                            cloudtest::putItem (items, lib);
                            auto theirs = cloudtest::songItem ("back-roads", "Back Roads", 2, "<SongSavantSong name=\"Back Roads\"/>");
                            juce::DynamicObject::Ptr c = new juce::DynamicObject();
                            auto mine = theirs;
                            mine.rev = 1;
                            c->setProperty ("mine", mine.toVar());
                            c->setProperty ("files", juce::Array<juce::var>());
                            c->setProperty ("theirs", theirs.toVar());
                            clashes.add (juce::var (c.get()));
                        });
                    }
                    v.showCloud();
                    if (name == "cloud-laptop") v.getCloud().typeCodeForTests();
                    if (name != "cloud-off" && name != "cloud-laptop") v.getCloud().showCodeForTests (true);
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                }
                if (name.startsWith ("manual"))
                {
                    auto& v = e->getView();
                    v.showHelp();
                    auto& man = v.getHelp().getManual();
                    juce::StringArray titles;
                    for (auto& sec : man.getSections()) titles.add (sec.title);
                    check (v.getHelp().isVisible() && titles.size() >= 18 && man.numBlocks() > 120 && titles.contains ("Working with Groove Grabber") && titles.contains ("The piano roll: your own parts")
                           && titles.contains ("Drum maps: pad names in Cubase") && titles.contains ("Quick reference card"),
                           "the manual opens with its contents: " + juce::String (titles.size()) + " chapters, " + juce::String (man.numBlocks()) + " blocks");
                    check (man.setSearch ("drum map") >= 5 && man.getMatchY (0) > 0, "searching the manual finds every mention of a word");
                    check (man.setSearch ("no such words here") == 0, "and nothing when nothing matches");
                    man.setSearch ({});
                    if (name == "manual-search")
                    {
                        v.getHelp().getSearch().setText ("808", true);
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);      // the search updates as you type
                        check (man.setSearch ("808") >= 5, "typing in the search box highlights the matches");
                        v.getHelp().getSearch().setText ("808", true);
                        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                    }
                    if (name == "manual-drums") v.getHelp().scrollToSection (titles.indexOf ("Working with Groove Grabber"));
                }
            }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = dir.getChildFile (name + ".png");
            f.deleteFile();
            juce::FileOutputStream out (f);
            juce::PNGImageFormat png;
            check (out.openedOk() && png.writeImageToStream (img, out), "wrote " + f.getFileName());
            std::cout << "  " << f.getFullPathName() << std::endl;
            if (name == "song-small")
                if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
                {
                    // (1.25.0) Key and BPM take effect at once, with your sounds kept; SEND TO GROOVE GRABBER says what was
                    // Song Savant's pick
                    auto& sp = e->getView().getSong();
                    auto picks = [&proc]
                    {
                        juce::Array<int> v;
                        if (auto* pal = proc.song.currentPalette()) for (auto& sl : pal->slots) v.add (sl.current().sound);
                        return v;
                    };
                    juce::String role;
                    if (auto* pal = proc.song.currentPalette())
                        for (auto& sl : pal->slots) if (ss::partTypeFor (sl.part) == ss::PartType::drums) role = sl.part.role;
                    sp.selectRole (role);
                    sp.sendToGrooveGrabber();
                    const auto pickedNote = sp.getNote();
                    const auto sounds = picks();
                    sp.pickKeyAndTempo (3, ss::KeySpelling::flats, 86);
                    const auto plan = proc.song.partsPlan();
                    check (pickedNote.contains (" are Song Savant's pick") && plan.keyText() == "Eb Major" && juce::roundToInt (plan.bpm) == 86
                               && proc.song.tempoGiven() && picks() == sounds && sp.getStatus().startsWith ("Now Eb Major, 86 BPM"),
                           "Key Eb Major and 86 BPM: the song takes them at once, its sounds kept (" + sp.getStatus() + "); before, the send "
                           "said the key and tempo were Song Savant's pick: " + pickedNote);
                    sp.sendToGrooveGrabber();
                    check (sp.getNote().contains ("(Eb Major, 86 BPM)") && ! sp.getNote().contains ("pick"), "and the next send is yours: " + sp.getNote());
                    sp.pickKeyAndTempo (-1, ss::KeySpelling::usual, 0);
                }
            if (name.startsWith ("cloud"))
            {
                ga::leaveCloud();
                ga::sharedFolder().getChildFile ("Cloud/ss").deleteRecursively();
            }
            if (name == "masterclass-coach")
                if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
                {
                    auto& v = e->getView();
                    auto& cv = v.getMasterclass().getCoach();
                    auto indexOf = [&cv] (const juce::String& id)
                    {
                        for (int i = 0; i < (int) cv.getReport().tips.size(); ++i) if (cv.getReport().tips[(size_t) i].id == id) return i;
                        return -1;
                    };
                    const auto& rep = cv.getReport();
                    check (rep.yours && rep.tips.size() >= 3 && indexOf ("tempo") >= 0 && indexOf ("shape.latechorus") >= 0 && indexOf ("energy.chorus") >= 0
                             && cv.shownTips() == juce::jmin (5, (int) rep.tips.size()),
                           "COACH MY SONG on a song made your own: the tempo, the late hook and the hook that doesn't lift ("
                             + juce::String ((int) rep.tips.size()) + " tips)");
                    const bool fixed = cv.fix (indexOf ("tempo")) && proc.song.form.bpm == 130 && cv.canUndo() && indexOf ("tempo") < 0;
                    cv.undo();
                    check (fixed && proc.song.form.bpm == 100 && ! cv.canUndo() && indexOf ("tempo") >= 0, "FIX IT sets 130 BPM; the coach's UNDO puts 100 back");
                    // SHOW ME: ARRANGE, with the section framed in gold
                    const int late = indexOf ("shape.latechorus");
                    const int target = late >= 0 ? cv.getReport().tips[(size_t) late].section : -1;
                    cv.showMe (late);
                    check (target >= 0 && v.getArrange().isVisible() && v.getArrange().getGrid().getHighlighted() == target,
                           "SHOW ME opens ARRANGE with the section framed in gold");
                    auto shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                    auto sf = dir.getChildFile ("coach-show-me.png");
                    sf.deleteFile();
                    juce::FileOutputStream sout (sf);
                    juce::PNGImageFormat spng;
                    check (sout.openedOk() && spng.writeImageToStream (shot, sout), "wrote coach-show-me.png");
                }
            if (name.startsWith ("welcome"))
                if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
                {
                    auto& wp = e->getView().getWelcome();
                    const bool shown = wp.isVisible();
                    wp.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
                    check (shown && ! wp.isVisible() && ss::ui::readFlag (ss::ui::WelcomePanel::seenKey),
                           "the first time it opens, the welcome shows; LET'S GO (or Esc) closes it for good");
                }
            if (name == "song")
                if (auto* e = dynamic_cast<SongSavantEditor*> (ed.get()))
                {
                    // a click on the logo switches light / dark, like the sun / moon button
                    auto& v = e->getView();
                    const auto logo = v.getLogoArea();
                    const bool before = ss::ui::isLightTheme();
                    juce::ModifierKeys mods (juce::ModifierKeys::leftButtonModifier);
                    const auto at = logo.getCentre();
                    juce::MouseEvent click (juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                            &v, &v, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false);
                    v.mouseUp (click);
                    const bool switched = ss::ui::isLightTheme() != before;
                    v.mouseUp (click);
                    check (! logo.isEmpty() && logo.getX() < 60.0f && switched && ss::ui::isLightTheme() == before,
                           "a click on the logo switches light / dark (and back)");
                }
        };
        shoot ("song-empty", false, 1240, 820, 0);
        shoot ("song", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("song-small", false, 1060, 780, 0, {}, "country");
        shoot ("song-opening", false, 1440, 920, 0, {}, "modern west coast rap");
        shoot ("song-full", false, 1920, 1010, 0, {}, "modern west coast rap");
        shoot ("arrange-full", false, 1920, 1010, 5, {}, "modern west coast rap");
        shoot ("piano-roll-full", false, 1920, 1010, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("library", false, 1240, 820, 1);
        shoot ("library-search", false, 1240, 820, 1, "warm pad");
        shoot ("library-small", false, 1060, 780, 1);
        shoot ("arrange", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-small", false, 1060, 780, 5, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("arrange-scrolled", false, 1060, 780, 5, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("arrange-empty", false, 1240, 820, 5);
        shoot ("arrange-playing", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-moving", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-blank", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-bars", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-blank-map", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-copy-chords", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-mix", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-add-part", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("arrange-solo", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("favorites", false, 1240, 820, 6, {}, "dark moody trap, 142 BPM in A minor");
        shoot ("song-drum-map", false, 1240, 820, 0, {}, "warm modern country, 96 BPM in G major");
        shoot ("favorites-small", false, 1060, 780, 6, {}, "warm modern country, 96 BPM in G major");
        shoot ("piano-roll", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-small", false, 1060, 780, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-tools", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-drums", false, 1240, 820, 0, {}, "trap 142 BPM in A minor");
        shoot ("piano-roll-keyboard", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-chords", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-ghosts", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("piano-roll-tools-small", false, 1060, 780, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("arrange-yours", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("song-yours", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("song-playing", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("masterclass", false, 1240, 820, 4, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("masterclass-small", false, 1060, 780, 4, {}, "uk drill 142 bpm");
        shoot ("masterclass-mid", false, 1150, 800, 4, {}, "hard rock");
        shoot ("masterclass-coach", false, 1240, 820, 4, {}, "trap 142 BPM in A minor");
        shoot ("masterclass-coach-small", false, 1060, 780, 4, {}, "trap 142 BPM in A minor");
        shoot ("masterclass-tall", false, 1240, 1900, 4, {}, "uk drill 142 bpm in F minor");
        shoot ("drum-maps-empty", false, 1240, 820, 3);
        shoot ("drum-maps-kit", false, 1240, 820, 3);
        shoot ("drum-maps-kit-small", false, 1060, 780, 3);
        shoot ("setup-check-empty", false, 1140, 800, 2);
        shoot ("setup-check-results", true, 1140, 800, 2);
        shoot ("setup-check-small", true, 1060, 780, 2);
        shoot ("cloud-off", false, 1240, 820, 0);
        shoot ("cloud-laptop", false, 1060, 780, 0);
        shoot ("cloud-on", false, 1240, 820, 0);
        shoot ("welcome", false, 1240, 820, 0);
        shoot ("welcome-small", false, 1060, 780, 0);
        shoot ("manual", false, 1240, 820, 0);
        shoot ("manual-drums", false, 1240, 820, 0);
        shoot ("manual-search", false, 1060, 780, 0);
        ss::ui::setLightTheme (true);
        shoot ("song-light", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        shoot ("manual-light", false, 1240, 820, 0);
        shoot ("welcome-light", false, 1240, 820, 0);
        shoot ("cloud-light", false, 1240, 820, 0);
        shoot ("library-light", false, 1240, 820, 1, "warm pad");
        shoot ("setup-check-light", true, 1140, 800, 2);
        shoot ("drum-maps-kit-light", false, 1240, 820, 3);
        shoot ("masterclass-light", false, 1240, 820, 4, {}, "modern country like Morgan Wallen in G");
        shoot ("masterclass-coach-light", false, 1240, 820, 4, {}, "trap 142 BPM in A minor");
        shoot ("arrange-light", false, 1240, 820, 5, {}, "trap 142 BPM in A minor");
        shoot ("favorites-light", false, 1240, 820, 6, {}, "big arena rock, 128 BPM in E minor");
        shoot ("piano-roll-light", false, 1240, 820, 0, {}, "warm modern worship like Elevation Worship, 72 BPM in D major");
        ss::ui::setLightTheme (false);
        check (! ss::ui::isLightTheme(), "back to dark");
        juce::ignoreUnused (r);
    }
}

int runTutorial (const juce::File& outDir, const sstest::FakeComputer&, const ss::ScanResult&, const juce::String& description);   // TestTutorial.cpp

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);

    auto home = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SongSavantTests");
    home.deleteRecursively();
    const auto testHome = home.getChildFile ("ss-home").getFullPathName();
   #if JUCE_WINDOWS
    _putenv_s ("SS_TEST_HOME", testHome.toRawUTF8());
   #else
    setenv ("SS_TEST_HOME", testHome.toRawUTF8(), 1);
   #endif
    // the Grabber Audio Cloud's shared folder (settings, the installed apps): a made-up one, never the real one (also
    // for the plug-in the tests load in the scanner, another program: it reads the environment variable)
    const auto sharedTest = home.getChildFile ("grabber-audio").getFullPathName();
   #if JUCE_WINDOWS
    _putenv_s ("GRABBER_AUDIO_TEST_FOLDER", sharedTest.toRawUTF8());
   #else
    setenv ("GRABBER_AUDIO_TEST_FOLDER", sharedTest.toRawUTF8(), 1);
   #endif
    ga::setSharedFolderForTests (juce::File (sharedTest));

    auto fc = sstest::makeFakeComputer (home.getChildFile ("computer"));

    // --tutorial DIR: the pictures and the music for the video tutorial (tools/tutorial), nothing else
    if (const int i = args.indexOf ("--tutorial"); i >= 0)
    {
        std::atomic<bool> cancel { false };
        const auto scan = ss::runSetupScan (fc.loc, cancel);
        return runTutorial (juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].isNotEmpty() ? args[i + 1] : "tutorial"), fc, scan, args[i + 2]);
    }

    testPresetFormat();
    testHelpers();
    auto r = testScan (fc);
    testReport (r, fc);
    testCatalog (fc);
    testPluginSuggestions (fc);
    testPluginCheck (fc);
    testKitMap();
    testKitMapping (fc);
    testMusic();
    testStyleGuide();
    testStarterParts();
    testArrangement (fc);
    testFavorites (fc);
    testGrooveGrabberLink (fc);
    testCloud (fc);
    testKoolaidMan (fc);
    testSketch();
    testKeyboard();
    testFollowChord();
    testHarmonyAudit();
    testStretchStart();
    testNaturalize();
    testTransport();
    testPatterns();
    testPatternEditor();
    testBuildingTools();
    testDrumPatterns();
    testCoach (fc);
    testPalettes (fc);
    testCancelAndJob (fc);

    if (const int i = args.indexOf ("--shots"); i >= 0)
        writeShots (juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].isNotEmpty() ? args[i + 1] : "screenshots"), fc, r);

    if (args.contains ("--real"))
    {
        section ("This computer (smoke test)");
        std::atomic<bool> cancel { false };
        const auto loc = ss::SystemLocations::forThisComputer();
        auto real = ss::runSetupScan (loc, cancel);
        check (! real.cancelled, "the real scan finished");
        std::cout << "  took " << real.seconds << " s" << std::endl;
        for (auto& it : ss::summarise (real))
            std::cout << "  " << it.title << ": " << it.detail << std::endl;
        check (ss::buildReport (real, loc).isNotEmpty(), "report for this computer");
    }

    std::cout << "\n" << checks << " checks, " << failures << " failed" << std::endl;
    if (failures == 0) home.deleteRecursively();
    return failures == 0 ? 0 : 1;
}
