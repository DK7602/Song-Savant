#include "ForKoolaidMan.h"
#include "Music.h"
#include "Paths.h"
#include "Favorites.h"
#include "SongSession.h"
#include <grabber_cloud/grabber_cloud.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

namespace ss::koolaid
{
    namespace
    {
        constexpr int mapFormat = 1;

        std::mutex& writing()                     // (two saves of one song: one after the other)
        {
            static std::mutex m;
            return m;
        }

        // The drum a General MIDI note is in the map ("" for the rest: toms, cymbals, percussion)
        juce::String drumFor (int note)
        {
            switch (note)
            {
                case 35:                    return "808";
                case 36:                    return "kick";
                case 37: case 38: case 39: case 40: return "snare";   // (a rim or clap on the backbeat too)
                case 42: case 44: case 46:  return "hat";
                default:                    return {};
            }
        }

        bool is808Bass (const SketchPart& p)
        {
            return p.type == PartType::bass && (p.name.contains ("808") || p.role.contains ("808"));
        }

        juce::String writeJson (const juce::File& file, const juce::var& v)
        {
            const auto tmp = file.getSiblingFile (file.getFileName() + ".part");
            if (! tmp.replaceWithText (juce::JSON::toString (v, false)) || ! tmp.moveFileTo (file))
            {
                tmp.deleteFile();
                return "Couldn't write " + file.getFullPathName();
            }
            return {};
        }
    }

    bool isHere()                                 { return ga::isInstalled (ga::apps::koolaidMan); }
    juce::File folder()                           { return paths::documentsDir().getChildFile ("For Koolaid Man"); }
    juce::File folderFor (const juce::String& songId)
    {
        return songId.isEmpty() ? juce::File() : folder().getChildFile (juce::File::createLegalFileName (songId));
    }

    int energyOf (const ArrangementSection& section, const std::vector<SketchPart>& parts)
    {
        int others = 0, playing = 0, drums = -1;
        for (auto& p : parts)
        {
            const auto mode = section.modeFor (p.role);
            if (p.type == PartType::drums) drums = juce::jmax (drums, drumModes().indexOf (mode));
            else { ++others; if (mode.isNotEmpty()) ++playing; }
        }
        const double share = others > 0 ? playing / (double) others : 0.0;
        const double e = drums >= 0 ? 1.0 + 0.6 * drums + 1.6 * share : 1.0 + 4.0 * share;
        return juce::jlimit (1, 5, juce::roundToInt (e));
    }

    juce::var mapOf (const Export& x)
    {
        auto* root = new juce::DynamicObject();
        root->setProperty ("format", mapFormat);
        root->setProperty ("app", "Song Savant");
        root->setProperty ("songId", x.songId);
        root->setProperty ("name", x.name);
        root->setProperty ("bpm", x.song.bpm);
        root->setProperty ("key", x.key >= 0 ? keyName (x.key, x.keySpelling) : juce::String());
        root->setProperty ("timeSignature", "4/4");
        root->setProperty ("bars", x.arrangement.totalBars());
        root->setProperty ("audio", "song.wav, drums.wav: from bar 1, beat 1");

        juce::Array<juce::var> sections;
        int bar = 1;
        for (auto& s : x.arrangement.sections)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", s.name);
            o->setProperty ("startBar", bar);
            o->setProperty ("bars", s.bars);
            o->setProperty ("energy", energyOf (s, x.song.parts));
            juce::String drums;
            for (auto& p : x.song.parts) if (p.type == PartType::drums) drums = s.modeFor (p.role);
            o->setProperty ("drums", drums.isEmpty() ? juce::String ("off") : drums);
            sections.add (juce::var (o));
            bar += s.bars;
        }
        root->setProperty ("sections", sections);

        juce::Array<juce::var> hits;
        for (auto& n : x.song.notes)
        {
            if (n.part < 0 || n.part >= (int) x.song.parts.size() || n.start >= x.song.lengthBeats) continue;
            auto& p = x.song.parts[(size_t) n.part];
            const auto drum = p.type == PartType::drums ? drumFor (n.note) : is808Bass (p) ? juce::String ("808") : juce::String();
            if (drum.isEmpty()) continue;
            auto* o = new juce::DynamicObject();
            o->setProperty ("bar", (int) std::floor (n.start / 4.0 + 1.0e-9) + 1);
            o->setProperty ("beat", std::round ((std::fmod (n.start, 4.0) + 1.0) * 1000.0) / 1000.0);
            o->setProperty ("drum", drum);
            o->setProperty ("velocity", n.velocity);
            hits.add (juce::var (o));
        }
        root->setProperty ("hits", hits);
        return juce::var (root);
    }

    juce::String write (const Export& x, double sampleRate)
    {
        if (x.songId.isEmpty() || x.arrangement.empty() || x.song.parts.empty()) return "There's no song to send yet.";
        const std::lock_guard<std::mutex> lock (writing());
        const auto dir = folderFor (x.songId);
        if (! dir.createDirectory()) return "Couldn't make " + dir.getFullPathName();

        // two sketch players side by side: everything, and the drums alone
        auto song = std::make_shared<SketchSong> (x.song);
        song->loop = false;
        juce::uint64 notDrums = 0;
        for (size_t i = 0; i < song->parts.size() && i < 64; ++i)
            if (song->parts[i].type != PartType::drums) notDrums |= (juce::uint64) 1 << i;
        SketchPlayer all, drums;
        for (auto* p : { &all, &drums })
        {
            p->prepare (sampleRate);
            p->setSong (song);
        }
        drums.setMix (notDrums, 0);

        const SketchPlayer::Host app;             // (no DAW: the player keeps its own time)
        const juce::int64 total = (juce::int64) std::ceil ((song->lengthBeats * 60.0 / juce::jmax (20.0, song->bpm) + 1.0) * sampleRate);   // (+1 s: the last notes ring out)
        constexpr int blockSize = 512;
        juce::AudioBuffer<float> a (2, blockSize), d (2, blockSize);
        all.process (a, app);                     // (takes the song in)
        drums.process (d, app);
        all.play();
        drums.play();

        juce::WavAudioFormat wav;
        auto open = [&wav, sampleRate] (const juce::File& f) -> std::unique_ptr<juce::AudioFormatWriter>
        {
            f.deleteFile();
            std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::FileOutputStream> (f);
            if (! static_cast<juce::FileOutputStream&> (*out).openedOk()) return {};
            return wav.createWriterFor (out, juce::AudioFormatWriterOptions().withSampleRate (sampleRate).withNumChannels (2).withBitsPerSample (24));
        };
        const auto songPart = dir.getChildFile ("song.wav.part"), drumsPart = dir.getChildFile ("drums.wav.part");
        auto songOut = open (songPart);
        auto drumsOut = open (drumsPart);
        if (songOut == nullptr || drumsOut == nullptr)
        {
            songOut.reset(); drumsOut.reset();
            songPart.deleteFile(); drumsPart.deleteFile();
            return "Couldn't write the song's audio in " + dir.getFullPathName();
        }
        bool ok = true;
        for (juce::int64 at = 0; at < total && ok; at += blockSize)
        {
            const int n = (int) juce::jmin ((juce::int64) blockSize, total - at);
            a.setSize (2, n, false, false, true);
            d.setSize (2, n, false, false, true);
            a.clear(); d.clear();
            all.process (a, app);
            drums.process (d, app);
            ok = songOut->writeFromAudioSampleBuffer (a, 0, n) && drumsOut->writeFromAudioSampleBuffer (d, 0, n);
        }
        songOut.reset();                          // (closes the files)
        drumsOut.reset();
        if (! ok || ! songPart.moveFileTo (dir.getChildFile ("song.wav")) || ! drumsPart.moveFileTo (dir.getChildFile ("drums.wav")))
        {
            songPart.deleteFile(); drumsPart.deleteFile();
            return "Couldn't write the song's audio in " + dir.getFullPathName() + " (is the disk full?)";
        }
        return writeJson (dir.getChildFile ("map.json"), mapOf (x));
    }

    void rename (const juce::String& songId, const juce::String& newName)
    {
        const std::lock_guard<std::mutex> lock (writing());
        const auto file = folderFor (songId).getChildFile ("map.json");
        if (! file.existsAsFile()) return;
        auto v = juce::JSON::parse (file);
        if (auto* o = v.getDynamicObject())
        {
            o->setProperty ("name", newName);
            writeJson (file, v);
        }
    }

    void remove (const juce::String& songId)
    {
        const std::lock_guard<std::mutex> lock (writing());
        if (const auto dir = folderFor (songId); dir != juce::File() && dir.isDirectory()) dir.deleteRecursively();
    }

    std::optional<Export> exportOf (const juce::File& songFile, const Catalog& catalog)
    {
        const auto doc = juce::XmlDocument::parse (songFile);
        const auto xml = mysongs::load (songFile);
        if (doc == nullptr || xml == nullptr || doc->getStringAttribute ("songId").isEmpty()) return {};
        SongSession s;
        s.fromXml (*xml);
        s.restore (catalog);
        auto* pal = s.currentPalette();
        if (pal == nullptr) return {};
        const auto parts = arrangementParts (*pal, &catalog);
        s.updateArrangement (parts);
        if (s.arrangement.empty()) return {};
        const auto plan = s.partsPlan();
        Export x;
        x.songId = doc->getStringAttribute ("songId");
        x.name = doc->getStringAttribute ("name", songFile.getFileNameWithoutExtension());
        x.key = plan.key;
        x.keySpelling = plan.spelling;
        x.arrangement = s.arrangement;
        x.song = sketchOfSong (plan, s.arrangement, parts, &s.patterns);
        return x;
    }

    Sender::Sender() : pool (juce::ThreadPoolOptions().withThreadName ("For Koolaid Man").withNumberOfThreads (1)) {}
    Sender::~Sender()                             { pool.removeAllJobs (true, 60000); }

    void Sender::send (const juce::File& songFile, std::shared_ptr<const Catalog> catalog)
    {
        if (catalog == nullptr || ! songFile.existsAsFile() || ! isHere()) return;
        {
            const juce::ScopedLock sl (lock);
            if (waiting.contains (songFile.getFullPathName())) return;
            waiting.add (songFile.getFullPathName());
        }
        pool.addJob ([this, songFile, catalog]
        {
            {
                const juce::ScopedLock sl (lock);
                waiting.removeString (songFile.getFullPathName());
            }
            juce::String problem;
            if (const auto x = exportOf (songFile, *catalog)) problem = write (*x);
            const juce::ScopedLock sl (lock);
            error = problem;
        });
    }

    bool Sender::waitUntilDone (int milliseconds)
    {
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) milliseconds;
        while (pool.getNumJobs() > 0)
        {
            if (juce::Time::getMillisecondCounter() > until) return false;
            juce::Thread::sleep (10);
        }
        return true;
    }

    juce::String Sender::lastError() const
    {
        const juce::ScopedLock sl (lock);
        return error;
    }
}
