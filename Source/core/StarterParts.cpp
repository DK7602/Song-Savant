#include "StarterParts.h"
#include <algorithm>
#include <cmath>
#include <set>
#include "KitMap.h"

namespace ss
{
    namespace
    {
        const int majorScale[] = { 0, 2, 4, 5, 7, 9, 11 };
        const int minorScale[] = { 0, 2, 3, 5, 7, 8, 10 };
        constexpr int tick16 = ticksPerQuarter / 4;      // a 16th note
        constexpr int barTicks = ticksPerQuarter * 4;

        int mod12 (int n)   { return ((n % 12) + 12) % 12; }

        // Every chord kind Song Savant knows: what follows the root ("m9", "13", "m7b5"...), how it's shown, and its
        // notes in semitones over the root (9ths, 11ths and 13ths an octave up)
        struct ChordKind { const char* key; const char* shown; std::vector<int> intervals; };
        const std::vector<ChordKind>& chordKinds()
        {
            static const std::vector<ChordKind> kinds {
                { "",        "",        { 0, 4, 7 } },            { "m",       "m",       { 0, 3, 7 } },
                { "5",       "5",       { 0, 7, 12 } },
                { "dim",     "dim",     { 0, 3, 6 } },            { "aug",     "aug",     { 0, 4, 8 } },
                { "sus2",    "sus2",    { 0, 2, 7 } },            { "sus4",    "sus4",    { 0, 5, 7 } },
                { "6",       "6",       { 0, 4, 7, 9 } },         { "m6",      "m6",      { 0, 3, 7, 9 } },
                { "69",      "6/9",     { 0, 4, 7, 9, 14 } },     { "m69",     "m6/9",    { 0, 3, 7, 9, 14 } },
                { "7",       "7",       { 0, 4, 7, 10 } },        { "maj7",    "maj7",    { 0, 4, 7, 11 } },
                { "m7",      "m7",      { 0, 3, 7, 10 } },        { "mmaj7",   "m(maj7)", { 0, 3, 7, 11 } },
                { "dim7",    "dim7",    { 0, 3, 6, 9 } },         { "m7b5",    "m7b5",    { 0, 3, 6, 10 } },
                { "aug7",    "7#5",     { 0, 4, 8, 10 } },        { "7b5",     "7b5",     { 0, 4, 6, 10 } },
                { "7sus4",   "7sus4",   { 0, 5, 7, 10 } },        { "7sus2",   "7sus2",   { 0, 2, 7, 10 } },
                { "add9",    "add9",    { 0, 4, 7, 14 } },        { "madd9",   "madd9",   { 0, 3, 7, 14 } },
                { "add11",   "add11",   { 0, 4, 7, 17 } },
                { "9",       "9",       { 0, 4, 7, 10, 14 } },    { "maj9",    "maj9",    { 0, 4, 7, 11, 14 } },
                { "m9",      "m9",      { 0, 3, 7, 10, 14 } },    { "mmaj9",   "m(maj9)", { 0, 3, 7, 11, 14 } },
                { "9sus4",   "9sus4",   { 0, 5, 7, 10, 14 } },
                { "7b9",     "7b9",     { 0, 4, 7, 10, 13 } },    { "7#9",     "7#9",     { 0, 4, 7, 10, 15 } },
                { "7#11",    "7#11",    { 0, 4, 7, 10, 18 } },    { "maj7#11", "maj7#11", { 0, 4, 7, 11, 18 } },
                { "7b13",    "7b13",    { 0, 4, 7, 10, 20 } },
                { "11",      "11",      { 0, 4, 7, 10, 14, 17 } }, { "m11",    "m11",     { 0, 3, 7, 10, 14, 17 } },
                { "maj11",   "maj11",   { 0, 4, 7, 11, 14, 17 } },
                { "13",      "13",      { 0, 4, 7, 10, 14, 21 } }, { "m13",    "m13",     { 0, 3, 7, 10, 14, 21 } },
                { "maj13",   "maj13",   { 0, 4, 7, 11, 14, 21 } }, { "13sus4", "13sus4",  { 0, 5, 7, 10, 14, 21 } },
            };
            return kinds;
        }

        // What follows the root or numeral, read: "m9", "Maj9", "M7", "-7", "min7", "(maj7)", "ø", "°7", "6/9", "7(b9)"...
        // `minor`: a lower-case numeral (already minor). Nothing when it isn't a chord kind Song Savant knows.
        const ChordKind* findKind (bool minor, juce::String s)
        {
            s = s.trim().removeCharacters (" ()[]{}");
            s = s.replace (juce::String::fromUTF8 ("\xe2\x99\xad"), "b").replace (juce::String::fromUTF8 ("\xe2\x99\xaf"), "#")
                 .replace (juce::String::fromUTF8 ("\xc3\xb8" "7"), "m7b5").replace (juce::String::fromUTF8 ("\xc3\xb8"), "m7b5")
                 .replace (juce::String::fromUTF8 ("\xc3\x98" "7"), "m7b5").replace (juce::String::fromUTF8 ("\xc3\x98"), "m7b5")
                 .replace (juce::String::fromUTF8 ("\xc2\xb0"), "dim").replace (juce::String::fromUTF8 ("\xce\x94"), "maj")
                 .replace (juce::String::fromUTF8 ("\xe2\x96\xb3"), "maj").replace (juce::String::fromUTF8 ("\xe2\x88\x86"), "maj")
                 .replace ("^", "maj");
            // the quality first: major 7th ("maj", "Maj", "ma", "M"), minor ("m", "min", "mi", "-"), or minor with a major 7th
            juce::String q = minor ? "m" : "";
            auto lower = s.toLowerCase();
            auto strip = [&s, &lower] (int n) { s = s.substring (n); lower = s.toLowerCase(); };
            auto majorSeventh = [&s, &lower, &strip]
            {
                if (lower.startsWith ("maj")) { strip (3); return true; }
                if (s.startsWith ("M")) { strip (1); return true; }
                return false;
            };
            if (lower.startsWith ("m7b5") || lower.startsWith ("m7-5")) q = {};            // half-diminished: a kind of its own
            else if (lower.startsWith ("maj") || (lower.startsWith ("ma") && ! lower.startsWith ("mad")))
            {
                q = q == "m" ? "mmaj" : "maj";
                strip (lower.startsWith ("maj") ? 3 : 2);
            }
            else if (lower.startsWith ("mi")) { q = "m"; strip (lower.startsWith ("min") ? 3 : 2); if (majorSeventh()) q = "mmaj"; }
            else if (s.startsWith ("M")) { q = q == "m" ? "mmaj" : "maj"; strip (1); }
            else if (s.startsWith ("m") || s.startsWith ("-")) { q = "m"; strip (1); if (majorSeventh()) q = "mmaj"; }
            // what's left: the number and the alterations
            static const std::vector<std::pair<const char*, const char*>> aliases {
                { "sus", "sus4" }, { "2", "sus2" }, { "4", "sus4" }, { "add2", "add9" }, { "add4", "add11" }, { "6/9", "69" }, { "6add9", "69" },
                { "o", "dim" }, { "o7", "dim7" }, { "+", "aug" }, { "+7", "aug7" }, { "7+", "aug7" }, { "7+5", "aug7" }, { "7#5", "aug7" },
                { "7-5", "7b5" }, { "7-9", "7b9" }, { "7+9", "7#9" }, { "7+11", "7#11" }, { "7-13", "7b13" },
                { "7sus", "7sus4" }, { "sus7", "7sus4" }, { "9sus", "9sus4" }, { "sus9", "9sus4" }, { "13sus", "13sus4" }, { "m7-5", "m7b5" } };
            auto tail = lower;
            for (auto& [from, to] : aliases) if (tail == from) { tail = to; break; }
            const juce::String key = q == "maj" && tail.isEmpty() ? juce::String() : q + tail;
            const auto& kinds = chordKinds();
            for (auto& k : kinds) if (key == k.key) return &k;
            if (minor)                                                  // a lower-case numeral with its own quality: vii°, viiø7
                for (auto& k : kinds)
                    if (tail == k.key && (tail.startsWith ("dim") || tail == "m7b5" || tail.startsWith ("sus") || tail.startsWith ("aug"))) return &k;
            return nullptr;
        }

        // the lenient reading (old songs, numerals): a kind it doesn't know is a plain triad
        std::vector<int> intervalsFor (bool minor, juce::String suffix, juce::String& shown)
        {
            if (const auto* k = findKind (minor, suffix)) { shown = k->shown; return k->intervals; }
            shown = minor ? "m" : "";
            return minor ? std::vector<int> { 0, 3, 7 } : std::vector<int> { 0, 4, 7 };
        }

        int noteIn (int pitchClass, int low)            // the first note of this pitch class at or above `low`
        {
            return low + mod12 (pitchClass - low);
        }

        // ---- the MIDI being built
        struct Writer
        {
            juce::MidiMessageSequence seq;
            void note (int note, double start, double length, int velocity)
            {
                if (note < 0 || note > 127 || length <= 0) return;
                const auto vel = (juce::uint8) juce::jlimit (1, 127, velocity);
                seq.addEvent (juce::MidiMessage::noteOn (1, note, vel), start);
                seq.addEvent (juce::MidiMessage::noteOff (1, note), start + length);
            }
            void chord (const std::vector<int>& notes, double start, double length, int velocity, int strumTicks = 0, bool upward = true)
            {
                for (size_t i = 0; i < notes.size(); ++i)
                {
                    const auto order = upward ? i : notes.size() - 1 - i;
                    note (notes[order], start + (double) (strumTicks * (int) i), length - strumTicks * (int) i, velocity);
                }
            }
            juce::MidiMessageSequence done()
            {
                seq.sort();
                seq.updateMatchedPairs();
                return seq;
            }
        };

        // where a 16th step lands, with the style's swing on the off-16ths
        double stepTick (int bar, int step, int swing)
        {
            double t = bar * barTicks + (step / 2) * (tick16 * 2);
            if (step % 2 == 1) t += 2.0 * tick16 * juce::jlimit (50, 75, swing) / 100.0;
            return t;
        }

        // a chord's notes in a register, as close as possible to the last chord (voice leading)
        std::vector<int> voice (const Chord& c, const std::vector<int>& previous, int low, int high, size_t maxNotes)
        {
            auto pcs = c.pitchClasses();
            if (pcs.size() > maxNotes && pcs.size() >= 4 && c.intervals.size() > 2 && c.intervals[2] == 7)
                pcs.erase (pcs.begin() + 2);                         // drop the (plain) fifth first
            while (pcs.size() > maxNotes)                            // then the 9th under an 11th or 13th (Bb13: Bb D Ab G)
                pcs.erase (pcs.size() >= 5 && c.bass < 0 ? pcs.begin() + 3 : pcs.end() - 1);

            std::vector<int> best;
            double bestCost = 1e9;
            for (size_t rot = 0; rot < pcs.size(); ++rot)
                for (int base = low; base < low + 12; ++base)
                {
                    std::vector<int> v;
                    int n = noteIn (pcs[rot], base);
                    for (size_t i = 0; i < pcs.size(); ++i)
                    {
                        const int pc = pcs[(rot + i) % pcs.size()];
                        if (i > 0) n = noteIn (pc, n + 1);
                        v.push_back (n);
                    }
                    if (v.front() < low || v.back() > high) continue;
                    double cost = 0;
                    if (previous.size() == v.size())
                        for (size_t i = 0; i < v.size(); ++i) cost += std::abs (v[i] - previous[i]);
                    else
                        cost = std::abs ((v.front() + v.back()) / 2.0 - (low + high) / 2.0) * 2.0;
                    cost += (v.back() - v.front()) * 0.1;          // keep it compact
                    if (cost < bestCost) { bestCost = cost; best = v; }
                }
            if (best.empty())
                for (auto pc : pcs) best.push_back (noteIn (pc, low));
            std::sort (best.begin(), best.end());
            return best;
        }

        std::vector<int> scaleOf (const PartsPlan& p, bool pentatonic)
        {
            std::vector<int> s;
            if (pentatonic)
            {
                const int minorPenta[] = { 0, 3, 5, 7, 10 }, majorPenta[] = { 0, 2, 4, 7, 9 };
                for (int i = 0; i < 5; ++i) s.push_back (mod12 (p.tonic() + (p.minor() ? minorPenta[i] : majorPenta[i])));
            }
            else
                for (int i = 0; i < 7; ++i) s.push_back (mod12 (p.tonic() + (p.minor() ? minorScale[i] : majorScale[i])));
            return s;
        }

        // ---- the parts
        juce::MidiMessageSequence drumPart (const PartsPlan& p, const DrumNotes& dn)
        {
            Writer w;
            const auto& g = p.guide.groove;
            juce::Random rng ((juce::int64) p.seed * 7919 + 1);
            // a kit with its own 808 pad (Groove Grabber's), in a style built on the 808: it plays with the kick
            const int pad808 = p.guide.bassStyle.startsWith ("808") ? dn.note ("808") : -1;
            for (int bar = 0; bar < p.bars; ++bar)
            {
                const bool last = bar == p.bars - 1;
                const int offset = g.steps == 32 ? (bar % 2) * 16 : 0;
                for (auto& [lane, pattern] : g.lanes)
                {
                    auto pat = pattern.substring (offset, offset + 16);
                    if (last && g.fill.count (lane) > 0) pat = g.fill.at (lane);
                    // a new idea: now and then an extra kick or a hat roll
                    if (p.seed > 1 && lane == "kick" && bar % 2 == 1 && rng.nextInt (3) == 0)
                    {
                        const int s = 12 + rng.nextInt (4);
                        if (pat[s] == '.') pat = pat.substring (0, s) + "o" + pat.substring (s + 1);
                    }
                    const int noteNum = dn.note (lane);
                    if (noteNum < 0) continue;
                    const int with808 = lane == "kick" ? pad808 : -1;
                    for (int step = 0; step < 16 && step < pat.length(); ++step)
                    {
                        const auto c = pat[step];
                        const double t = stepTick (bar, step, g.swing);
                        if (with808 >= 0 && (c == 'X' || c == 'x' || c == 'o'))
                            w.note (with808, t, 240, c == 'X' ? 112 : c == 'x' ? 98 : 76);
                        switch (c)
                        {
                            case 'X': w.note (noteNum, t, 60, 122); break;
                            case 'x': w.note (noteNum, t, 60, 100); break;
                            case 'o': w.note (noteNum, t, 60, 72); break;
                            case 'g': w.note (noteNum, t, 60, 42); break;
                            case 'r': w.note (noteNum, t, 30, 92); w.note (noteNum, t + tick16 / 2.0, 30, 70); break;
                            case 't': for (int i = 0; i < 3; ++i) w.note (noteNum, t + i * tick16 / 3.0, 25, 80 - i * 6); break;
                            default: break;
                        }
                    }
                }
                // the fill takes over the lanes it names in the last bar; lanes it adds play too
                if (last)
                    for (auto& [lane, pat] : g.fill)
                        if (g.lanes.count (lane) == 0)
                        {
                            const int noteNum = dn.note (lane);
                            for (int step = 0; step < 16 && noteNum >= 0; ++step)
                                if (pat[step] != '.') w.note (noteNum, stepTick (bar, step, g.swing), 60, pat[step] == 'g' ? 42 : 96);
                        }
                if (g.crash && (bar == 0 || bar == p.bars / 2)) w.note (dn.note ("crash"), bar * barTicks, 240, 110);
            }
            return w.done();
        }

        std::vector<int> kickSteps (const PartsPlan& p, int bar)
        {
            std::vector<int> steps;
            const auto& g = p.guide.groove;
            auto it = g.lanes.find ("kick");
            if (it != g.lanes.end())
            {
                const int offset = g.steps == 32 ? (bar % 2) * 16 : 0;
                for (int s = 0; s < 16; ++s)
                    if (it->second[offset + s] != '.' && it->second[offset + s] != 'g') steps.push_back (s);
            }
            if (steps.empty()) steps = { 0, 8 };
            return steps;
        }

        juce::MidiMessageSequence bassPart (const PartsPlan& p)
        {
            Writer w;
            const auto style = p.guide.bassStyle;
            const int swing = p.guide.groove.swing;
            juce::Random rng ((juce::int64) p.seed * 104729 + 2);
            const int low = style.startsWith ("808") ? 26 : 28;      // 808s sit a little lower
            for (int bar = 0; bar < p.bars; ++bar)
            {
                const auto& c = p.chords[(size_t) bar];
                const auto& next = p.chords[(size_t) ((bar + 1) % p.bars)];
                const int root = noteIn (c.lowest(), low);                // (G/B: the B)
                const int nextRoot = noteIn (next.lowest(), low);
                const int fifth = root + 7 <= low + 14 ? root + 7 : root - 5;
                const double b = bar * barTicks;

                if (style == "808" || style == "808glide" || style == "rootkick")
                {
                    const auto steps = kickSteps (p, bar);
                    for (size_t i = 0; i < steps.size(); ++i)
                    {
                        const double start = stepTick (bar, steps[i], swing);
                        const double end = i + 1 < steps.size() ? stepTick (bar, steps[i + 1], swing) : (bar + 1) * (double) barTicks;
                        int n = root;
                        bool glide = false;
                        if (style == "808glide" && i > 0 && rng.nextInt (3) == 0) { n = rng.nextBool() ? root + 7 : root + (c.pitchClasses().size() > 1 ? c.intervals[1] : 12); glide = true; }
                        if (style == "808" && bar % 4 == 3 && i + 1 == steps.size() && steps.size() > 1) { n = root + 12; glide = true; }
                        const double len = style == "rootkick" ? std::min (end - start - 20.0, 2.0 * tick16) : end - start - (glide ? -40.0 : 20.0);
                        w.note (n, start, std::max (60.0, len), glide ? 100 : 112);
                    }
                }
                else if (style == "rootfifth")
                {
                    w.note (root, b, 2 * ticksPerQuarter - 40, 100);
                    w.note (fifth, b + 2 * ticksPerQuarter, ticksPerQuarter - 30, 90);
                    // walk into the next chord
                    const int approach = nextRoot + (nextRoot > root ? -1 : 1);
                    w.note (next.lowest() != c.lowest() ? approach : root + 12, b + 3 * ticksPerQuarter, ticksPerQuarter - 30, 85);
                }
                else if (style == "eighths")
                {
                    for (int e = 0; e < 8; ++e)
                    {
                        int n = root;
                        if (bar % 2 == 1 && e == 6) n = root + 12;
                        if (bar % 2 == 1 && e == 7) n = fifth;
                        w.note (n, b + e * 2 * tick16, 2 * tick16 - 30, e % 2 == 0 ? 105 : 85);
                    }
                }
                else if (style == "offbeat")
                {
                    for (int beat = 0; beat < 4; ++beat)
                        w.note (beat == 3 && bar % 2 == 1 ? root + 12 : root, b + beat * ticksPerQuarter + 2 * tick16, tick16 + 50, 105);
                }
                else if (style == "octave")
                {
                    for (int e = 0; e < 8; ++e) w.note (e % 2 == 0 ? root : root + 12, b + e * 2 * tick16, 2 * tick16 - 40, e % 2 == 0 ? 108 : 92);
                }
                else if (style == "funk")
                {
                    const char* pat = "x..x..x...x.x..x";
                    for (int s = 0; s < 16; ++s)
                        if (pat[s] == 'x')
                        {
                            int n = root;
                            if (s == 3 || s == 12) n = root + 12;
                            if (s == 15) n = root + 10 <= root + 12 ? root + 10 : root;
                            w.note (n, stepTick (bar, s, swing), tick16 + 20, s == 0 ? 115 : 92);
                        }
                }
                else if (style == "rnb")
                {
                    w.note (root, b, 5 * tick16, 105);
                    w.note (fifth, stepTick (bar, 6, swing), 2 * tick16, 88);
                    w.note (root, stepTick (bar, 10, swing), 3 * tick16, 92);
                    if (next.lowest() != c.lowest()) w.note (nextRoot + (nextRoot > root ? -1 : 1), stepTick (bar, 14, swing), 2 * tick16 - 20, 84);
                }
                else if (style == "rolling")
                {
                    for (int s = 0; s < 16; ++s)
                        if (s % 4 >= 2) w.note (root, stepTick (bar, s, swing), tick16 - 20, s % 4 == 2 ? 100 : 80);
                }
                else if (style == "wobble")
                {
                    for (int e = 0; e < 8; ++e) w.note (e >= 6 && bar % 2 == 1 ? root + 12 : root, b + e * 2 * tick16, 2 * tick16 - 10, e % 2 == 0 ? 110 : 90);
                }
                else // "sustain": long roots, doubled an octave up in the second half
                {
                    w.note (root, b, barTicks - 30, 96);
                    if (bar >= p.bars / 2) w.note (root + 12, b, barTicks - 30, 80);
                }
            }
            return w.done();
        }

        juce::MidiMessageSequence chordPart (const PartsPlan& p, const juce::String& style)
        {
            Writer w;
            const int swing = p.guide.groove.swing;
            std::vector<int> prev;
            for (int bar = 0; bar < p.bars; ++bar)
            {
                const auto& c = p.chords[(size_t) bar];
                const double b = bar * barTicks;
                if (style == "strum")
                {
                    // a guitar shape: low root, fifth, octave, third, fifth
                    const int r = noteIn (c.root, 40);
                    std::vector<int> shape { r, r + 7, r + 12 };
                    auto pcs = c.pitchClasses();
                    if (pcs.size() > 1) shape.push_back (noteIn (pcs[1], r + 13));
                    shape.push_back (r + 19);
                    // D . D U . U D U
                    const int steps[] = { 0, 4, 6, 10, 12, 14 };
                    const bool down[] = { true, true, false, false, true, false };
                    for (int i = 0; i < 6; ++i)
                    {
                        const double t = stepTick (bar, steps[i], swing);
                        const double len = (i < 5 ? stepTick (bar, steps[i + 1], swing) : b + barTicks) - t - 10;
                        if (down[i]) w.chord (shape, t, len, i == 0 ? 100 : 86, 10, true);
                        else w.chord (std::vector<int> (shape.end() - 3, shape.end()), t, len, 66, 8, false);
                    }
                }
                else if (style == "power")
                {
                    const int r = noteIn (c.root, 40);
                    for (int e = 0; e < 8; ++e) w.chord ({ r, r + 7, r + 12 }, b + e * 2 * tick16, 2 * tick16 - 50, e % 2 == 0 ? 108 : 88);
                }
                else if (style == "stabs")
                {
                    const auto v = voice (c, prev, 60, 79, 4);
                    prev = v;
                    const bool funky = swing > 51;
                    const char* pat = funky ? "x..x..x...x..x.." : "..x...x...x...x.";
                    for (int s = 0; s < 16; ++s)
                        if (pat[s] == 'x') w.chord (v, stepTick (bar, s, swing), tick16 - 10, 96);
                }
                else if (style == "neo" || style == "organ")
                {
                    const auto v = voice (c, prev, 55, 77, 4);
                    prev = v;
                    if (style == "organ")
                    {
                        w.chord (v, b, barTicks - 2 * tick16, 84);
                        w.chord (v, stepTick (bar, 10, swing), 2 * tick16, 90);
                        // a walk-up into the next chord: the next chord a half step lower, on the last 16th (not in the last
                        // bar: what comes after it is the next section's, which this part can't know)
                        if (bar % 2 == 1 && bar + 1 < p.bars)
                        {
                            auto walk = voice (p.chords[(size_t) ((bar + 1) % p.bars)], v, 55, 77, 4);
                            for (auto& n : walk) --n;
                            w.chord (walk, stepTick (bar, 14, swing), 2 * tick16 - 20, 82);
                        }
                    }
                    else
                    {
                        w.chord (v, b, 5 * tick16, 88);
                        w.chord (v, stepTick (bar, 6, swing), 2 * tick16, 76);
                        w.chord (v, stepTick (bar, 10, swing), 4 * tick16 - 20, 80);
                    }
                }
                else if (style == "ballad")
                {
                    const int r = noteIn (c.root, 36);
                    w.chord ({ r, r + 12 }, b, barTicks - 30, 84);
                    const auto v = voice (c, prev, 55, 76, 3);
                    prev = v;
                    for (int e = 0; e < 8; ++e)            // the right hand broken into 8ths
                        w.note (v[(size_t) (e % 2 == 0 ? (e / 2) % v.size() : (e / 2 + 1) % v.size())], b + e * 2 * tick16, 2 * tick16 + 60, e == 0 ? 82 : 70);
                }
                else if (style == "pluck" || style == "arp")
                {
                    const auto v = voice (c, prev, style == "arp" ? 60 : 57, style == "arp" ? 84 : 79, 4);
                    prev = v;
                    std::vector<int> up = v;
                    up.push_back (v.front() + 12);
                    const int n = style == "arp" ? 16 : 8;
                    const int len = style == "arp" ? tick16 : 2 * tick16;
                    for (int i = 0; i < n; ++i)
                    {
                        const int idx = i % (int) (2 * up.size() - 2);
                        const int k = idx < (int) up.size() ? idx : (int) (2 * up.size() - 2) - idx;
                        w.note (up[(size_t) k], b + i * len, len - 20, i == 0 ? 92 : 78);
                    }
                }
                else // "pad"
                {
                    const auto v = voice (c, prev, 55, 79, 4);
                    prev = v;
                    w.chord (v, b, barTicks - 20, 78);
                }
            }
            return w.done();
        }

        juce::MidiMessageSequence padPart (const PartsPlan& p)
        {
            Writer w;
            std::vector<int> prev;
            for (int bar = 0; bar < p.bars; ++bar)
            {
                const auto v = voice (p.chords[(size_t) bar], prev, 57, 81, 4);
                prev = v;
                w.chord (v, bar * barTicks, barTicks - 20, 74);
            }
            return w.done();
        }

        juce::MidiMessageSequence hookPart (const PartsPlan& p)
        {
            Writer w;
            const auto style = p.guide.melodyStyle;
            juce::Random rng ((juce::int64) p.seed * 15485863 + 3);
            const int swing = p.guide.groove.swing;

            if (style == "arp")
            {
                auto plan = p;
                return chordPart (plan, "arp");
            }

            // the rhythm of a two-bar phrase (16th steps)
            juce::String rhythm;
            int low = 67, high = 86;
            bool pentatonic = false;
            if (style == "bells")       { rhythm = "x..x..x.x..x..x.x..x..x.x.x.x..."; low = 72; high = 91; pentatonic = true; }
            else if (style == "riff")   { rhythm = "x.xx..x.x.xx..x.x.xx..x.x..x.xx."; low = 40; high = 55; pentatonic = true; }
            else if (style == "fills")  { rhythm = "........................x.x.xxx."; low = 62; high = 79; pentatonic = true; }
            else if (style == "swells") { rhythm = "x.......x.......x..............."; low = 67; high = 84; }
            else                        { rhythm = "x...x.x...x.x...x...x.x.x......."; }

            // a little variety with each new idea: shift some notes by a 16th
            if (p.seed > 1)
                for (int i = 1; i + 1 < rhythm.length(); ++i)
                    if (rhythm[i] == 'x' && rhythm[i + 1] == '.' && rng.nextInt (4) == 0)
                        rhythm = rhythm.substring (0, i) + ".x" + rhythm.substring (i + 2);

            std::vector<int> onsets;
            for (int i = 0; i < rhythm.length(); ++i) if (rhythm[i] == 'x') onsets.push_back (i);
            // the shape of the phrase: steps up or down the scale
            std::vector<int> moves;
            for (size_t i = 0; i < onsets.size(); ++i) moves.push_back (rng.nextInt (5) - 2);

            const auto scale = scaleOf (p, pentatonic);
            auto scaleIndex = [&scale] (int note)
            {
                int best = 0, bestD = 99;
                for (int i = 0; i < (int) scale.size(); ++i)
                {
                    const int d = std::abs (mod12 (note - scale[(size_t) i]));
                    if (std::min (d, 12 - d) < bestD) { bestD = std::min (d, 12 - d); best = i; }
                }
                return best;
            };
            auto stepScale = [&] (int note, int move)
            {
                int idx = scaleIndex (note), oct = (note - mod12 (note)) / 12;
                int pc = mod12 (note);
                // snap to the scale first
                int n = oct * 12 + scale[(size_t) idx];
                if (std::abs (n - note) > 6) n += n < note ? 12 : -12;
                (void) pc;
                for (int m = 0; m < std::abs (move); ++m)
                {
                    idx += move > 0 ? 1 : -1;
                    if (idx >= (int) scale.size()) { idx = 0; }
                    if (idx < 0) { idx = (int) scale.size() - 1; }
                    const int target = scale[(size_t) idx];
                    if (move > 0) { do ++n; while (mod12 (n) != target); }
                    else          { do --n; while (mod12 (n) != target); }
                }
                return n;
            };
            auto nearestChordTone = [] (const Chord& c, int near)
            {
                int best = near, bestD = 99;
                for (auto pc : c.pitchClasses())
                    for (int o = -1; o <= 1; ++o)
                    {
                        const int n = noteIn (pc, near - 6) + o * 12;
                        if (std::abs (n - near) < bestD) { bestD = std::abs (n - near); best = n; }
                    }
                return best;
            };
            auto fold = [low, high] (int n) { while (n < low) n += 12; while (n > high) n -= 12; return n; };

            int note = fold (nearestChordTone (p.chords[0], (low + high) / 2));
            for (int block = 0; block < p.bars / 2; ++block)
            {
                for (size_t i = 0; i < onsets.size(); ++i)
                {
                    const int step = onsets[i];
                    const int bar = block * 2 + step / 16;
                    if (bar >= p.bars) break;
                    const auto& c = p.chords[(size_t) bar];
                    const bool strong = step % 8 == 0;
                    if (style == "riff")
                    {
                        // root, a 3rd or 4th up, the 5th: the middle one stays in the key (else it's the chord's own 3rd)
                        int up = i % 3 == 2 ? 7 : i % 3 == 1 ? (p.minor() ? 3 : 5) : 0;
                        if (i % 3 == 1)
                        {
                            const auto key = scaleOf (p, false);
                            if (std::find (key.begin(), key.end(), mod12 (c.root + up)) == key.end())
                                up = c.intervals.size() >= 2 ? c.intervals[1] : 4;
                        }
                        note = fold (noteIn (c.root, low) + up);
                    }
                    else if (strong || i == 0)
                        note = fold (nearestChordTone (c, stepScale (note, moves[i])));
                    else
                        note = fold (stepScale (note, moves[i]));
                    const int nextStep = i + 1 < onsets.size() ? onsets[i + 1] : 32;
                    double len = (nextStep - step) * tick16 - 20.0;
                    if (style == "bells") len = std::min (len, 4.0 * tick16);
                    if (style == "swells") len = (nextStep - step) * tick16 - 10.0;
                    // the last phrase ends on the home note
                    const bool lastNote = block == p.bars / 2 - 1 && i + 1 == onsets.size();
                    if (lastNote && style != "riff")
                    {
                        note = fold (noteIn (p.tonic(), note - 6));
                        len = std::max (len, 4.0 * tick16);
                    }
                    w.note (note, stepTick (block * 2 + step / 16, step % 16, swing), len, strong ? 100 : 84);
                }
            }
            return w.done();
        }
    }

    //==============================================================================
    int keyOfChords (const std::vector<Chord>& chords)
    {
        if (chords.empty()) return -1;
        int best = -1;
        double bestScore = -1.0e9;
        for (int key = 0; key < 24; ++key)
        {
            const bool minor = key >= 12;
            const int tonic = key % 12;
            // the key's notes (a minor key's raised 7th counts: its V chord is major)
            static const int majorSteps[] = { 0, 2, 4, 5, 7, 9, 11 }, minorSteps[] = { 0, 2, 3, 5, 7, 8, 10, 11 };
            bool inKey[12] = {};
            if (minor) for (int st : minorSteps) inKey[(tonic + st) % 12] = true;
            else for (int st : majorSteps) inKey[(tonic + st) % 12] = true;
            double score = 0.0;
            for (size_t i = 0; i < chords.size(); ++i)
            {
                const auto& c = chords[i];
                for (int pc : c.pitchClasses()) score += inKey[pc] ? 1.0 : -1.5;
                const auto has = [&c] (int interval) { return std::find (c.intervals.begin(), c.intervals.end(), interval) != c.intervals.end(); };
                const bool majorThird = has (4), minorThird = has (3) && ! has (4);
                const int root = mod12 (c.root);
                if (root == tonic && (minor ? minorThird : majorThird))
                    score += (i == 0 || i + 1 == chords.size()) ? 4.0 : 2.0;      // its home chord (first or last: more so)
                if (root == (tonic + 7) % 12 && majorThird) score += 1.5;         // its V chord
            }
            if (minor) score -= 0.25;                     // a tie (the same notes): the major key
            if (score > bestScore) { bestScore = score; best = key; }
        }
        return best;
    }

    std::vector<int> Chord::pitchClasses() const
    {
        std::vector<int> v;
        for (auto i : intervals)
        {
            const int pc = mod12 (root + i);
            if (std::find (v.begin(), v.end(), pc) == v.end()) v.push_back (pc);
        }
        if (bass >= 0 && std::find (v.begin(), v.end(), mod12 (bass)) == v.end()) v.push_back (mod12 (bass));   // C/Bb: the Bb too
        return v;
    }

    juce::String pitchName (int pc, bool flats)
    {
        static const char* sharps[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* flatNames[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        return (flats ? flatNames : sharps)[mod12 (pc)];
    }

    bool keyUsesFlats (int key, KeySpelling spelling)
    {
        if (key < 0 || key > 23) return false;
        // a key on a black note: as you spelled it (Gb Major: flats, D# Minor: sharps)
        if (keyHasTwoNames (key) && spelling != KeySpelling::usual) return spelling == KeySpelling::flats;
        // F, Bb, Eb, Ab, Db major, and D, G, C, F, Bb, Eb minor (the usual names; F# major, C# and G# minor: sharps)
        const int pc = key % 12;
        if (key < 12) return pc == 5 || pc == 10 || pc == 3 || pc == 8 || pc == 1;
        return pc == 2 || pc == 7 || pc == 0 || pc == 5 || pc == 10 || pc == 3;
    }

    juce::String noteNameInKey (int pitchClass, int key, KeySpelling spelling)
    {
        const int pc = mod12 (pitchClass);
        if (key < 0 || key > 23) return pitchName (pc, false);
        const bool minor = key >= 12;
        const int degree = mod12 (pc - key % 12);
        const auto* scale = minor ? minorScale : majorScale;
        if (std::find (scale, scale + 7, degree) != scale + 7) return pitchName (pc, keyUsesFlats (key, spelling));
        // from outside the key: major's b2, b3, b6, b7 flat and its #4 sharp; minor's b2 and b5 flat (Bb and Eb in A
        // minor) and its raised 3rd, 6th and 7th sharp (C#, F#, G#)
        return pitchName (pc, minor ? (degree == 1 || degree == 6) : degree != 6);
    }

    namespace
    {
        // "C", "F#", "Bb", "eb": the pitch class and whether it was written with a flat; -1 when it isn't a note name
        int readNote (const juce::String& s, int& used, bool& flat)
        {
            static const juce::String letters ("CDEFGAB");
            static const int naturals[] = { 0, 2, 4, 5, 7, 9, 11 };
            used = 0;
            flat = false;
            if (s.isEmpty()) return -1;
            const int li = letters.indexOfChar (juce::CharacterFunctions::toUpperCase (s[0]));
            if (li < 0) return -1;
            int pc = naturals[li];
            used = 1;
            const auto sharpSign = juce::String::fromUTF8 ("\xe2\x99\xaf"), flatSign = juce::String::fromUTF8 ("\xe2\x99\xad");
            const auto rest = s.substring (1);
            if (rest.startsWith ("#") || rest.startsWith (sharpSign)) { ++pc; used = rest.startsWith ("#") ? 2 : 1 + sharpSign.length(); }
            else if (rest.startsWith ("b") || rest.startsWith (flatSign)) { --pc; flat = true; used = rest.startsWith ("b") ? 2 : 1 + flatSign.length(); }
            return ((pc % 12) + 12) % 12;
        }

        std::optional<Chord> readChord (const juce::String& text, bool strict)
        {
            // "6/9" is a kind, not a bass note
            auto s = text.trim().replace ("6/9", "69");
            juce::String over;
            if (s.containsChar ('/')) { over = s.fromFirstOccurrenceOf ("/", false, false).trim(); s = s.upToFirstOccurrenceOf ("/", false, false).trim(); }
            int used = 0;
            bool flats = false;
            const int root = readNote (s, used, flats);
            if (root < 0) return {};
            const auto* kind = findKind (false, s.substring (used));
            if (kind == nullptr && strict) return {};
            Chord c;
            c.root = root;
            juce::String shown;
            if (kind != nullptr) { c.intervals = kind->intervals; shown = kind->shown; }
            else
            {
                // (an old song's name it doesn't know: the plain major or minor chord)
                const auto rest = s.substring (used).trim();
                const bool minor = (rest.startsWith ("m") && ! rest.toLowerCase().startsWith ("maj")) || rest.startsWith ("-");
                c.intervals = intervalsFor (minor, {}, shown);
            }
            c.name = pitchName (c.root, flats) + shown;
            if (over.isNotEmpty())
            {
                // G/B: the B in the bass
                int bassUsed = 0;
                bool bassFlat = false;
                const int bass = readNote (over, bassUsed, bassFlat);
                if (bass < 0 || bassUsed != over.length())
                {
                    if (strict) return {};
                }
                else if (bass != c.root)
                {
                    c.bass = bass;
                    c.name << "/" << pitchName (bass, bassUsed == 1 ? flats : bassFlat);     // (a natural: the same either way)
                }
            }
            return c;
        }
    }

    std::optional<Chord> chordFromName (const juce::String& text)    { return readChord (text, false); }

    juce::StringArray chordKindNames()
    {
        juce::StringArray out;
        for (auto& k : chordKinds()) out.add (k.shown);
        return out;
    }
    std::optional<Chord> chordFromTyped (const juce::String& text)   { return readChord (text, true); }

    juce::StringArray chordsFromTyped (const juce::String& text, juce::String& notKnown)
    {
        // "Fm9 Bb13 Ebmaj9 Cm9", "Am | F | C | G", "Am, F, C, G", "Am - F - C - G": one chord each
        juce::StringArray words;
        words.addTokens (text.replace ("|", " ").replace (",", " ").replace (" - ", " "), " \t\n", "");
        words.removeEmptyStrings();
        words.removeString ("-");
        juce::StringArray out;
        notKnown.clear();
        for (auto& w : words)
        {
            if (auto c = chordFromTyped (w)) out.add (c->name);
            else if (notKnown.isEmpty()) notKnown = w;
        }
        return out;
    }

    int typedLength (const juce::String& inBrackets, bool onto)
    {
        auto t = inBrackets.trim().toLowerCase();
        bool dotted = false;
        if (t.startsWith ("dotted ")) { dotted = true; t = t.substring (7).trim(); }
        if (t.endsWith (" note")) t = t.dropLastCharacters (5).trim();
        if (t.endsWithChar ('.') && t.containsChar ('/')) { dotted = true; t = t.dropLastCharacters (1).trim(); }
        double beats = -1.0;
        bool word = false;
        const std::pair<const char*, double> names[] = { { "whole", 4.0 }, { "half", 2.0 }, { "quarter", 1.0 }, { "8th", 0.5 }, { "eighth", 0.5 },
                                                         { "16th", 0.25 }, { "sixteenth", 0.25 } };
        for (auto& [name, b] : names) if (t == name) { beats = b; word = true; }
        if (beats < 0.0 && t.containsChar ('/'))
        {
            // a note length: 1/8 is an 8th (half a beat), 1/4 a beat, 3/8 three 8ths
            const auto top = t.upToFirstOccurrenceOf ("/", false, false).trim(), bottom = t.fromFirstOccurrenceOf ("/", false, false).trim();
            if (! top.containsOnly ("0123456789") || ! bottom.containsOnly ("0123456789") || top.isEmpty() || bottom.isEmpty()) return 0;
            const int a = top.getIntValue(), b = bottom.getIntValue();
            if (a <= 0 || b <= 0) return -1;
            beats = 4.0 * a / b;
            word = true;
        }
        if (beats < 0.0)
        {
            // beats: "1", "2 beats", "1.5", ".5"
            auto n = t;
            if (n.endsWith ("beats")) { n = n.dropLastCharacters (5).trim(); word = true; }
            else if (n.endsWith ("beat")) { n = n.dropLastCharacters (4).trim(); word = true; }
            if (n.isEmpty() || ! n.containsOnly ("0123456789.") || n.indexOfChar ('.') != n.lastIndexOfChar ('.') || n == ".") return 0;
            const bool decimal = n.containsChar ('.');
            beats = n.getDoubleValue();
            // "C7(9)" is a chord: a whole number written onto the chord is a length only up to 4
            if (onto && ! word && ! decimal && beats > 4.0) return 0;
            if (decimal) word = true;
        }
        juce::ignoreUnused (word);
        if (dotted) beats *= 1.5;
        const double steps = beats * stepsPerBeat;
        if (beats <= 0.0 || std::abs (steps - std::round (steps)) > 1.0e-6 || steps > 16 * stepsPerBeat) return -1;
        return (int) std::lround (steps);
    }

    std::vector<TypedChord> chordsWithBeats (const juce::String& text, juce::String& notKnown)
    {
        notKnown.clear();
        // "(1)", "(2 beats)", "(1/8)", "(.5)": a chord's length, as " @N " in 16ths ("C7(9)" is a chord: only 1..4
        // when it's written onto the chord, any number up to 16 with a space before it or the word "beat")
        juce::String t;
        for (int i = 0; i < text.length();)
        {
            if (text[i] == '(')
            {
                const int close = text.indexOfChar (i, ')');
                if (close > i)
                {
                    const bool spaced = i == 0 || text[i - 1] == ' ' || text[i - 1] == ',';
                    const int steps = typedLength (text.substring (i + 1, close), ! spaced);
                    if (steps > 0)
                    {
                        t << " @" << steps << " ";
                        i = close + 1;
                        continue;
                    }
                    if (steps < 0)
                    {
                        // a length it can't place: say which (a triplet, shorter than a 16th...)
                        if (notKnown.isEmpty()) notKnown = text.substring (i, close + 1);
                        i = close + 1;
                        continue;
                    }
                }
            }
            t += text[i];
            ++i;
        }
        t = t.replace (",", " ").replace (" - ", " ").replace (";", " ");

        struct Item { juce::String name; int steps = -1, holds = 0; };
        auto read = [&notKnown] (const juce::String& part, bool bars)
        {
            std::vector<Item> items;
            juce::StringArray words;
            words.addTokens (part, " \t\n\r", "");
            for (auto w : words)
            {
                while (w.endsWithChar ('.')) w = w.dropLastCharacters (1);     // "(1 beat). Bb7": the full stop
                if (w.isEmpty() || w == "-") continue;
                if (w.startsWithChar ('@')) { if (! items.empty() && items.back().steps < 0) items.back().steps = w.substring (1).getIntValue(); continue; }
                if (w == "/" && bars && ! items.empty()) { ++items.back().holds; continue; }
                if (auto c = chordFromTyped (w)) items.push_back ({ c->name });
                else if (notKnown.isEmpty()) notKnown = w;
            }
            return items;
        };

        std::vector<TypedChord> out;
        if (! t.containsChar ('|'))
        {
            for (auto& it : read (t, false)) out.push_back ({ it.name, juce::jmax (0, it.steps) });
            return out;
        }
        // bar lines: the chords between two share that bar (whole beats where they can)
        const int perBar = 4 * stepsPerBeat;
        for (auto& bar : juce::StringArray::fromTokens (t, "|", ""))
        {
            auto items = read (bar, true);
            if (items.empty()) continue;
            bool slashes = false;
            for (auto& it : items) slashes = slashes || it.holds > 0;
            int given = 0, open = 0;
            for (auto& it : items) { if (it.steps > 0) given += it.steps; else ++open; }
            const int left = juce::jmax (open * stepsPerBeat, perBar - given);
            int share = open > 0 ? (left / open) / stepsPerBeat * stepsPerBeat : 0;
            if (open > 0 && share == 0) share = juce::jmax (1, left / open);
            int seen = 0;
            for (auto& it : items)
            {
                int st = it.steps;
                if (st <= 0) st = slashes ? stepsPerBeat * (1 + it.holds) : (++seen == open ? left - share * (open - 1) : share);   // the last one: what's left
                out.push_back ({ it.name, st });
            }
            out.back().steps = 0;                   // the bar's last chord: to its end (the next bar line starts the next bar)
        }
        return out;
    }

    std::optional<Chord> chordFromRoman (const juce::String& numeral, int tonic, bool minorMode, bool flats)
    {
        auto s = numeral.trim();
        int accidental = 0;
        if (s.startsWith ("b")) { accidental = -1; s = s.substring (1); }
        else if (s.startsWith ("#")) { accidental = 1; s = s.substring (1); }
        static const char* romans[] = { "VII", "VI", "IV", "V", "III", "II", "I" };
        static const int degrees[] = { 6, 5, 3, 4, 2, 1, 0 };
        for (int i = 0; i < 7; ++i)
        {
            const juce::String r (romans[i]);
            if (! s.startsWithIgnoreCase (r)) continue;
            const auto written = s.substring (0, r.length());
            const bool lower = written == written.toLowerCase();
            const int deg = degrees[i];
            Chord c;
            c.root = mod12 (tonic + (minorMode ? minorScale[deg] : majorScale[deg]) + accidental);
            juce::String shown;
            c.intervals = intervalsFor (lower, s.substring (r.length()), shown);
            c.name = pitchName (c.root, accidental < 0 || (flats && accidental == 0)) + shown;     // bVII: flat, #iv: sharp
            return c;
        }
        return {};
    }

    juce::String PartsPlan::chordLine() const
    {
        juce::StringArray names;
        for (size_t i = 0; i < chords.size() && i < 4; ++i) names.add (chords[i].name);
        bool repeats = chords.size() > 4;
        for (size_t i = 4; i < chords.size(); ++i) repeats = repeats && chords[i].name == chords[i % 4].name;
        if (! repeats) for (size_t i = 4; i < chords.size(); ++i) names.add (chords[i].name);
        return names.joinIntoString (" - ");
    }

    juce::String progressionInKey (const juce::StringArray& prog, int key, KeySpelling spelling)
    {
        if (prog.isEmpty()) return {};
        auto first = prog[0];
        if (first.startsWith ("b") || first.startsWith ("#")) first = first.substring (1);
        const bool progMinor = first.isNotEmpty() && juce::CharacterFunctions::isLowerCase (first[0]);
        int tonic = key % 12;
        if (progMinor && key < 12) tonic = mod12 (tonic + 9);
        if (! progMinor && key >= 12) tonic = mod12 (tonic + 3);
        juce::StringArray names;
        for (auto& n : prog)
            if (auto c = chordFromRoman (n, tonic, progMinor, keyUsesFlats (key, spelling))) names.add (c->name);
        return names.joinIntoString (" - ");
    }

    namespace
    {
        bool isMinorProgression (const juce::StringArray& prog)
        {
            auto first = prog[0];
            if (first.startsWith ("b") || first.startsWith ("#")) first = first.substring (1);
            return first.isNotEmpty() && juce::CharacterFunctions::isLowerCase (first[0]);
        }

        // the style's progressions, the ones in the song's mode first
        std::vector<const juce::StringArray*> orderedProgressions (const PartsPlan& p)
        {
            std::vector<const juce::StringArray*> fitting, others;
            for (auto& prog : p.guide.progressions) (isMinorProgression (prog) == p.minor() ? fitting : others).push_back (&prog);
            for (auto* o : others) fitting.push_back (o);
            return fitting;
        }

        const juce::StringArray& progressionFor (const PartsPlan& p, int index)
        {
            const auto list = orderedProgressions (p);
            return *list[(size_t) (((int) p.seed - 1 + index) % (int) list.size())];
        }
    }

    std::vector<Chord> progressionChords (const PartsPlan& p, int index, int bars)
    {
        std::vector<Chord> out;
        if (p.guide.progressions.empty()) return out;
        const auto& prog = progressionFor (p, index);
        // a minor progression in a major key is played from the relative minor (and the other way round)
        const bool progMinor = isMinorProgression (prog);
        int tonic = p.tonic();
        if (progMinor && ! p.minor()) tonic = mod12 (tonic + 9);
        if (! progMinor && p.minor()) tonic = mod12 (tonic + 3);
        for (int bar = 0; bar < bars; ++bar)
        {
            auto c = chordFromRoman (prog[bar % prog.size()], tonic, progMinor, p.flats());
            out.push_back (c ? *c : Chord { tonic, { 0, 4, 7 }, pitchName (tonic, p.flats()) });
        }
        return out;
    }

    PartsPlan planParts (const SongBrief& brief, const juce::StringArray& songChords, juce::uint32 seed)
    {
        PartsPlan p;
        p.seed = std::max<juce::uint32> (1, seed);
        p.guide = styleGuide (brief.genre, brief.styleId);
        double styleBpm = 0;
        if (auto* s = brief.style()) styleBpm = s->bpm;
        if (styleBpm <= 0) for (auto* s : stylesFor (brief.genre)) if (s->isGeneral()) styleBpm = s->bpm;
        p.bpm = brief.bpm > 0 ? brief.bpm : (styleBpm > 0 ? styleBpm : 120.0);


        // the key: the song's, or the one the style's progressions suit
        p.keyGiven = brief.key >= 0;
        if (p.keyGiven) { p.key = brief.key; p.spelling = brief.keySpelling; }
        else
        {
            int minors = 0;
            for (auto& prog : p.guide.progressions) if (isMinorProgression (prog)) ++minors;
            p.key = minors * 2 >= (int) p.guide.progressions.size() ? 21 : 0;     // A minor or C major
        }
        const bool flats = p.flats();

        // the chords: from the Key Compass song when there is one
        for (auto& name : songChords)
            if (auto c = chordFromName (name)) p.chords.push_back (*c);
        if (! p.chords.empty())
        {
            const auto n = p.chords.size();
            for (size_t i = n; i < (size_t) p.bars; ++i) p.chords.push_back (p.chords[i % n]);
            p.chords.resize ((size_t) p.bars);
            p.chordSource = "your Key Compass song";
            return p;
        }

        // otherwise one of the style's progressions, preferring ones in the song's mode; each new idea takes the next
        p.chords = progressionChords (p, 0, p.bars);
        p.chordSource = p.guide.name + ": " + progressionFor (p, 0).joinIntoString (" - ");
        juce::ignoreUnused (flats);
        return p;
    }

    PartType partTypeFor (const PartSpec& part)
    {
        const auto role = part.role.toLowerCase();
        for (auto* w : { "lead", "melody", "hook", "fiddle", "sample" }) if (role.contains (w)) return PartType::hook;
        for (auto* w : { "pad", "atmosphere", "strings", "choir", "brass" }) if (role.contains (w)) return PartType::pad;
        if (role.contains ("texture") || role == "fx") return PartType::none;
        if (part.kinds.empty()) return PartType::none;
        switch (part.kinds.front())
        {
            case Kind::drums: case Kind::percussion:                         return PartType::drums;
            case Kind::bass:                                                 return PartType::bass;
            case Kind::pad: case Kind::strings: case Kind::brass:
            case Kind::woodwinds: case Kind::vocal:                          return PartType::pad;
            case Kind::lead: case Kind::pluck: case Kind::sequence:          return PartType::hook;
            case Kind::piano: case Kind::keys: case Kind::organ:
            case Kind::guitar: case Kind::synth:                             return PartType::chords;
            case Kind::fx: case Kind::world: case Kind::other:               return PartType::none;
        }
        return PartType::none;
    }

    juce::String partTypeName (PartType t)
    {
        switch (t)
        {
            case PartType::drums:  return "drums";
            case PartType::bass:   return "bass line";
            case PartType::chords: return "chords";
            case PartType::pad:    return "held chords";
            case PartType::hook:   return "hook idea";
            case PartType::none:   break;
        }
        return {};
    }

    int DrumNotes::note (const juce::String& lane) const
    {
        auto it = notes.find (lane);
        return it != notes.end() ? it->second : -1;
    }

    DrumNotes generalMidiDrums()
    {
        DrumNotes d;
        d.notes = { { "kick", 36 }, { "rim", 37 }, { "snare", 38 }, { "clap", 39 }, { "hat", 42 }, { "pedalhat", 44 },
                    { "openhat", 46 }, { "tomlow", 45 }, { "tommid", 47 }, { "tomhigh", 50 }, { "crash", 49 }, { "ride", 51 },
                    { "perc", 56 }, { "shaker", 70 } };
        return d;
    }

    std::optional<DrumNotes> drumNotesFromMap (const juce::File& file)
    {
        auto xml = juce::parseXML (file);
        if (xml == nullptr || ! xml->hasTagName ("DrumMap")) return {};
        std::vector<std::pair<int, juce::String>> pads;      // note, lower-case name
        for (auto* list : xml->getChildWithTagNameIterator ("list"))
            if (list->getStringAttribute ("name") == "Map")
                for (auto* item : list->getChildIterator())
                {
                    int in = -1;
                    juce::String name;
                    for (auto* f : item->getChildIterator())
                    {
                        if (f->getStringAttribute ("name") == "INote") in = f->getIntAttribute ("value", -1);
                        if (f->getStringAttribute ("name") == "Name") name = f->getStringAttribute ("value").toLowerCase();
                    }
                    if (in >= 0 && name.isNotEmpty()) pads.emplace_back (in, name);
                }
        std::sort (pads.begin(), pads.end());
        auto first = [&pads] (std::initializer_list<const char*> words) -> int
        {
            for (auto* w : words)
                for (auto& [n, name] : pads)
                    if (name.contains (w)) return n;
            return -1;
        };
        DrumNotes d;
        d.source = file.getFileNameWithoutExtension() + " drum map";
        const int kick = first ({ "kick", "808" });
        if (kick < 0) return {};
        const int snare = first ({ "snare", "clap", "rim" });
        const int hat = first ({ "closed hat", "hat", "shaker", "perc" });
        d.notes["kick"] = kick;
        d.notes["snare"] = snare;
        d.notes["clap"] = std::max (first ({ "clap" }), snare);
        d.notes["rim"] = std::max (first ({ "rim" }), snare);
        d.notes["hat"] = hat;
        d.notes["openhat"] = std::max (first ({ "open hat" }), hat);
        d.notes["pedalhat"] = std::max (first ({ "pedal" }), hat);
        std::vector<int> toms;
        for (auto& [n, name] : pads) if (name.contains ("tom")) toms.push_back (n);
        d.notes["tomlow"] = toms.empty() ? snare : toms.front();
        d.notes["tommid"] = toms.empty() ? snare : toms[toms.size() / 2];
        d.notes["tomhigh"] = toms.empty() ? snare : toms.back();
        d.notes["crash"] = first ({ "crash", "cymbal" });
        d.notes["ride"] = first ({ "ride", "cymbal" });
        d.notes["perc"] = first ({ "cowbell", "perc" });
        d.notes["shaker"] = first ({ "shaker", "tambourine", "perc" });
        return d;
    }

    juce::String chordStyleFor (const PartsPlan& p, Kind instrument)
    {
        const auto& s = p.guide.chordStyle;
        if (instrument == Kind::guitar)
        {
            if (s == "strum" || s == "power" || s == "pluck" || s == "stabs") return s;
            return s == "pad" || s == "ballad" ? "pluck" : "strum";      // ambient styles pick, others strum
        }
        if (instrument == Kind::piano || instrument == Kind::keys || instrument == Kind::organ)
            if (s == "strum" || s == "power") return "ballad";
        return s;
    }

    juce::MidiMessageSequence makePart (const PartsPlan& p, PartType t, const DrumNotes& drums, Kind instrument)
    {
        if (p.chords.empty()) return {};
        switch (t)
        {
            case PartType::drums:  return drumPart (p, drums);
            case PartType::bass:   return bassPart (p);
            case PartType::chords: return chordPart (p, chordStyleFor (p, instrument));
            case PartType::pad:    return padPart (p);
            case PartType::hook:   return hookPart (p);
            case PartType::none:   break;
        }
        return {};
    }

    juce::String describePart (const PartsPlan& p, PartType t, const DrumNotes& drums, Kind instrument)
    {
        const auto bars = juce::String (p.bars) + " bars";
        switch (t)
        {
            case PartType::drums:
            {
                auto s = bars + " of " + p.guide.name + " drums";
                if (p.guide.groove.swing > 52) s << " with swing";
                s << " (" << drums.source << " notes: kick " << noteName (drums.note ("kick")) << ", snare " << noteName (drums.note ("snare"))
                  << ", hat " << noteName (drums.note ("hat")) << ")";
                if (drums.note ("808") >= 0 && p.guide.bassStyle.startsWith ("808"))
                    s << ". The kit's 808 (" << noteName (drums.note ("808")) << ") plays with the kick";
                return s;
            }
            case PartType::bass:
            {
                const auto& b = p.guide.bassStyle;
                juce::String how = b.startsWith ("808") ? "an 808 line that follows the kick" : b == "rootfifth" ? "root and fifth, walking into each chord"
                                 : b == "eighths" ? "driving 8th notes" : b == "offbeat" ? "offbeat notes between the kicks" : b == "funk" ? "a funky, syncopated line"
                                 : b == "rnb" ? "a smooth line with passing notes" : b == "octave" ? "octave jumps" : b == "rolling" ? "a rolling 16th line"
                                 : b == "wobble" ? "pulsing 8ths" : b == "rootkick" ? "roots with the kick" : "long root notes";
                return bars + ": " + how;
            }
            case PartType::chords:
            {
                const auto c = chordStyleFor (p, instrument);
                juce::String how = c == "strum" ? "strummed" : c == "power" ? "power chords in 8ths" : c == "stabs" ? "short stabs" : c == "neo" ? "rich, syncopated voicings"
                                 : c == "organ" ? "held chords with gospel walk-ups" : c == "ballad" ? "a piano ballad pattern" : c == "pluck" ? "broken chords in 8ths"
                                 : c == "arp" ? "an arpeggio" : "held chords";
                return bars + " of chords, " + how + ": " + p.chordLine();
            }
            case PartType::pad:  return bars + " of held chords: " + p.chordLine();
            case PartType::hook:
            {
                const auto& m = p.guide.melodyStyle;
                juce::String how = m == "bells" ? "a bell melody" : m == "riff" ? "a riff" : m == "fills" ? "fills between the vocal lines"
                                 : m == "swells" ? "long, soaring notes" : m == "arp" ? "an arpeggio" : "a hook";
                return bars + ": " + how + " in " + p.keyText();
            }
            case PartType::none: break;
        }
        return {};
    }

    bool writeMidiFile (const PartsPlan& p, const std::vector<NamedPart>& parts, const juce::File& file,
                        const std::vector<std::pair<double, juce::String>>& markers, int bars)
    {
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (ticksPerQuarter);
        const double end = (double) (bars > 0 ? bars : p.bars) * barTicks;

        juce::MidiMessageSequence conductor;
        conductor.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / p.bpm)), 0);
        conductor.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
        {
            // sharps (+) or flats (-) in the key signature
            static const int majorAccidentals[] = { 0, -5, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5 };
            const int major = p.minor() ? mod12 (p.tonic() + 3) : p.tonic();
            conductor.addEvent (juce::MidiMessage::keySignatureMetaEvent (majorAccidentals[major], p.minor()), 0);
        }
        for (auto& [tick, name] : markers) conductor.addEvent (juce::MidiMessage::textMetaEvent (6, name), tick);
        conductor.addEvent (juce::MidiMessage::endOfTrack(), end);
        conductor.sort();
        mf.addTrack (conductor);

        for (auto& part : parts)
        {
            juce::MidiMessageSequence t;
            t.addEvent (juce::MidiMessage::textMetaEvent (3, part.name), 0);
            if (part.text.isNotEmpty()) t.addEvent (juce::MidiMessage::textMetaEvent (1, part.text), 0);
            t.addSequence (part.notes, 0);
            t.addEvent (juce::MidiMessage::endOfTrack(), end);
            t.sort();
            mf.addTrack (t);
        }
        file.getParentDirectory().createDirectory();
        file.deleteFile();
        juce::FileOutputStream out (file);
        return out.openedOk() && mf.writeTo (out, 1);
    }
}
