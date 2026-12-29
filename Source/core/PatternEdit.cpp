#include "PatternEdit.h"
#include <algorithm>
#include <cmath>

namespace ss
{
    namespace
    {
        constexpr double tiny = 1.0e-6;
        constexpr double shortest = 1.0 / 32.0;                // the shortest note: a 128th
        constexpr size_t maxUndo = 200;
    }

    void PatternEditor::load (const Pattern& p, int visibleBars)
    {
        pat = p;
        visible = juce::jlimit (1, 64, visibleBars);
        if (pat.bars < visible) pat = unrolled (pat, visible);
        items.clear();
        for (auto& n : pat.notes) items.push_back ({ n, false });
        undos.clear();
        redos.clear();
        dragging = false;
        ++editCount;
    }

    Pattern PatternEditor::pattern() const
    {
        Pattern p = pat;
        p.notes.clear();
        for (auto& i : items) p.notes.push_back (i.n);
        sortNotes (p.notes);
        return p;
    }

    void PatternEditor::setVisibleBars (int bars)
    {
        visible = juce::jlimit (1, 64, bars);
        if (pat.bars >= visible) return;
        // the pattern repeats into the new bars: they're yours to change from here
        auto p = pattern();
        p = unrolled (p, visible);
        pat.bars = p.bars;
        items.clear();
        for (auto& n : p.notes) items.push_back ({ n, false });
        ++editCount;
    }

    int PatternEditor::shifted (int note, int up) const
    {
        if (rows.empty()) return juce::jlimit (0, 127, note + up);
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i] == note) return rows[(size_t) juce::jlimit (0, (int) rows.size() - 1, (int) i - up)];
        return note;
    }

    double PatternEditor::snapNearest (double beats) const
    {
        return snap > 0.0 ? std::round (beats / snap) * snap : beats;
    }

    double PatternEditor::snapDown (double beats) const
    {
        return snap > 0.0 ? std::floor (beats / snap + tiny) * snap : beats;
    }

    int PatternEditor::noteAt (double beat, int pitch) const
    {
        for (int i = (int) items.size() - 1; i >= 0; --i)
        {
            const auto& n = items[(size_t) i].n;
            if (n.note == pitch && beat >= n.start - tiny && beat < n.start + n.length) return i;
        }
        return -1;
    }

    bool PatternEditor::nearEnd (int index, double beat, double tolerance) const
    {
        if (index < 0 || index >= (int) items.size()) return false;
        const auto& n = items[(size_t) index].n;
        return beat >= n.start + n.length - juce::jmin (tolerance, n.length * 0.4);
    }

    bool PatternEditor::nearStart (int index, double beat, double tolerance) const
    {
        if (index < 0 || index >= (int) items.size()) return false;
        const auto& n = items[(size_t) index].n;
        return beat <= n.start + juce::jmin (tolerance, n.length * 0.4);
    }

    void PatternEditor::checkpoint()
    {
        undos.push_back (items);
        if (undos.size() > maxUndo) undos.erase (undos.begin());
        redos.clear();
    }

    //==============================================================================
    int PatternEditor::addNote (double beat, int pitch)
    {
        const double total = visible * 4.0;
        double start = juce::jlimit (0.0, total - shortest, snapDown (beat));
        checkpoint();
        for (auto& i : items) i.selected = false;
        PatternNote n;
        n.start = start;
        n.length = juce::jmax (shortest, juce::jmin (lastLength, total - start));
        n.note = juce::jlimit (0, 127, pitch);
        n.velocity = lastVelocity;
        items.push_back ({ n, true });
        changed();
        return (int) items.size() - 1;
    }

    void PatternEditor::erase (int index)
    {
        if (index < 0 || index >= (int) items.size()) return;
        checkpoint();
        items.erase (items.begin() + index);
        changed();
    }

    void PatternEditor::eraseSelected()
    {
        if (numSelected() == 0) return;
        checkpoint();
        items.erase (std::remove_if (items.begin(), items.end(), [] (const EditNote& e) { return e.selected; }), items.end());
        changed();
    }

    void PatternEditor::clear()
    {
        if (items.empty()) return;
        checkpoint();
        items.clear();
        changed();
    }

    void PatternEditor::beginTake (bool replace)
    {
        checkpoint();
        taking = true;
        takeNotes = 0;
        takeReplaced = replace && ! items.empty();
        for (auto& i : items) i.selected = false;
        if (replace) items.clear();
        changed();
    }

    void PatternEditor::endTake()
    {
        if (taking && takeNotes == 0 && ! takeReplaced && ! undos.empty())
        {
            items = undos.back();                // (nothing came in: as it was, and no step to undo)
            undos.pop_back();
        }
        taking = false;
    }

    void PatternEditor::addTakeNote (PatternNote n)
    {
        if (! taking) beginTake (false);
        const double total = visible * 4.0;
        n.start = juce::jlimit (0.0, total - shortest, n.start);
        n.length = juce::jlimit (shortest, total - n.start, n.length);
        n.note = juce::jlimit (0, 127, n.note);
        n.velocity = juce::jlimit (1, 127, n.velocity);
        items.push_back ({ n, true });
        ++takeNotes;
        changed();
    }

    void PatternEditor::addStep (const std::vector<int>& pitches, double beat, double length, int velocity)
    {
        if (pitches.empty()) return;
        const double total = visible * 4.0;
        const double start = juce::jlimit (0.0, total - shortest, beat);
        checkpoint();
        for (auto& i : items) i.selected = false;
        for (int p : pitches)
        {
            PatternNote n;
            n.start = start;
            n.length = juce::jlimit (shortest, total - start, length);
            n.note = juce::jlimit (0, 127, p);
            n.velocity = juce::jlimit (1, 127, velocity);
            items.push_back ({ n, true });
        }
        changed();
    }

    void PatternEditor::replaceAll (std::vector<PatternNote> notes)
    {
        checkpoint();
        items.clear();
        sortNotes (notes);
        for (auto& n : notes) items.push_back ({ n, false });
        changed();
    }

    void PatternEditor::transposeSelected (int semitones)
    {
        if (numSelected() == 0 || semitones == 0) return;
        checkpoint();
        for (auto& i : items)
            if (i.selected) i.n.note = shifted (i.n.note, semitones);
        changed();
    }

    double PatternEditor::selectionStart() const
    {
        double s = 1.0e9;
        for (auto& i : items) if (i.selected) s = juce::jmin (s, i.n.start);
        return s;
    }

    NoteClip PatternEditor::copySelected() const
    {
        NoteClip c;
        if (numSelected() == 0) return c;
        c.fromBar = std::floor (selectionStart() / 4.0 + tiny) * 4.0;
        for (auto& i : items)
            if (i.selected)
            {
                auto n = i.n;
                n.start -= c.fromBar;
                c.notes.push_back (n);
            }
        sortNotes (c.notes);
        return c;
    }

    void PatternEditor::paste (const NoteClip& clip, double atBar)
    {
        if (clip.empty()) return;
        const double total = visible * 4.0;
        const double at = atBar >= 0.0 ? std::floor (atBar / 4.0 + tiny) * 4.0 : clip.fromBar;
        checkpoint();
        for (auto& i : items) i.selected = false;
        for (auto n : clip.notes)
        {
            n.start += at;
            if (n.start >= total - tiny) continue;                 // past the section's end
            n.length = juce::jmin (n.length, total - n.start);
            items.push_back ({ n, true });
        }
        changed();
    }

    double PatternEditor::pasteAt (const NoteClip& clip, double beat)
    {
        if (clip.empty()) return beat;
        const double total = visible * 4.0;
        double first = clip.notes.front().start, last = 0.0;
        for (auto& n : clip.notes) { first = juce::jmin (first, n.start); last = juce::jmax (last, n.start + n.length); }
        const double at = juce::jmax (0.0, beat);
        checkpoint();
        for (auto& i : items) i.selected = false;
        for (auto n : clip.notes)
        {
            n.start = at + (n.start - first);
            if (n.start >= total - tiny) continue;                 // past the section's end
            n.length = juce::jmin (n.length, total - n.start);
            items.push_back ({ n, true });
        }
        changed();
        return juce::jmin (total, at + (last - first));
    }

    void PatternEditor::pasteOver (const std::vector<PatternNote>& notes, int bars, double atBar)
    {
        const double total = visible * 4.0;
        const double at = juce::jlimit (0.0, juce::jmax (0.0, total - 4.0), std::floor (juce::jmax (0.0, atBar) / 4.0 + tiny) * 4.0);
        const double to = juce::jmin (total, at + juce::jmax (1, bars) * 4.0);
        checkpoint();
        items.erase (std::remove_if (items.begin(), items.end(), [at, to] (const EditNote& e) { return e.n.start >= at - tiny && e.n.start < to - tiny; }),
                     items.end());
        for (auto& i : items) i.selected = false;
        for (auto n : notes)
        {
            n.start += at;
            if (n.start >= to - tiny) continue;                    // past the section's end
            n.length = juce::jmin (n.length, total - n.start);
            items.push_back ({ n, true });
        }
        changed();
    }

    void PatternEditor::duplicateSelected()
    {
        if (numSelected() == 0) return;
        double from = 1.0e9, to = 0.0;
        for (auto& i : items)
            if (i.selected)
            {
                from = juce::jmin (from, i.n.start);
                to = juce::jmax (to, i.n.start + i.n.length);
            }
        // right after it: whole bars for a phrase, whole beats for a few notes
        const double span = to - from, unit = span > 2.0 ? 4.0 : 1.0;
        const double by = std::ceil (span / unit - tiny) * unit;
        const double total = visible * 4.0;
        checkpoint();
        std::vector<EditNote> added;
        for (auto& i : items)
            if (i.selected)
            {
                auto n = i.n;
                n.start += by;
                if (n.start >= total - tiny) continue;
                n.length = juce::jmin (n.length, total - n.start);
                added.push_back ({ n, true });
                i.selected = false;
            }
        for (auto& a : added) items.push_back (a);
        changed();
    }

    //==============================================================================
    // The building tools (1.2.0)
    std::vector<size_t> PatternEditor::targets() const
    {
        std::vector<size_t> out;
        const double total = visible * 4.0;
        for (size_t k = 0; k < items.size(); ++k) if (items[k].selected) out.push_back (k);
        if (out.empty())
            for (size_t k = 0; k < items.size(); ++k) if (items[k].n.start < total - tiny) out.push_back (k);
        return out;
    }

    namespace
    {
        bool inKey (int note, int key)
        {
            static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 };
            const int d = ((note - key % 12) % 12 + 12) % 12;
            for (int i = 0; i < 7; ++i) if ((key >= 12 ? minor[i] : major[i]) == d) return true;
            return false;
        }

        // notes that start together (a chord): groups of indices, in time order
        std::vector<std::vector<size_t>> chordsOf (const std::vector<EditNote>& items, const std::vector<size_t>& which)
        {
            auto sorted = which;
            std::stable_sort (sorted.begin(), sorted.end(), [&items] (size_t a, size_t b)
            {
                return std::abs (items[a].n.start - items[b].n.start) > 0.01 ? items[a].n.start < items[b].n.start : items[a].n.note < items[b].n.note;
            });
            std::vector<std::vector<size_t>> groups;
            for (auto k : sorted)
            {
                if (groups.empty() || std::abs (items[groups.back().front()].n.start - items[k].n.start) > 0.01) groups.push_back ({});
                groups.back().push_back (k);
            }
            return groups;
        }
    }

    int PatternEditor::stampChord (double beat, int pitch, int rootPitchClass, const std::vector<int>& intervals)
    {
        if (intervals.empty()) return 0;
        const double total = visible * 4.0;
        const double start = juce::jlimit (0.0, total - shortest, snapDown (beat));
        // the chord's root at or just below where you clicked, the rest stacked above it
        const int root = pitch - (((pitch - rootPitchClass) % 12) + 12) % 12;
        checkpoint();
        for (auto& i : items) i.selected = false;
        int added = 0;
        for (int iv : intervals)
        {
            PatternNote n;
            n.start = start;
            n.length = juce::jmax (shortest, juce::jmin (lastLength, total - start));
            n.note = juce::jlimit (0, 127, root + iv);
            n.velocity = lastVelocity;
            items.push_back ({ n, true });
            ++added;
        }
        changed();
        return added;
    }

    void PatternEditor::strum (double perNote, bool up)
    {
        const auto which = targets();
        if (which.empty()) return;
        checkpoint();
        for (auto& g : chordsOf (items, which))
        {
            if (g.size() < 2) continue;
            // a down strum hits the low string first, an up strum the high one
            std::vector<size_t> order = g;
            std::sort (order.begin(), order.end(), [this, up] (size_t a, size_t b) { return up ? items[a].n.note > items[b].n.note : items[a].n.note < items[b].n.note; });
            for (size_t k = 0; k < order.size(); ++k)
            {
                auto& n = items[order[k]].n;
                const double by = perNote * (double) k;
                const double end = n.start + n.length;
                n.start += by;
                n.length = juce::jmax (shortest, end - n.start);
            }
        }
        changed();
    }

    void PatternEditor::arpeggiate (double step, int direction)
    {
        const auto which = targets();
        if (which.empty() || step <= 0.0) return;
        checkpoint();
        std::vector<EditNote> made;
        std::vector<bool> gone (items.size(), false);
        for (auto& g : chordsOf (items, which))
        {
            if (g.size() < 2) continue;
            std::vector<PatternNote> notes;
            double length = 0.0;
            for (auto k : g) { notes.push_back (items[k].n); length = juce::jmax (length, items[k].n.length); gone[k] = true; }
            std::sort (notes.begin(), notes.end(), [] (const PatternNote& a, const PatternNote& b) { return a.note < b.note; });
            std::vector<PatternNote> order = notes;
            if (direction < 0) std::reverse (order.begin(), order.end());
            if (direction == 0 && notes.size() > 2)
                for (size_t k = notes.size() - 2; k >= 1; --k) order.push_back (notes[k]);      // up and back down
            const int steps = juce::jmax (1, (int) std::floor (length / step + tiny));
            for (int s = 0; s < steps; ++s)
            {
                auto n = order[(size_t) s % order.size()];
                n.start = notes.front().start + s * step;
                n.length = step;
                made.push_back ({ n, true });
            }
        }
        std::vector<EditNote> keep;
        for (size_t k = 0; k < items.size(); ++k) if (! gone[k]) keep.push_back (items[k]);
        for (auto& m : made) keep.push_back (m);
        items = keep;
        changed();
    }

    void PatternEditor::quantize (double grid, double amount)
    {
        const auto which = targets();
        if (which.empty()) return;
        if (grid <= 0.0) grid = 0.25;
        checkpoint();
        const double total = visible * 4.0;
        for (auto k : which)
        {
            auto& n = items[k].n;
            const double to = std::round (n.start / grid) * grid;
            n.start = juce::jlimit (0.0, total - shortest, n.start + (to - n.start) * amount);
        }
        changed();
    }

    void PatternEditor::humanize (double timing, int velocity, juce::uint32 seed)
    {
        const auto which = targets();
        if (which.empty()) return;
        checkpoint();
        juce::Random random ((juce::int64) seed);
        const double total = visible * 4.0;
        for (auto k : which)
        {
            auto& n = items[k].n;
            n.start = juce::jlimit (0.0, total - shortest, n.start + (random.nextDouble() * 2.0 - 1.0) * timing);
            n.velocity = juce::jlimit (1, 127, n.velocity + random.nextInt (juce::Range<int> (-velocity, velocity + 1)));
        }
        changed();
    }

    void PatternEditor::naturalize (juce::uint32 seed)
    {
        const auto which = targets();
        if (which.empty()) return;
        checkpoint();
        double sum = 0.0;
        for (auto k : which) sum += items[k].n.velocity;
        const double base = juce::jlimit (50.0, 110.0, sum / (double) which.size());
        juce::Random random ((juce::int64) seed * 7919 + 13);
        for (auto k : which)
        {
            auto& n = items[k].n;
            const double inBar = n.start - std::floor (n.start / 4.0 + 1.0e-9) * 4.0;
            const double offBeat = std::abs (inBar - std::round (inBar));
            const int accent = inBar < 0.03 ? 14                       // the bar's first beat
                             : offBeat < 0.03 ? 6                      // the other beats
                             : std::abs (offBeat - 0.5) < 0.03 ? -3    // the 8ths between
                             : -9;                                     // the 16ths and the rest
            n.velocity = juce::jlimit (25, 127, juce::roundToInt (base + accent + random.nextInt (juce::Range<int> (-8, 9))));
        }
        changed();
    }

    void PatternEditor::legato()
    {
        const auto which = targets();
        if (which.empty()) return;
        checkpoint();
        const auto groups = chordsOf (items, which);
        for (size_t g = 0; g + 1 < groups.size(); ++g)
        {
            const double next = items[groups[g + 1].front()].n.start;
            for (auto k : groups[g]) items[k].n.length = juce::jmax (shortest, next - items[k].n.start);
        }
        changed();
    }

    void PatternEditor::moveInKey (int steps, int key)
    {
        const auto which = targets();
        if (which.empty() || steps == 0) return;
        checkpoint();
        for (auto k : which)
        {
            int n = items[k].n.note;
            for (int s = 0; s < std::abs (steps); ++s)
            {
                do n += steps > 0 ? 1 : -1;
                while (! inKey (n, key) && n > 0 && n < 127);
            }
            items[k].n.note = juce::jlimit (0, 127, n);
        }
        changed();
    }

    void PatternEditor::chop (double piece)
    {
        const auto which = targets();
        if (which.empty() || piece <= 0.0) return;
        checkpoint();
        std::vector<EditNote> made;
        std::vector<bool> gone (items.size(), false);
        for (auto k : which)
        {
            const auto& n = items[k].n;
            const int parts = (int) std::round (n.length / piece);
            if (parts < 2) continue;
            gone[k] = true;
            for (int p = 0; p < parts; ++p)
            {
                auto m = n;
                m.start = n.start + p * (n.length / parts);
                m.length = n.length / parts;
                made.push_back ({ m, items[k].selected });
            }
        }
        std::vector<EditNote> keep;
        for (size_t k = 0; k < items.size(); ++k) if (! gone[k]) keep.push_back (items[k]);
        for (auto& m : made) keep.push_back (m);
        items = keep;
        changed();
    }

    void PatternEditor::flipTime()
    {
        const auto which = targets();
        if (which.size() < 2) return;
        double from = 1.0e9, to = 0.0;
        for (auto k : which) { from = juce::jmin (from, items[k].n.start); to = juce::jmax (to, items[k].n.start + items[k].n.length); }
        checkpoint();
        for (auto k : which)
        {
            auto& n = items[k].n;
            n.start = from + (to - (n.start + n.length));
        }
        changed();
    }

    void PatternEditor::flipPitch (int key)
    {
        const auto which = targets();
        if (which.size() < 2) return;
        int lo = 127, hi = 0;
        for (auto k : which) { lo = juce::jmin (lo, items[k].n.note); hi = juce::jmax (hi, items[k].n.note); }
        checkpoint();
        for (auto k : which)
        {
            int n = lo + hi - items[k].n.note;
            while (! inKey (n, key) && n > 0) --n;                  // into the key
            items[k].n.note = juce::jlimit (0, 127, n);
        }
        changed();
    }

    //==============================================================================
    void PatternEditor::select (int index, bool addToSelection)
    {
        if (! addToSelection) for (auto& i : items) i.selected = false;
        if (index >= 0 && index < (int) items.size()) items[(size_t) index].selected = true;
    }

    void PatternEditor::selectNone()
    {
        for (auto& i : items) i.selected = false;
    }

    void PatternEditor::selectAll()
    {
        const double total = visible * 4.0;
        for (auto& i : items) i.selected = i.n.start < total - tiny;
    }

    void PatternEditor::selectBox (double beatA, double beatB, int pitchA, int pitchB, bool addToSelection)
    {
        const double b0 = juce::jmin (beatA, beatB), b1 = juce::jmax (beatA, beatB);
        const int p0 = juce::jmin (pitchA, pitchB), p1 = juce::jmax (pitchA, pitchB);
        for (auto& i : items)
        {
            const bool inside = i.n.note >= p0 && i.n.note <= p1 && i.n.start < b1 && i.n.start + i.n.length > b0;
            i.selected = inside || (addToSelection && i.selected);
        }
    }

    void PatternEditor::selectBox (double beatA, double beatB, const std::vector<int>& notesInBox, bool addToSelection)
    {
        const double b0 = juce::jmin (beatA, beatB), b1 = juce::jmax (beatA, beatB);
        for (auto& i : items)
        {
            const bool inside = std::find (notesInBox.begin(), notesInBox.end(), i.n.note) != notesInBox.end()
                                && i.n.start < b1 && i.n.start + i.n.length > b0;
            i.selected = inside || (addToSelection && i.selected);
        }
    }

    int PatternEditor::numSelected() const
    {
        int n = 0;
        for (auto& i : items) if (i.selected) ++n;
        return n;
    }

    //==============================================================================
    void PatternEditor::beginDrag()
    {
        dragFrom = items;
        dragging = true;
        copying = false;
    }

    void PatternEditor::setDragCopy (bool on)
    {
        if (! dragging) beginDrag();
        if (on == copying) return;
        copying = on;
        // the ones that stay: after the others, so the selected notes (the ones that move) keep their places
        items.resize (dragFrom.size());
        if (on)
            for (auto& i : dragFrom)
                if (i.selected)
                {
                    auto stay = i;
                    stay.selected = false;
                    items.push_back (stay);
                }
    }

    void PatternEditor::dragMove (double beats, int up)
    {
        if (! dragging) beginDrag();
        const double total = visible * 4.0;
        // keep the whole selection inside the section, and inside the rows
        double lo = 1.0e9, hi = -1.0e9;
        int nlo = 127, nhi = 0;
        auto rowOf = [this] (int note)
        {
            for (size_t r = 0; r < rows.size(); ++r) if (rows[r] == note) return (int) r;
            return -1;
        };
        for (auto& i : dragFrom)
            if (i.selected)
            {
                lo = juce::jmin (lo, i.n.start);
                hi = juce::jmax (hi, i.n.start);
                const int v = rows.empty() ? i.n.note : (int) rows.size() - 1 - rowOf (i.n.note);   // higher = up
                nlo = juce::jmin (nlo, v);
                nhi = juce::jmax (nhi, v);
            }
        if (lo > hi) return;
        beats = juce::jlimit (-lo, total - shortest - hi, beats);
        up = juce::jlimit (-nlo, (rows.empty() ? 127 : (int) rows.size() - 1) - nhi, up);
        for (size_t k = 0; k < items.size() && k < dragFrom.size(); ++k)
            if (dragFrom[k].selected)
            {
                items[k].n.start = dragFrom[k].n.start + beats;
                items[k].n.note = shifted (dragFrom[k].n.note, up);
                items[k].n.length = juce::jmin (dragFrom[k].n.length, total - items[k].n.start);
            }
    }

    void PatternEditor::dragResize (double beats)
    {
        if (! dragging) beginDrag();
        const double total = visible * 4.0;
        for (size_t k = 0; k < items.size() && k < dragFrom.size(); ++k)
            if (dragFrom[k].selected)
            {
                const auto& n = dragFrom[k].n;
                items[k].n.length = juce::jlimit (shortest, total - n.start, n.length + beats);
            }
        for (size_t k = 0; k < items.size(); ++k)
            if (items[k].selected) { lastLength = items[k].n.length; break; }
    }

    void PatternEditor::dragResizeStart (double beats)
    {
        if (! dragging) beginDrag();
        for (size_t k = 0; k < items.size() && k < dragFrom.size(); ++k)
            if (dragFrom[k].selected)
            {
                const auto& n = dragFrom[k].n;
                const double end = n.start + n.length;
                const double start = juce::jlimit (0.0, end - shortest, n.start + beats);
                items[k].n.start = start;
                items[k].n.length = end - start;
            }
    }

    void PatternEditor::dragVelocity (int index, int velocity)
    {
        if (! dragging) beginDrag();
        if (index < 0 || index >= (int) items.size() || index >= (int) dragFrom.size()) return;
        velocity = juce::jlimit (1, 127, velocity);
        // the others keep their differences: they all move by the same amount from where they started
        const int by = velocity - dragFrom[(size_t) index].n.velocity;
        const bool all = items[(size_t) index].selected;
        for (size_t k = 0; k < items.size() && k < dragFrom.size(); ++k)
            if ((int) k == index || (all && items[k].selected)) items[k].n.velocity = juce::jlimit (1, 127, dragFrom[k].n.velocity + by);
        lastVelocity = velocity;
    }

    bool PatternEditor::endDrag()
    {
        if (! dragging) return false;
        dragging = false;
        if (copying)
        {
            copying = false;
            bool moved = false;
            for (size_t k = 0; k < dragFrom.size() && k < items.size(); ++k)
                moved = moved || (dragFrom[k].selected && ! (dragFrom[k].n == items[k].n));
            if (! moved) items = dragFrom;                 // let go where it started: no copy on top of itself
        }
        bool same = dragFrom.size() == items.size();
        for (size_t k = 0; same && k < items.size(); ++k) same = dragFrom[k].n == items[k].n;
        if (same) return false;
        undos.push_back (dragFrom);
        if (undos.size() > maxUndo) undos.erase (undos.begin());
        redos.clear();
        changed();
        return true;
    }

    void PatternEditor::undo()
    {
        if (undos.empty()) return;
        redos.push_back (items);
        items = undos.back();
        undos.pop_back();
        changed();
    }

    void PatternEditor::redo()
    {
        if (redos.empty()) return;
        undos.push_back (items);
        items = redos.back();
        redos.pop_back();
        changed();
    }

    //==============================================================================
    // Notes following a chord you changed
    namespace
    {
        enum class Role { root, second, third, fourth, fifth, sixth, seventh };

        // what a note `interval` semitones above the root is in a chord with these intervals
        Role roleOf (int interval, const std::vector<int>& chord)
        {
            auto has = [&chord] (int i) { for (auto c : chord) if (((c % 12) + 12) % 12 == i) return true; return false; };
            const bool third = has (3) || has (4);
            switch (((interval % 12) + 12) % 12)
            {
                case 0:  return Role::root;
                case 1:  return Role::second;
                case 2:  return ! third && has (2) && ! has (5) ? Role::third : Role::second;     // sus2: in the 3rd's place
                case 3:
                case 4:  return Role::third;
                case 5:  return ! third && has (5) ? Role::third : Role::fourth;                  // sus4
                case 6:  return has (7) ? Role::fourth : Role::fifth;                             // a diminished 5th
                case 7:  return Role::fifth;
                case 8:  return has (7) ? Role::sixth : Role::fifth;                              // an augmented 5th
                case 9:  return has (6) && has (3) && ! has (10) && ! has (11) ? Role::seventh : Role::sixth;   // dim7
                default: return Role::seventh;
            }
        }

        bool hasPc (const std::vector<int>& pcs, int note)
        {
            return std::find (pcs.begin(), pcs.end(), ((note % 12) + 12) % 12) != pcs.end();
        }

        // the note with pitch class `pc` nearest to `near` (a tie: the lower)
        int nearestWithPc (int pc, int near)
        {
            int best = -1;
            for (int n = juce::jmax (0, near - 12); n <= juce::jmin (127, near + 12); ++n)
                if (((n % 12) + 12) % 12 == ((pc % 12) + 12) % 12 && (best < 0 || std::abs (n - near) < std::abs (best - near))) best = n;
            return best < 0 ? juce::jlimit (0, 127, near) : best;
        }

        // the nearest note of these pitch classes to `near` (a tie: the lower)
        int nearestOf (const std::vector<int>& pcs, int near)
        {
            int best = -1;
            for (auto pc : pcs)
            {
                const int n = nearestWithPc (pc, near);
                if (best < 0 || std::abs (n - near) < std::abs (best - near) || (std::abs (n - near) == std::abs (best - near) && n < best)) best = n;
            }
            return best < 0 ? near : best;
        }
    }

    std::vector<int> voiceAs (std::vector<int> pitches, const Chord& c)
    {
        if (c.intervals.empty() || pitches.empty()) return pitches;
        const auto all = c.pitchClasses();
        auto pcOf = [] (int n) { return ((n % 12) + 12) % 12; };
        // the chord's notes, the ones that make it what it is first
        std::vector<int> order;
        for (auto role : { Role::root, Role::third, Role::seventh, Role::fifth, Role::second, Role::sixth, Role::fourth })
            for (auto i : c.intervals)
                if (roleOf (i, c.intervals) == role)
                    if (const int pc = pcOf (c.root + i); std::find (order.begin(), order.end(), pc) == order.end()) order.push_back (pc);
        const std::vector<int> needed (order.begin(), order.begin() + (long) juce::jmin (order.size(), pitches.size()));
        for (auto& p : pitches) p = nearestOf (all, p);
        for (int pc : needed)
        {
            auto count = [&pitches, &pcOf] (int x) { int k = 0; for (auto p : pitches) if (pcOf (p) == x) ++k; return k; };
            if (count (pc) > 0) continue;
            // the nearest note that's doubled, or that the chord needs least, moves to it
            int best = -1, bestDist = 1000;
            for (size_t i = 0; i < pitches.size(); ++i)
            {
                const int x = pcOf (pitches[i]);
                if (count (x) < 2 && std::find (needed.begin(), needed.end(), x) != needed.end()) continue;
                const int d = std::abs (nearestWithPc (pc, pitches[i]) - pitches[i]);
                if (d < bestDist) { bestDist = d; best = (int) i; }
            }
            if (best >= 0) pitches[(size_t) best] = nearestWithPc (pc, pitches[(size_t) best]);
        }
        std::sort (pitches.begin(), pitches.end());
        return pitches;
    }

    std::vector<PatternNote> followChord (std::vector<PatternNote> notes, double fromBeat, double toBeat, const Chord& from, const Chord& to, int key)
    {
        if (from.intervals.empty() || to.intervals.empty()) return notes;
        const auto oldPcs = from.pitchClasses(), newPcs = to.pitchClasses();
        int shift = (((to.root - from.root) % 12) + 12) % 12;
        if (shift > 5) shift -= 12;                                // the root's nearest way: -6..+5
        auto moved = [&] (int note, bool inChordGroup)
        {
            if (hasPc (oldPcs, note))
            {
                // a note of the chord: the same note of the new one, near where it was
                const auto role = roleOf (note - from.root, from.intervals);
                for (auto i : to.intervals)
                    if (roleOf (i, to.intervals) == role) return nearestWithPc (to.root + i, note);
                return nearestOf (newPcs, note + shift);
            }
            if (inChordGroup) return nearestOf (newPcs, note + shift);   // (a chord gets only the new chord's notes)
            // a note in between, in a line: with the root, and in the key (or the new chord)
            int m = juce::jlimit (0, 127, note + shift);
            if (! hasPc (newPcs, m) && ! inKey (m, key))
                m = inKey (m - 1, key) ? m - 1 : m + 1;
            return juce::jlimit (0, 127, m);
        };
        // the notes that start together in the range: a chord (two or more different notes) becomes the new chord
        std::vector<bool> done (notes.size(), false);
        for (size_t i = 0; i < notes.size(); ++i)
        {
            if (done[i] || notes[i].start < fromBeat - tiny || notes[i].start >= toBeat - tiny) continue;
            std::vector<size_t> group;
            for (size_t j = i; j < notes.size(); ++j)
                if (! done[j] && std::abs (notes[j].start - notes[i].start) < 0.02) group.push_back (j);
            std::vector<int> pcs;
            for (auto j : group) if (std::find (pcs.begin(), pcs.end(), notes[j].note % 12) == pcs.end()) pcs.push_back (notes[j].note % 12);
            const bool chord = pcs.size() >= 2;
            std::vector<int> pitches;
            for (auto j : group) pitches.push_back (moved (notes[j].note, chord));
            if (chord) pitches = voiceAs (pitches, to);
            std::sort (group.begin(), group.end(), [&notes] (size_t a, size_t b) { return notes[a].note < notes[b].note; });
            for (size_t k = 0; k < group.size(); ++k)
            {
                notes[group[k]].note = pitches[k];
                done[group[k]] = true;
            }
        }
        // (two notes that end up the same, at the same time: one)
        std::vector<PatternNote> out;
        for (auto& n : notes)
        {
            bool twin = false;
            for (auto& o : out) if (o.note == n.note && std::abs (o.start - n.start) < tiny) { o.length = juce::jmax (o.length, n.length); twin = true; }
            if (! twin) out.push_back (n);
        }
        sortNotes (out);
        return out;
    }

    std::vector<PatternNote> fitToChord (std::vector<PatternNote> notes, double beat, const Chord& c)
    {
        if (c.intervals.empty()) return notes;
        std::vector<size_t> here;
        for (size_t i = 0; i < notes.size(); ++i) if (std::abs (notes[i].start - beat) < 0.06) here.push_back (i);
        if (here.empty()) return notes;
        std::vector<int> pcs;
        for (auto i : here) if (std::find (pcs.begin(), pcs.end(), notes[i].note % 12) == pcs.end()) pcs.push_back (notes[i].note % 12);
        if (pcs.size() >= 2)
        {
            std::sort (here.begin(), here.end(), [&notes] (size_t a, size_t b) { return notes[a].note < notes[b].note; });
            std::vector<int> pitches;
            for (auto i : here) pitches.push_back (notes[i].note);
            pitches = voiceAs (pitches, c);
            for (size_t k = 0; k < here.size(); ++k) notes[here[k]].note = pitches[k];
        }
        else
            for (auto i : here) notes[i].note = nearestOf (c.pitchClasses(), notes[i].note);
        std::vector<PatternNote> out;
        for (auto& n : notes)
        {
            bool twin = false;
            for (auto& o : out) if (o.note == n.note && std::abs (o.start - n.start) < tiny) { o.length = juce::jmax (o.length, n.length); twin = true; }
            if (! twin) out.push_back (n);
        }
        sortNotes (out);
        return out;
    }

    bool PatternEditor::followChords (const std::vector<Chord>& before, const std::vector<Chord>& after, int key, double span)
    {
        if (pat.drums) return false;
        auto now = pattern().notes;
        const auto was = now;
        for (size_t i = 0; i < before.size() && i < after.size(); ++i)
            if (before[i].name != after[i].name)
                now = followChord (now, (double) i * span, (double) (i + 1) * span, before[i], after[i], key);
        if (now == was) return false;
        checkpoint();
        items.clear();
        for (auto& n : now) items.push_back ({ n, false });
        changed();
        return true;
    }

    //==============================================================================
    // A chord put in from the strip
    std::vector<PatternNote> placeChord (std::vector<PatternNote> notes, double beat, double length, const Chord& chord, bool oneNote,
                                         const std::vector<int>& intervals, int centre, const std::vector<Chord>& chordsOnBeats,
                                         int key, int velocity)
    {
        // what the part played last before it (the notes starting together), if it's near
        double last = -1.0;
        for (auto& n : notes) if (n.start < beat - tiny && n.start >= beat - 8.0) last = juce::jmax (last, n.start);
        std::vector<PatternNote> group;
        if (last >= 0.0) for (auto& n : notes) if (std::abs (n.start - last) < 0.02) group.push_back (n);
        std::sort (group.begin(), group.end(), [] (const PatternNote& a, const PatternNote& b) { return a.note < b.note; });
        const int beatBefore = (int) std::floor (last + tiny);
        const bool knowBefore = ! group.empty() && beatBefore >= 0 && beatBefore < (int) chordsOnBeats.size()
                                && ! chordsOnBeats[(size_t) beatBefore].intervals.empty();

        juce::ignoreUnused (knowBefore, key);
        std::vector<int> pitches;
        if (! oneNote && group.size() >= 3)
        {
            // where the part's last chord was, made into the new chord (only its notes; root, 3rd and 5th all there)
            for (auto& n : group) pitches.push_back (n.note);
            pitches = voiceAs (pitches, chord);
            if (velocity <= 0) velocity = group.front().velocity;
        }
        else
        {
            // one note: the root near the part's last note; a chord: stacked on the root at or below it
            const int near = ! group.empty() ? group.front().note : centre;
            int root = nearestWithPc (chord.root, near);
            if (oneNote) pitches.push_back (root);
            else
            {
                if (root > near) root -= 12;
                for (auto i : intervals) pitches.push_back (root + i);
            }
            if (velocity <= 0 && ! group.empty()) velocity = group.front().velocity;
        }
        if (velocity <= 0) velocity = 96;

        // what's still sounding stops here; then the new notes
        for (auto& n : notes)
            if (n.start < beat - tiny && n.start + n.length > beat + tiny) n.length = juce::jmax (shortest, beat - n.start);
        for (int pitch : pitches)
        {
            const int p = juce::jlimit (0, 127, pitch);
            bool twin = false;
            for (auto& n : notes) if (n.note == p && std::abs (n.start - beat) < tiny) twin = true;
            if (! twin) notes.push_back ({ beat, juce::jmax (shortest, length), p, juce::jlimit (1, 127, velocity) });
        }
        sortNotes (notes);
        return notes;
    }

    bool playsChords (const std::vector<PatternNote>& notes)
    {
        // the notes starting together, by start: which pitch classes (an octave is still one note)
        std::vector<std::pair<double, std::vector<int>>> groups;
        for (auto& n : notes)
        {
            const int pc = ((n.note % 12) + 12) % 12;
            bool found = false;
            for (auto& g : groups)
                if (std::abs (g.first - n.start) < 0.02)
                {
                    if (std::find (g.second.begin(), g.second.end(), pc) == g.second.end()) g.second.push_back (pc);
                    found = true;
                    break;
                }
            if (! found) groups.push_back ({ n.start, { pc } });
        }
        if (groups.empty()) return true;
        int together = 0;
        for (auto& g : groups) if (g.second.size() >= 2) ++together;
        return together * 2 >= (int) groups.size();
    }

    std::vector<int> chordInRange (const Chord& c, const std::vector<int>& intervals, bool oneNote, int low, int high)
    {
        if (high < low) std::swap (low, high);
        std::vector<int> iv = oneNote || intervals.empty() ? std::vector<int> { 0 } : intervals;
        const int span = *std::max_element (iv.begin(), iv.end()) - juce::jmin (0, *std::min_element (iv.begin(), iv.end()));
        const double middle = (low + high) * 0.5 - span * 0.5;      // the root's place, so the chord sits in the middle
        int root = -1;
        for (int r = low; r + span <= high; ++r)
            if (((r % 12) + 12) % 12 == ((c.root % 12) + 12) % 12 && (root < 0 || std::abs (r - middle) < std::abs (root - middle))) root = r;
        if (root < 0) root = nearestWithPc (c.root, juce::roundToInt (middle));   // (a view too small for it: as near as it gets)
        std::vector<int> out;
        for (auto i : iv) out.push_back (juce::jlimit (0, 127, root + i));
        std::sort (out.begin(), out.end());
        out.erase (std::unique (out.begin(), out.end()), out.end());
        return out;
    }

    std::vector<PatternNote> putChord (std::vector<PatternNote> notes, double beat, double length, const std::vector<int>& pitches, int velocity)
    {
        std::vector<PatternNote> out;
        for (auto n : notes)
        {
            if (std::abs (n.start - beat) < 0.06) continue;                             // what started there makes way
            if (n.start < beat && n.start + n.length > beat + tiny) n.length = juce::jmax (shortest, beat - n.start);   // stops there
            out.push_back (n);
        }
        for (int p : pitches) out.push_back ({ beat, juce::jmax (shortest, length), juce::jlimit (0, 127, p), juce::jlimit (1, 127, velocity) });
        sortNotes (out);
        return out;
    }

    int rootNear (const std::vector<PatternNote>& notes, double beat, int rootPitchClass, int low, int high)
    {
        // the notes that start together (not on `beat`: they make way), by their lowest note
        std::vector<std::pair<double, int>> groups;                 // start, lowest note
        for (auto& n : notes)
        {
            if (std::abs (n.start - beat) < 0.06) continue;
            bool found = false;
            for (auto& g : groups) if (std::abs (g.first - n.start) < 0.02) { g.second = juce::jmin (g.second, n.note); found = true; break; }
            if (! found) groups.push_back ({ n.start, n.note });
        }
        std::sort (groups.begin(), groups.end());
        const int pc = ((rootPitchClass % 12) + 12) % 12;
        auto inView = [low, high] (int n) { return n >= low && n <= high; };
        // the same root where you put it before: the latest before, else the first after
        int before = -1, after = -1;
        for (auto& [start, lowest] : groups)
            if (inView (lowest) && ((lowest % 12) + 12) % 12 == pc)
            {
                if (start < beat) before = lowest;
                else if (after < 0) after = lowest;
            }
        if (before >= 0) return before;
        if (after >= 0) return after;
        // else near the chord just before (or, at the start, just after)
        int near = -1;
        for (auto& [start, lowest] : groups) if (inView (lowest) && start < beat) near = lowest;
        if (near < 0) for (auto& [start, lowest] : groups) if (inView (lowest) && start > beat) { near = lowest; break; }
        return near < 0 ? -1 : nearestWithPc (pc, near);
    }

    namespace
    {
        // "Eb" from "Ebmaj9", "F#" from "F#m7", "B" from "Bm"
        juce::String rootText (const juce::String& name)
        {
            if (name.isEmpty()) return {};
            return name.substring (0, name.length() > 1 && (name[1] == '#' || name[1] == 'b') ? 2 : 1);
        }
    }

    Chord spelledLike (Chord c, const Chord& here, const std::vector<Chord>& around)
    {
        const auto mine = rootText (c.name);
        if (mine.isEmpty()) return c;
        auto spellingFor = [&c] (const Chord& other) -> juce::String
        {
            return ((other.root % 12) + 12) % 12 == ((c.root % 12) + 12) % 12 ? rootText (other.name) : juce::String();
        };
        auto theirs = spellingFor (here);
        for (size_t i = 0; theirs.isEmpty() && i < around.size(); ++i) theirs = spellingFor (around[i]);
        if (theirs.isNotEmpty() && theirs != mine) c.name = theirs + c.name.substring (mine.length());
        return c;
    }

    bool notesOfChord (const std::vector<int>& pitches, const Chord& c)
    {
        const auto pcs = c.pitchClasses();
        if (pitches.empty() || pcs.empty()) return false;
        for (int p : pitches)
            if (std::find (pcs.begin(), pcs.end(), ((p % 12) + 12) % 12) == pcs.end()) return false;
        return true;
    }

    std::optional<Chord> chordFromNotes (const std::vector<int>& pitches, int key, KeySpelling spelling)
    {
        // a diminished chord on a minor key's raised 4th is sharp (D#dim in A minor); a chord there otherwise flat (Eb)
        auto rootName = [key, spelling] (int root, const char* suffix)
        {
            const juce::String k (suffix);
            const bool dim = k == "dim" || k == "dim7" || k == "m7b5";
            if (dim && key >= 12 && ((root - key % 12) % 12 + 12) % 12 == 6) return pitchName (root, false);
            return noteNameInKey (root, key, spelling);
        };
        std::vector<int> pcs;
        int bass = 1000;
        for (int p : pitches)
        {
            const int pc = ((p % 12) + 12) % 12;
            if (std::find (pcs.begin(), pcs.end(), pc) == pcs.end()) pcs.push_back (pc);
            bass = juce::jmin (bass, p);
        }
        if (pcs.size() < 3) return std::nullopt;
        std::sort (pcs.begin(), pcs.end());
        const int bassPc = ((bass % 12) + 12) % 12;
        std::optional<Chord> best;
        int bestScore = 1000;
        int rank = 0;
        static const char* suffixes[] = { "", "m", "7", "maj7", "m7", "sus4", "sus2", "dim", "aug", "6", "m6", "9", "m9", "maj9", "add9", "7sus4" };
        // richer chords (1.23.0): only when every note you play is one of theirs (a 9th, 11th or 13th may leave out its
        // 5th, the way players do, when its root is the lowest note), so a C with a stray note is still C
        static const char* richer[] = { "madd9", "6/9", "m6/9", "m7b5", "dim7", "m(maj7)", "13", "m13", "maj13", "m11", "11", "9sus4",
                                        "7b9", "7#9", "7#11", "maj7#11", "13sus4" };
        std::vector<const char*> everyKind (std::begin (suffixes), std::end (suffixes));
        everyKind.insert (everyKind.end(), std::begin (richer), std::end (richer));
        for (auto* suffix : everyKind)
        {
            for (int root = 0; root < 12; ++root)
            {
                auto c = chordFromName (rootName (root, suffix) + suffix);
                if (! c.has_value()) continue;
                auto cp = c->pitchClasses();
                std::sort (cp.begin(), cp.end());
                auto noFifth = cp;
                const int fifth = (c->root + 7) % 12;
                if (cp.size() >= 5) noFifth.erase (std::remove (noFifth.begin(), noFifth.end(), fifth), noFifth.end());
                if (cp != pcs && (noFifth == cp || noFifth != pcs || c->root != bassPc)) continue;   // (no 5th: its root in the bass)
                const int score = (root == bassPc ? 0 : 100) + rank;     // the bass as the root first, then the plainest name
                if (score < bestScore) { bestScore = score; best = c; }
            }
            ++rank;
        }
        if (best.has_value()) return best;
        // no exact chord (a note or two besides it): the chord the most notes belong to, with its root and 3rd there
        double bestFit = -1.0e9;
        rank = 0;
        for (auto* suffix : suffixes)
        {
            for (int root = 0; root < 12; ++root)
            {
                auto c = chordFromName (rootName (root, suffix) + suffix);
                if (! c.has_value()) continue;
                const auto cp = c->pitchClasses();
                int match = 0, missing = 0;
                for (auto pc : cp) { if (std::find (pcs.begin(), pcs.end(), pc) != pcs.end()) ++match; else ++missing; }
                const int extra = (int) pcs.size() - match;
                const bool rootThere = std::find (pcs.begin(), pcs.end(), c->root % 12) != pcs.end();
                const bool thirdThere = cp.size() >= 2 && std::find (pcs.begin(), pcs.end(), cp[1]) != pcs.end();
                if (! rootThere || ! thirdThere || match < 3 || extra >= match) continue;
                const double fit = match * 3.0 - missing * 2.0 - extra * 2.0 + (root == bassPc ? 1.0 : 0.0) - rank * 0.01;
                if (fit > bestFit) { bestFit = fit; best = c; }
            }
            ++rank;
        }
        return best;
    }
}
