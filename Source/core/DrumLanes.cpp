#include "DrumLanes.h"
#include <set>

namespace ss
{
    const std::vector<DrumLane>& drumLanes()
    {
        static const std::vector<DrumLane> lanes {
            { "crash", "Crash", 49 },    { "ride", "Ride", 51 },          { "openhat", "Open Hat", 46 }, { "hat", "Closed Hat", 42 },
            { "pedalhat", "Pedal Hat", 44 }, { "tomhigh", "High Tom", 50 }, { "tommid", "Mid Tom", 47 }, { "tomlow", "Low Tom", 45 },
            { "clap", "Clap", 39 },      { "snare", "Snare", 38 },        { "rim", "Rim", 37 },          { "kick", "Kick", 36 },
            { "808", "808", 35 },        { "shaker", "Shaker", 70 },      { "perc", "Perc", 56 } };
        return lanes;
    }

    const std::vector<DrumLane>& allDrumLanes()
    {
        static const std::vector<DrumLane> lanes = []
        {
            auto all = drumLanes();
            const std::vector<DrumLane> more {
                { "kick2", "Kick 2", 100, "kick" },          { "8082", "808 2", 101, "808" },        { "snare2", "Snare 2", 102, "snare" },
                { "clap2", "Clap 2", 103, "clap" },          { "rim2", "Rim 2", 104, "rim" },        { "hat2", "Closed Hat 2", 105, "hat" },
                { "openhat2", "Open Hat 2", 106, "openhat" }, { "crash2", "Crash 2", 107, "crash" }, { "ride2", "Ride 2", 108, "ride" },
                { "tomlow2", "Low Tom 2", 109, "tomlow" },   { "tommid2", "Mid Tom 2", 110, "tommid" }, { "tomhigh2", "High Tom 2", 111, "tomhigh" },
                { "perc3", "Perc 3", 112, "perc" },          { "perc4", "Perc 4", 113, "perc" },
                { "fx1", "FX 1", 114, "perc" },              { "fx2", "FX 2", 115, "perc" },        { "fx3", "FX 3", 116, "perc" },
                { "fx4", "FX 4", 117, "perc" },
                { "songfx1", "Song FX 1", 118, "perc" },     { "songfx2", "Song FX 2", 119, "perc" }, { "songfx3", "Song FX 3", 120, "perc" },
                { "songfx4", "Song FX 4", 121, "perc" },     { "songfx5", "Song FX 5", 122, "perc" }, { "songfx6", "Song FX 6", 123, "perc" },
                { "songfx7", "Song FX 7", 124, "perc" },     { "songfx8", "Song FX 8", 125, "perc" } };
            all.insert (all.end(), more.begin(), more.end());
            return all;
        }();
        return lanes;
    }

    int laneNote (const juce::String& id)
    {
        for (auto& l : allDrumLanes()) if (id == l.id) return l.note;
        return -1;
    }

    juce::String laneName (int note)
    {
        for (auto& l : allDrumLanes()) if (l.note == note) return l.name;
        return {};
    }

    juce::String laneId (int note)
    {
        for (auto& l : allDrumLanes()) if (l.note == note) return l.id;
        return {};
    }

    std::vector<int> drumRowsFor (const DrumNotes& kit, const std::vector<PatternNote>& used)
    {
        std::vector<int> rows;
        if (kit.rows.isEmpty()) for (auto& l : drumLanes()) rows.push_back (l.note);
        else for (auto& id : kit.rows) if (const int n = laneNote (id); n >= 0) rows.push_back (n);
        // a drum the pattern plays that the kit's rows don't show: below them, in the usual order
        std::set<int> extra;
        for (auto& n : used)
            if (laneId (n.note).isNotEmpty() && std::find (rows.begin(), rows.end(), n.note) == rows.end()) extra.insert (n.note);
        for (auto& l : allDrumLanes()) if (extra.count (l.note) > 0) rows.push_back (l.note);
        return rows;
    }

    juce::String drumRowName (const DrumNotes& kit, int note)
    {
        const auto id = laneId (note);
        if (auto it = kit.names.find (id); it != kit.names.end()) return it->second;
        return laneName (note);
    }

    std::vector<PatternNote> onlyDrums (const std::vector<PatternNote>& kitNotes, const DrumNotes& kit, const std::set<int>& lanes)
    {
        std::vector<PatternNote> out;
        for (auto& n : kitNotes)
            if (const auto lane = drumsToLanes ({ n }, kit); ! lane.empty() && lanes.count (lane.front().note) > 0)
                out.push_back (n);
        return out;
    }

    juce::String drumsLabel (const DrumNotes& kit, const std::vector<int>& lanes)
    {
        if (lanes.size() > 3) return juce::String ((int) lanes.size()) + " drums";
        juce::StringArray names;
        for (int l : lanes) names.add (drumRowName (kit, l));
        return names.joinIntoString (" + ");
    }

    juce::String drumRowKey (const DrumNotes& kit, int note)
    {
        const auto played = drumsFromLanes ({ { 0.0, 0.25, note, 100 } }, kit);
        if (played.empty()) return {};
        // Cubase's names: 36 is C1 (as Groove Grabber's SAUCE shows them)
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int n = played.front().note;
        return juce::String (names[n % 12]) + juce::String (n / 12 - 2) + " (" + juce::String (n) + ")";
    }

    juce::String laneForNote (int note, const juce::String& source)
    {
        const bool gm = source.containsIgnoreCase ("General MIDI");
        if (source.containsIgnoreCase ("Groove Grabber"))
        {
            // Groove Grabber's pads: its second mid and high toms (45, 48), and from 1.0.26 its bigger kits' second
            // sounds above the 17-sound kit's pads (23 sounds: 58-62; 32 sounds: up to 68)
            switch (note)
            {
                // each pad on its own row (1.25.0; before, the second sounds shared the first's row)
                case 40:                   return "snare2";
                case 41:                   return "tomlow2";
                case 45:                   return "tommid2";
                case 48:                   return "tomhigh2";
                case 55:                   return "perc3";
                case 56:                   return "fx1";
                case 57:                   return "fx2";
                case 58:                   return "kick2";
                case 59:                   return "8082";
                case 60:                   return "hat2";
                case 61:                   return "openhat2";
                case 62:                   return "fx3";
                case 63:                   return "clap2";
                case 64:                   return "rim2";
                case 65:                   return "crash2";
                case 66:                   return "ride2";
                case 67:                   return "perc4";
                case 68:                   return "fx4";
                default: break;
            }
            // from 1.0.31, the song's own FX (its Song FX bank, on every kit): 69-76
            // (General MIDI's 69 and 70, a cabasa and maracas, aren't Groove Grabber's)
            if (note >= 69 && note <= 76) return "songfx" + juce::String (note - 68);
        }
        switch (note)
        {
            case 35: case 36:          return "kick";
            case 37:                   return "rim";
            case 38: case 40:          return "snare";
            case 39:                   return "clap";
            case 42:                   return "hat";
            case 44:                   return "pedalhat";
            case 46:                   return "openhat";
            case 41: case 43: case 45: return "tomlow";
            case 47: case 48:          return "tommid";
            case 50:                   return "tomhigh";
            case 49:                   return "crash";
            case 51: case 59:          return "ride";
            // above 51 the layouts differ: Groove Grabber's pads put the 808 and the percussion here
            case 52:                   return gm ? "crash" : "808";
            case 53:                   return gm ? "ride" : "perc";
            case 54:                   return "shaker";        // GM: tambourine; Groove Grabber: perc 2
            case 55:                   return gm ? "crash" : "perc";
            case 56:                   return "perc";          // GM: cowbell; Groove Grabber: FX 1
            case 57:                   return gm ? "crash" : "perc";
            case 69: case 70: case 82: return "shaker";
            default: break;
        }
        if (note >= 60 && note <= 81) return "perc";           // GM's hand percussion
        return {};
    }

    std::vector<PatternNote> drumsToLanes (const std::vector<PatternNote>& notes, const DrumNotes& kit)
    {
        std::vector<PatternNote> out;
        for (auto n : notes)
        {
            juce::String lane;
            for (auto& [id, note] : kit.notes) if (note == n.note && laneNote (id) >= 0) { lane = id; break; }   // the kit's own name first
            if (lane.isEmpty()) lane = laneForNote (n.note, kit.source);
            if (const int to = laneNote (lane); to >= 0)
            {
                n.note = to;
                out.push_back (n);
            }
        }
        sortNotes (out);
        return out;
    }

    std::vector<PatternNote> drumsFromLanes (const std::vector<PatternNote>& notes, const DrumNotes& kit)
    {
        // a drum the kit doesn't have plays on the nearest one it does
        static const std::map<juce::String, juce::StringArray> instead {
            { "808", { "kick" } }, { "shaker", { "perc", "hat" } }, { "perc", { "rim", "shaker" } }, { "pedalhat", { "hat" } },
            { "openhat", { "hat" } }, { "rim", { "snare" } }, { "clap", { "snare" } }, { "ride", { "hat", "crash" } },
            { "crash", { "ride" } }, { "tomhigh", { "tommid", "tomlow" } }, { "tommid", { "tomlow", "tomhigh" } }, { "tomlow", { "tommid" } } };
        std::vector<PatternNote> out;
        for (auto n : notes)
        {
            juce::String lane, base;
            for (auto& l : allDrumLanes()) if (l.note == n.note) { lane = l.id; base = l.base != nullptr ? l.base : ""; break; }
            if (lane.isEmpty()) continue;
            auto onKit = [&kit] (const juce::String& id)
            {
                int to = kit.note (id);
                if (to < 0)
                    if (auto it = instead.find (id); it != instead.end())
                        for (auto& other : it->second)
                            if ((to = kit.note (other)) >= 0) break;
                return to;
            };
            int to = kit.note (lane);
            if (to < 0 && base.isNotEmpty()) to = onKit (base);        // Kick 2 on a kit with one kick: the kick
            if (to < 0) to = onKit (lane);
            if (to < 0) continue;
            n.note = to;
            out.push_back (n);
        }
        sortNotes (out);
        return out;
    }

    bool isMidiFile (const juce::File& f)
    {
        return f.hasFileExtension ("mid;midi;smf");
    }

    std::optional<DroppedMidi> readMidiFile (const juce::File& file)
    {
        juce::FileInputStream in (file);
        juce::MidiFile mf;
        if (! in.openedOk() || ! mf.readFrom (in)) return {};
        const int tpq = mf.getTimeFormat();
        if (tpq <= 0) return {};                               // SMPTE time: not a pattern
        DroppedMidi d;
        d.name = file.getFileNameWithoutExtension();
        double end = 0.0;
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            auto seq = *mf.getTrack (t);
            seq.updateMatchedPairs();
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                const auto& m = seq.getEventPointer (i)->message;
                if (m.isTextMetaEvent())
                {
                    const auto text = m.getTextFromTextMetaEvent();
                    if (text.startsWithIgnoreCase ("drums:")) d.drumSource = text.fromFirstOccurrenceOf (":", false, false).trim();
                }
                if (! m.isNoteOn()) continue;
                const auto* off = seq.getEventPointer (i)->noteOffObject;
                PatternNote n;
                n.start = m.getTimeStamp() / tpq;
                n.length = juce::jmax (0.02, ((off != nullptr ? off->message.getTimeStamp() : m.getTimeStamp() + tpq / 4.0) - m.getTimeStamp()) / tpq);
                n.note = m.getNoteNumber();
                n.velocity = juce::jmax (1, (int) m.getVelocity());
                d.notes.push_back (n);
                end = juce::jmax (end, n.start + n.length);
            }
        }
        if (d.notes.empty()) return {};
        // from its first bar: a part that starts at bar 5 of a song comes in at bar 1
        double first = 1.0e9;
        for (auto& n : d.notes) first = juce::jmin (first, n.start);
        const double shift = std::floor (first / 4.0 + 1.0e-6) * 4.0;
        for (auto& n : d.notes) n.start -= shift;
        sortNotes (d.notes);
        d.bars = juce::jlimit (1, 64, (int) std::ceil ((end - shift) / 4.0 - 1.0e-6));
        return d;
    }

    juce::String drumTag (const DrumNotes& kit)
    {
        return "drums: " + kit.source;
    }
}
