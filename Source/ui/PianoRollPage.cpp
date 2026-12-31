#include "PianoRollPage.h"
#include "PluginProcessor.h"
#include "core/Paths.h"
#include "core/DrumLanes.h"
#include "core/GrooveGrabberLink.h"

namespace ss::ui
{
    namespace
    {
        constexpr float rulerH = 46.0f, timeH = 16.0f, velH = 58.0f, barThickness = 10.0f, velGap = 8.0f;
        constexpr int lowest = 24, highest = 96;                       // C0 .. C6 (Cubase's names: middle C, 60, is C3)

        juce::String noteName (int n)
        {
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            // the names Cubase (and most DAWs) give the keys: middle C (60) is C3, so a note here is the note there
            return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2);
        }

        bool inScale (int note, int key)
        {
            static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 };
            const int d = ((note - key % 12) % 12 + 12) % 12;
            for (int i = 0; i < 7; ++i)
                if ((key >= 12 ? minor[i] : major[i]) == d) return true;
            return false;
        }

        struct SnapChoice { const char* name; double beats; };
        const SnapChoice snapChoices[] = { { "Bar", 4.0 }, { "1/2", 2.0 }, { "1/4 (a beat)", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 },
                                           { "1/32", 0.125 }, { "1/8 triplet", 1.0 / 3.0 }, { "1/16 triplet", 1.0 / 6.0 }, { "Off", 0.0 } };

        juce::String snapName (double beats)
        {
            for (auto& s : snapChoices)
                if (std::abs (s.beats - beats) < 1.0e-6) return juce::String (s.name).upToFirstOccurrenceOf (" (", false, false).toUpperCase();
            return "OFF";
        }

        Kind kindForPart (const ArrangementPart& p)
        {
            if (p.type == PartType::drums) return Kind::drums;
            if (p.type == PartType::bass) return Kind::bass;
            return p.instrument;
        }

        // each part's own colour (no two alike), as on ARRANGE
        juce::Colour colourOfRole (const std::vector<ArrangementPart>& parts, const juce::String& role)
        {
            std::vector<Kind> kinds;
            for (auto& p : parts) kinds.push_back (kindForPart (p));
            const auto colours = partColours (kinds);
            for (size_t i = 0; i < parts.size() && i < colours.size(); ++i) if (parts[i].role == role) return colours[i];
            return kindColour (Kind::other);
        }

        bool editable (const ArrangementPart& p)    { return p.type != PartType::none; }
        bool melodic (const ArrangementPart& p)     { return p.type == PartType::bass || p.type == PartType::chords || p.type == PartType::pad || p.type == PartType::hook; }

        int centreFor (PartType t)
        {
            switch (t)
            {
                case PartType::bass:   return 40;
                case PartType::chords: return 62;
                case PartType::pad:    return 60;
                case PartType::hook:   return 70;
                case PartType::drums:
                case PartType::none:   break;
            }
            return 60;
        }
    }

    //==============================================================================
    // The keyboard, the bar ruler, the notes and the velocity lane, with scrolling and zoom. The rows and lines are
    // drawn once into a picture (again only when the view changes); the notes and the playhead go on top.
    class PianoRollPage::Grid : public juce::Component, public juce::SettableTooltipClient, private juce::ScrollBar::Listener
    {
    public:
        // the lowest and highest notes you can see now
        std::pair<int, int> visiblePitches() const
        {
            const int a = noteOfRow (topRow), b = noteOfRow (topRow + visibleRows() - 1);
            return { juce::jmin (a, b), juce::jmax (a, b) };
        }
        explicit Grid (PianoRollPage& p) : page (p)
        {
            for (auto* b : { &hbar, &vbar })
            {
                b->setAutoHide (false);
                b->addListener (this);
                addAndMakeVisible (b);
            }
            setWantsKeyboardFocus (true);
            setMouseClickGrabsKeyboardFocus (true);
        }

        // after opening a part: fit the section across, and show where its notes are
        void reset (bool fit)
        {
            layoutAreas();
            const double beats = page.editor.visibleBars() * 4.0;
            if (fit && notes.getWidth() > 10.0f) pxPerBeat = juce::jlimit (8.0, 220.0, (double) notes.getWidth() / beats);
            scrollBeat = fit ? 0.0 : juce::jlimit (0.0, juce::jmax (0.0, beats - visibleBeats()), scrollBeat);
            int lo = 1 << 20, hi = -1;
            for (auto& e : page.editor.notes())
                if (const int r = rowOf (e.n.note); r >= 0) { lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); }
            const int centre = hi >= lo ? (lo + hi) / 2 : drumRows ? 0 : rowOf (page.part() != nullptr ? centreFor (page.part()->type) : 60);
            topRow = centre - visibleRows() / 2;
            clampScroll();
            updateBars();
            invalidate();
        }

        void invalidate()                   { bgValid = false; repaint(); }

        // the rows: every semitone (C7 at the top, C1 at the bottom), or a row per drum
        // (drums: the drum card's own rows, from drumRowsFor: a Groove Grabber kit's pads, in its order)
        void setRows (bool drums, const std::vector<int>& drumRowNotes = {})
        {
            drumRows = drums;
            rowNotes.clear();
            if (drums) rowNotes = drumRowNotes.empty() ? drumRowsFor (generalMidiDrums()) : drumRowNotes;
            else for (int n = highest; n >= lowest; --n) rowNotes.push_back (n);
            // a lit drum name whose row went away isn't lit any more
            for (auto it = lit.begin(); it != lit.end();)
                it = std::find (rowNotes.begin(), rowNotes.end(), *it) == rowNotes.end() || ! drums ? lit.erase (it) : std::next (it);
            rowH = drums ? 24.0f : 15.0f;
            resized();
        }
        const std::vector<int>& rows() const    { return rowNotes; }

        void setPlayhead (double beats)
        {
            if (std::abs (beats - playhead) < 1.0e-4) return;
            const auto strip = [this] (double b) { return b < 0.0 ? juce::Rectangle<int>()
                                                                  : juce::Rectangle<int> ((int) beatX (b) - 8, 0, 16, getHeight()); };
            repaint (strip (playhead));
            playhead = beats;
            repaint (strip (playhead));
        }

        void zoom (double factor, float anchorX)
        {
            const double anchor = xBeat (anchorX);
            pxPerBeat = juce::jlimit (8.0, 220.0, pxPerBeat * factor);
            scrollBeat = anchor - (anchorX - notes.getX()) / pxPerBeat;
            clampScroll();
            updateBars();
            invalidate();
        }

        float zoomCentre() const            { return notes.getCentreX(); }
        double beatAt (float x) const       { return juce::jmax (0.0, xBeat (x)); }
        double mouseBeat = -1.0;            // where the mouse is over the notes (a paste goes to that bar)

        void resized() override
        {
            layoutAreas();
            hbar.setBounds (juce::Rectangle<float> (notes.getX(), (float) getHeight() - barThickness, notes.getWidth(), barThickness).toNearestInt());
            vbar.setBounds (juce::Rectangle<float> (notes.getRight(), notes.getY(), barThickness, notes.getHeight()).toNearestInt());
            clampScroll();
            updateBars();
            bgValid = false;
        }

        void paint (juce::Graphics& g) override
        {
            const auto& p = pal();
            const auto* part = page.part();
            if (part == nullptr) return;
            // (the picture is made at the screen's pixel size, so it stays sharp in a zoomed window)
            const float pixels = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            if (! bgValid || std::abs (pixels - bgScale) > 0.01f) drawBackground (pixels);
            g.drawImageTransformed (bg, juce::AffineTransform::scale (1.0f / bgScale).translated (notes.getX(), notes.getY()));

            const double total = page.editor.visibleBars() * 4.0;
            const auto colour = colourOfRole (page.parts, part->role);
            {
                juce::Graphics::ScopedSaveState clip (g);
                g.reduceClipRegion (notes.toNearestInt());
                // the other parts, faint
                if (page.ghosts)
                {
                    bool focus = false;
                    for (auto& f : page.ghostFocus) focus = focus || f != page.role;
                    for (int pass = 0; pass < 2; ++pass)              // (the lit part on top)
                        for (size_t i = 0; i < page.ghostNotes.size() && i < page.ghostColours.size() && i < page.ghostRoles.size(); ++i)
                        {
                            const bool lit = focus && page.ghostFocus.contains (page.ghostRoles[i]);
                            if ((pass == 1) != lit) continue;
                            const auto r = noteRect (page.ghostNotes[i]);
                            if (! r.intersects (notes)) continue;
                            const auto c = page.ghostColours[i];
                            if (lit)
                            {
                                // GHOSTS' lit part: a glow round each note, and its name
                                for (int k = 3; k >= 1; --k)
                                {
                                    g.setColour (c.brighter (0.4f).withAlpha (0.07f * (float) (4 - k)));
                                    g.fillRoundedRectangle (r.expanded ((float) k * 1.6f), 3.0f + (float) k);
                                }
                                g.setColour (c.withAlpha (0.3f));
                                g.fillRoundedRectangle (r, 3.0f);
                                g.setColour (c.brighter (0.5f).withAlpha (0.85f));
                                g.drawRoundedRectangle (r, 3.0f, 1.5f);
                                if (r.getWidth() > 30.0f && rowH >= 12.0f && ! drumRows)
                                {
                                    g.setColour (c.brighter (0.9f));
                                    g.setFont (sans (juce::jmin (10.5f, rowH - 3.0f), true));
                                    g.drawText (noteName (page.ghostNotes[i].note), r.reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
                                }
                            }
                            else
                            {
                                g.setColour (c.withAlpha (focus ? 0.05f : 0.12f));
                                g.fillRoundedRectangle (r, 3.0f);
                                g.setColour (c.withAlpha (focus ? 0.18f : 0.45f));
                                g.drawRoundedRectangle (r, 3.0f, 1.0f);
                            }
                        }
                }
                // the notes
                for (auto& e : page.editor.notes())
                {
                    if (e.n.start >= total - 1.0e-6) continue;              // past the section's end (kept, not shown)
                    const auto r = noteRect (e.n);
                    if (! r.intersects (notes)) continue;
                    // (your notes: bright, with a dark edge, so they stand out from any ghosts behind them)
                    const float shade = 0.78f + 0.22f * (float) e.n.velocity / 127.0f;
                    g.setColour (juce::Colour (0xff0b0820).withAlpha (0.9f));
                    g.drawRoundedRectangle (r.expanded (1.0f), 3.5f, 2.0f);
                    g.setColour ((e.selected ? colour.brighter (0.55f) : colour.withMultipliedSaturation (1.15f)).withMultipliedBrightness (e.selected ? 1.0f : shade));
                    g.fillRoundedRectangle (r, 3.0f);
                    g.setColour (e.selected ? juce::Colours::white : colour.brighter (0.8f));
                    g.drawRoundedRectangle (r, 3.0f, e.selected ? 1.8f : 1.1f);
                    if (r.getWidth() > 30.0f && rowH >= 12.0f && ! drumRows)
                    {
                        g.setColour (juce::Colour (0xff141040));
                        g.setFont (sans (juce::jmin (11.0f, rowH - 3.0f), true));
                        g.drawText (noteName (e.n.note), r.reduced (4.0f, 0.0f), juce::Justification::centredLeft, false);
                    }
                    // the end you can drag
                    if (r.getWidth() > 14.0f)
                    {
                        g.setColour (juce::Colour (0xff141040).withAlpha (0.35f));
                        g.fillRect (r.getRight() - 5.0f, r.getY() + 3.0f, 2.0f, r.getHeight() - 6.0f);
                    }
                }
                if (! box.isEmpty())
                {
                    g.setColour (p.text.withAlpha (0.08f));
                    g.fillRect (box);
                    g.setColour (p.text.withAlpha (0.8f));
                    const float dashes[] = { 5.0f, 4.0f };
                    juce::Path outline;
                    outline.addRectangle (box);
                    juce::Path dashed;
                    juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
                    g.fillPath (dashed);
                }
                if (page.looping && page.loopTo > page.loopFrom)
                {
                    const float a = (float) beatX (page.loopFrom), b = (float) beatX (page.loopTo);
                    g.setColour (p.gold.withAlpha (0.06f));
                    g.fillRect (juce::Rectangle<float> (a, notes.getY(), b - a, notes.getHeight()));
                    g.setColour (p.gold.withAlpha (0.6f));
                    for (float x : { a, b }) g.fillRect (x - 0.5f, notes.getY(), 1.0f, notes.getHeight());
                }
                if (playhead >= 0.0)
                {
                    g.setColour (p.gold);
                    g.fillRect ((float) beatX (playhead) - 1.0f, notes.getY(), 2.5f, notes.getHeight());
                }
                if (page.stepInput)
                {
                    // STEP INPUT's cursor: where the next keys go, and how long they'll be
                    const float x = (float) beatX (page.stepCursor), x2 = (float) beatX (page.stepCursor + page.stepLength());
                    g.setColour (p.blue.withAlpha (0.16f));
                    g.fillRect (x, notes.getY(), juce::jmax (2.0f, x2 - x), notes.getHeight());
                    g.setColour (p.blue.brighter (0.5f));
                    g.fillRect (x - 1.0f, notes.getY(), 2.5f, notes.getHeight());
                }
            }
            drawRuler (g);
            drawKeys (g, colour);
            drawVelocity (g, colour);
        }

        void mouseMove (const juce::MouseEvent& e) override
        {
            const auto pos = e.position;
            mouseBeat = notes.contains (pos) ? xBeat (pos.x) : -1.0;
            auto shape = juce::MouseCursor::NormalCursor;
            if (keys.contains (pos) || ruler.contains (pos)) shape = juce::MouseCursor::PointingHandCursor;
            else if (notes.contains (pos))
            {
                const int i = page.editor.noteAt (xBeat (pos.x), yPitch (pos.y));
                if (i >= 0) shape = page.editor.nearEnd (i, xBeat (pos.x), 7.0 / pxPerBeat) || page.editor.nearStart (i, xBeat (pos.x), 7.0 / pxPerBeat)
                                        ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor;
                // (drawing: the arrow; a note starts where its tip clicks)
            }
            else if (vel.contains (pos)) shape = juce::MouseCursor::UpDownResizeCursor;
            else if (naturalArea().contains (pos)) shape = juce::MouseCursor::PointingHandCursor;
            if (naturalArea().contains (pos)) setTooltip ("NATURALIZE: how hard each note plays, like a player would (the beats a little harder, a little "
                                                          "different each note); the selected notes, or all of them. Each click: another take (UNDO goes back)");
            else if (drumRows && keys.contains (pos))
                setTooltip ("Click a drum's name to hear it. Drag the name into your DAW for just that drum's MIDI (drop it on a track with "
                            "this kit). Shift-click (or Ctrl-click) names to light up several, then drag one of them for all of theirs. "
                            "Shift-click again to turn one off. It drags what the DRAG tag drags: this pattern, or the sections ticked in "
                            "its right-click menu.");
            else setTooltip ({});
            repaint (naturalArea().expanded (2.0f).toNearestInt());
            setMouseCursor (shape);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            grabKeyboardFocus();
            auto& ed = page.editor;
            const auto pos = e.position;
            drag = Drag::none;
            copyable = false;
            if (keys.contains (pos))
            {
                heard = yPitch (pos.y);
                page.preview (heard);
                drag = Drag::keys;
                draggedOut = false;
                // a drum's name Shift-clicked (Ctrl on Windows, Cmd on a Mac): lit up, or not any more; dragging a lit name
                // drags every lit drum (1.26.0)
                if (drumRows && ! e.mods.isPopupMenu() && (e.mods.isShiftDown() || e.mods.isCommandDown()))
                    toggleLit (heard);
                repaint();
                return;
            }
            if (naturalArea().contains (pos) && ! e.mods.isPopupMenu())
            {
                page.naturalizeVelocity();                   // NATURALIZE
                repaint();
                return;
            }
            if (vel.contains (pos))
            {
                velNote = nearestStart (pos.x);
                if (velNote >= 0)
                {
                    ed.beginDrag();
                    ed.dragVelocity (velNote, velocityAt (pos.y));
                    drag = Drag::velocity;
                    repaint();
                }
                return;
            }
            if (page.stepInput && notes.contains (pos) && ! e.mods.isPopupMenu())
            {
                page.setStepCursor (xBeat (pos.x));          // STEP INPUT: the cursor goes where you click
                return;
            }
            if (ruler.contains (pos) && pos.y < ruler.getY() + timeH && ! e.mods.isPopupMenu() && page.looping)
            {
                // LOOP: grab an end to move it
                if (std::abs (pos.x - (float) beatX (page.loopFrom)) < 8.0f) { drag = Drag::loopStart; return; }
                if (std::abs (pos.x - (float) beatX (page.loopTo)) < 8.0f) { drag = Drag::loopEnd; return; }
            }
            if (ruler.contains (pos) && pos.y < ruler.getY() + timeH && ! e.mods.isPopupMenu())
            {
                // the very top: the playhead goes here (drag to move it)
                page.setCue (ed.snapNearest (beatAt (pos.x)));
                drag = Drag::cue;
                return;
            }
            if (ruler.contains (pos) && ! e.mods.isPopupMenu())
            {
                // a beat's chord, along the top: pick your own (and put it in)
                const int beat = juce::jlimit (0, page.editor.visibleBars() * 4 - 1, (int) std::floor (xBeat (pos.x)));
                const auto x = (float) beatX (beat);
                page.showChordMenu (beat, localAreaToGlobal (juce::Rectangle<float> (x, ruler.getY(), (float) pxPerBeat, ruler.getHeight()).toNearestInt()));
                return;
            }
            if (! notes.contains (pos)) return;
            const double beat = xBeat (pos.x);
            const int pitch = yPitch (pos.y);
            const int i = ed.noteAt (beat, pitch);
            if (wantsCopy (e) && (e.mods.isPopupMenu() || page.tool != Tool::erase))
            {
                // Ctrl / Alt + drag, either button: a copy (1.25.1). Any note pressed copies, never stretches (a short
                // note is nearly all ends), and so does a press anywhere inside the highlighted notes' area, between them
                // too (a chord's gaps). Outside it, Ctrl + drag still draws a box.
                int grab = -1;
                if (i >= 0)
                {
                    if (! ed.notes()[(size_t) i].selected || e.mods.isShiftDown()) ed.select (i, e.mods.isShiftDown());
                    if (ed.notes()[(size_t) i].selected) grab = i;
                }
                else grab = selectedAround (beat, yRow (pos.y));
                if (grab >= 0)
                {
                    grabbed = grab;
                    downBeat = beat;
                    downPitch = pitch;
                    ed.beginDrag();
                    drag = Drag::move;
                    copyable = true;
                    ed.setDragCopy (true);
                    heard = ed.notes()[(size_t) grab].n.note;
                    page.preview (heard);
                    repaint();
                    return;
                }
            }
            if (e.mods.isPopupMenu())
            {
                // the right button selects: a note (Shift adds it), or drag a box round some
                if (i >= 0)
                {
                    if (! ed.notes()[(size_t) i].selected || e.mods.isShiftDown()) ed.select (i, e.mods.isShiftDown());
                    grabbed = i;
                    downBeat = beat;
                    downPitch = pitch;
                    ed.beginDrag();
                    drag = Drag::move;
                    copyable = true;                         // (Ctrl or Alt: a copy)
                    ed.setDragCopy (wantsCopy (e));
                    heard = ed.notes()[(size_t) i].n.note;
                }
                else
                {
                    if (! e.mods.isShiftDown()) ed.selectNone();
                    startBox (pos);
                }
                repaint();
                return;
            }
            if (page.tool == Tool::erase)
            {
                if (i >= 0) { ed.erase (i); page.edited(); }
                drag = Drag::erase;
                return;
            }
            downBeat = beat;
            downPitch = pitch;
            if (page.tool == Tool::stamp)
            {
                // the chord picked, here; drag straight away to move it
                page.stampAt (beat, pitch);
                grabbed = -1;
                for (size_t k = 0; k < ed.notes().size(); ++k) if (ed.notes()[k].selected) grabbed = (int) k;
                heard = grabbed >= 0 ? ed.notes()[(size_t) grabbed].n.note : -1;
                ed.beginDrag();
                drag = Drag::move;
                repaint();
                return;
            }
            if (i >= 0 && e.getNumberOfClicks() >= 2 && page.tool == Tool::draw)
            {
                ed.erase (i);                            // DRAW: a double-click on a note deletes it
                page.edited();
                drag = Drag::none;
                repaint();
                return;
            }
            if (i >= 0)
            {
                if (! ed.notes()[(size_t) i].selected || e.mods.isShiftDown()) ed.select (i, e.mods.isShiftDown());
                grabbed = i;
                ed.beginDrag();
                drag = ed.nearEnd (i, beat, 7.0 / pxPerBeat) ? Drag::resize : ed.nearStart (i, beat, 7.0 / pxPerBeat) ? Drag::resizeStart : Drag::move;
                heard = ed.notes()[(size_t) i].n.note;
                if (drag == Drag::move)
                {
                    copyable = true;                         // Ctrl or Alt held (or pressed while dragging): a copy
                    ed.setDragCopy (wantsCopy (e));
                    page.preview (heard);
                }
            }
            else if (page.tool == Tool::select || e.mods.isCommandDown() || e.mods.isShiftDown())
            {
                if (! e.mods.isShiftDown()) ed.selectNone();
                startBox (pos);
            }
            else
            {
                grabbed = ed.addNote (beat, pitch);
                page.edited();
                heard = pitch;
                page.preview (pitch);
                downBeat = ed.notes()[(size_t) grabbed].n.start;
                ed.beginDrag();
                drag = Drag::move;
            }
            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto& ed = page.editor;
            const auto pos = e.position;
            // past the grid's edge: the view scrolls that way (rows too when it's notes or a box)
            const bool rowsToo = drag == Drag::move || drag == Drag::box || drag == Drag::erase;
            if (rowsToo || drag == Drag::resize || drag == Drag::resizeStart || drag == Drag::cue || drag == Drag::loopStart || drag == Drag::loopEnd)
            {
                beginDragAutoRepeat (40);                    // held still past the edge: it keeps scrolling
                autoScroll (pos, rowsToo);
            }
            switch (drag)
            {
                case Drag::keys:
                    if (drumRows)
                    {
                        // a drum's name dragged out (6 px from the press): a MIDI file of just its hits (every lit drum's,
                        // when it's lit) for its own DAW track
                        if (! draggedOut && ! e.mods.isPopupMenu() && e.getDistanceFromDragStart() >= 6)
                        {
                            draggedOut = true;
                            const auto lanes = drumsToDrag (heard);
                            drag = Drag::none;               // (Windows: the drag ends without a mouse up here)
                            page.dragDrums (lanes);
                            repaint();
                        }
                        break;
                    }
                    if (const int pitch = yPitch (pos.y); pitch != heard) { heard = pitch; page.preview (pitch); }
                    break;
                case Drag::cue:
                    page.setCue (ed.snapNearest (beatAt (pos.x)));
                    break;
                case Drag::loopStart:
                case Drag::loopEnd:
                {
                    const double at = std::round (beatAt (pos.x));          // (to a beat)
                    if (drag == Drag::loopStart) page.setLoopRange (juce::jmin (at, page.loopTo - 1.0), page.loopTo);
                    else page.setLoopRange (page.loopFrom, juce::jmax (at, page.loopFrom + 1.0));
                    repaint();
                    break;
                }
                case Drag::resizeStart:
                {
                    double d = xBeat (pos.x) - downBeat;
                    if (ed.snap > 0.0) d = std::round (d / ed.snap) * ed.snap;
                    ed.dragResizeStart (d);
                    repaint();
                    break;
                }
                case Drag::velocity:
                    ed.dragVelocity (velNote, velocityAt (pos.y));
                    repaint();
                    break;
                case Drag::erase:
                    if (notes.contains (pos))
                        if (const int i = ed.noteAt (xBeat (pos.x), yPitch (pos.y)); i >= 0) { ed.erase (i); page.edited(); }
                    break;
                case Drag::move:
                {
                    if (copyable && wantsCopy (e) != ed.dragCopies()) ed.setDragCopy (wantsCopy (e));
                    double d = xBeat (pos.x) - downBeat;
                    if (ed.snap > 0.0) d = std::round (d / ed.snap) * ed.snap;
                    const int dp = rowOf (downPitch) - yRow (pos.y);          // up: semitones, or drums
                    ed.dragMove (d, dp);
                    if (grabbed >= 0 && grabbed < (int) ed.notes().size())
                        if (const int now = ed.notes()[(size_t) grabbed].n.note; now != heard) { heard = now; page.preview (now); }
                    repaint();
                    break;
                }
                case Drag::resize:
                {
                    double d = xBeat (pos.x) - downBeat;
                    if (ed.snap > 0.0) d = std::round (d / ed.snap) * ed.snap;
                    ed.dragResize (d);
                    repaint();
                    break;
                }
                case Drag::box:
                {
                    // from where it started (scrolled out of sight, maybe) to the mouse (kept inside the grid)
                    const juce::Point<float> from ((float) beatX (boxBeat), notes.getY() + (float) (boxRow - topRow) * rowH);
                    const juce::Point<float> to (juce::jlimit (notes.getX(), notes.getRight(), pos.x), juce::jlimit (notes.getY(), notes.getBottom(), pos.y));
                    const auto whole = juce::Rectangle<float> (from, to);
                    box = whole.getIntersection (notes);
                    if (drumRows)
                    {
                        std::vector<int> inBox;
                        for (int r = yRow (whole.getY()); r <= yRow (whole.getBottom() - 1.0f); ++r) inBox.push_back (noteOfRow (r));
                        ed.selectBox (xBeat (whole.getX()), xBeat (whole.getRight()), inBox, e.mods.isShiftDown());
                    }
                    else
                        ed.selectBox (xBeat (whole.getX()), xBeat (whole.getRight()), yPitch (whole.getBottom() - 1.0f), yPitch (whole.getY()), e.mods.isShiftDown());
                    repaint();
                    break;
                }
                case Drag::none:
                    break;
            }
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            const bool copied = drag == Drag::move && page.editor.dragCopies();
            if ((drag == Drag::move || drag == Drag::resize || drag == Drag::resizeStart || drag == Drag::velocity) && page.editor.endDrag())
            {
                page.edited();
                if (copied)
                {
                    // a chord copied somewhere else: the strip says what it is there, like a paste
                    std::vector<PatternNote> moved;
                    for (auto& n : page.editor.notes()) if (n.selected) moved.push_back (n.n);
                    page.nameChordsFrom (moved);
                }
            }
            copyable = false;
            drag = Drag::none;
            box = {};
            grabbed = velNote = -1;
            repaint();
        }

        void mouseExit (const juce::MouseEvent&) override   { mouseBeat = -1.0; }

        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (e.mods.isCommandDown())
            {
                zoom (w.deltaY > 0.0f ? 1.15 : 1.0 / 1.15, e.position.x);
                return;
            }
            if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
                scrollBeat -= (double) (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * visibleBeats() * 0.5;
            else
                topRow -= juce::roundToInt (w.deltaY * 10.0f);
            clampScroll();
            updateBars();
            invalidate();
        }

        // Dragging past the grid's edge (a box, notes, a note's end, the playhead, the loop's ends): the view scrolls that
        // way, faster the further past, and keeps going while the mouse is held there (1.25.0). True when it moved.
        bool autoScroll (juce::Point<float> pos, bool rowsToo)
        {
            auto past = [] (float v, float lo, float hi) { return v < lo ? v - lo : v > hi ? v - hi : 0.0f; };
            const float dx = past (pos.x, notes.getX() + 3.0f, notes.getRight() - 3.0f);
            const float dy = rowsToo ? past (pos.y, notes.getY() + 3.0f, notes.getBottom() - 3.0f) : 0.0f;
            if (dx == 0.0f && dy == 0.0f) return false;
            const double wasBeat = scrollBeat;
            const int wasRow = topRow;
            if (dx != 0.0f)
                scrollBeat += (double) std::copysign (juce::jlimit (6.0f, 60.0f, std::abs (dx) * 0.6f), dx) / pxPerBeat;
            if (dy != 0.0f)
                topRow += (dy < 0.0f ? -1 : 1) * juce::jlimit (1, 3, 1 + (int) (std::abs (dy) / 40.0f));
            clampScroll();
            if (std::abs (scrollBeat - wasBeat) < 1.0e-9 && topRow == wasRow) return false;
            updateBars();
            invalidate();
            return true;
        }
        double getScrollBeat() const        { return scrollBeat; }
        void zoomForTests (double factor)   { zoom (factor, notes.getX()); }
        juce::Rectangle<float> notesArea() const   { return notes; }
        // (the tests) where a beat and note are, the note's row scrolled into view
        juce::Point<float> pointFor (double beat, int note)
        {
            if (const int r = rowOf (note); r >= 0 && (r < topRow || r >= topRow + visibleRows()))
            {
                topRow = r - visibleRows() / 2;
                clampScroll();
                updateBars();
                invalidate();
            }
            return { (float) beatX (beat), pitchY (note) + rowH * 0.5f };
        }

    private:
        enum class Drag { none, keys, velocity, erase, move, resize, resizeStart, box, cue, loopStart, loopEnd };
        void startBox (juce::Point<float> pos)
        {
            downPos = pos;
            boxBeat = xBeat (pos.x);
            boxRow = (double) topRow + (pos.y - notes.getY()) / rowH;
            drag = Drag::box;
        }
        static bool wantsCopy (const juce::MouseEvent& e)   { return e.mods.isCommandDown() || e.mods.isAltDown(); }
        // A highlighted note, when (beat, row) is inside the highlighted notes' area: from the first one's start to the
        // last one's end, and from the top one's row to the bottom one's. -1 outside it (or with nothing highlighted).
        int selectedAround (double beat, int row) const
        {
            const auto& all = page.editor.notes();
            int any = -1, top = 1 << 20, bottom = -1;
            double from = 1.0e9, to = -1.0e9;
            for (size_t k = 0; k < all.size(); ++k)
                if (all[k].selected)
                {
                    const int r = rowOf (all[k].n.note);
                    if (r < 0) continue;
                    any = (int) k;
                    from = juce::jmin (from, all[k].n.start);
                    to = juce::jmax (to, all[k].n.start + all[k].n.length);
                    top = juce::jmin (top, r);
                    bottom = juce::jmax (bottom, r);
                }
            return any >= 0 && beat >= from && beat <= to && row >= top && row <= bottom ? any : -1;
        }
        bool copyable = false;                               // moving notes that were there: Ctrl / Alt makes it a copy

        void layoutAreas()
        {
            auto r = getLocalBounds().toFloat();
            r.removeFromBottom (barThickness);
            vel = r.removeFromBottom (velH).withTrimmedLeft (keysW()).withTrimmedRight (barThickness);
            r.removeFromBottom (velGap);
            ruler = r.removeFromTop (rulerH).withTrimmedLeft (keysW()).withTrimmedRight (barThickness);
            keys = r.removeFromLeft (keysW());
            r.removeFromRight (barThickness);
            notes = r;
        }

        double visibleBeats() const         { return notes.getWidth() / pxPerBeat; }
        int visibleRows() const             { return juce::jmax (1, (int) (notes.getHeight() / rowH)); }
        double beatX (double b) const       { return notes.getX() + (b - scrollBeat) * pxPerBeat; }
        double xBeat (float x) const        { return scrollBeat + (x - notes.getX()) / pxPerBeat; }
        int numRows() const                 { return (int) rowNotes.size(); }
        float keysW() const                 { return drumRows ? 150.0f : 64.0f; }
        int rowOf (int note) const
        {
            if (! drumRows) return note >= lowest && note <= highest ? highest - note : -1;
            for (size_t i = 0; i < rowNotes.size(); ++i) if (rowNotes[i] == note) return (int) i;
            return -1;
        }
        int noteOfRow (int row) const       { return rowNotes.empty() ? 60 : rowNotes[(size_t) juce::jlimit (0, numRows() - 1, row)]; }
        float rowY (int row) const          { return notes.getY() + (float) (row - topRow) * rowH; }
        float pitchY (int p) const          { const int r = rowOf (p); return r < 0 ? -10000.0f : rowY (r); }
        int yRow (float y) const            { return juce::jlimit (0, juce::jmax (0, numRows() - 1), topRow + (int) std::floor ((y - notes.getY()) / rowH)); }
        int yPitch (float y) const          { return noteOfRow (yRow (y)); }
        int velocityAt (float y) const      { return juce::jlimit (1, 127, juce::roundToInt (1.0f + 126.0f * (vel.getBottom() - 3.0f - y) / (vel.getHeight() - 8.0f))); }

        juce::Rectangle<float> noteRect (const PatternNote& n) const
        {
            return { (float) beatX (n.start) + 0.5f, pitchY (n.note) + 1.0f, juce::jmax (3.0f, (float) (n.length * pxPerBeat) - 1.0f), rowH - 2.0f };
        }

        int nearestStart (float x) const
        {
            int best = -1;
            float bestD = 9.0f;
            const double total = page.editor.visibleBars() * 4.0;
            for (size_t i = 0; i < page.editor.notes().size(); ++i)
            {
                const auto& n = page.editor.notes()[i].n;
                if (n.start >= total) continue;
                const float d = std::abs ((float) beatX (n.start) + 3.0f - x);
                if (d < bestD) { bestD = d; best = (int) i; }
            }
            return best;
        }

        void clampScroll()
        {
            const double beats = page.editor.visibleBars() * 4.0;
            scrollBeat = juce::jlimit (0.0, juce::jmax (0.0, beats - visibleBeats()), scrollBeat);
            topRow = juce::jlimit (0, juce::jmax (0, numRows() - visibleRows()), topRow);
        }

        void updateBars()
        {
            const double beats = page.editor.visibleBars() * 4.0;
            hbar.setRangeLimits (0.0, juce::jmax (beats, visibleBeats()), juce::dontSendNotification);
            hbar.setCurrentRange (scrollBeat, visibleBeats(), juce::dontSendNotification);
            vbar.setRangeLimits (0.0, juce::jmax (numRows(), visibleRows()), juce::dontSendNotification);
            vbar.setCurrentRange (topRow, visibleRows(), juce::dontSendNotification);
        }

        void scrollBarMoved (juce::ScrollBar* b, double start) override
        {
            if (b == &hbar) scrollBeat = start;
            else topRow = juce::roundToInt (start);
            clampScroll();
            invalidate();
        }

        // the rows (the key's notes brighter, the bar's chord gold) and the lines: drawn once per view
        void drawBackground (float pixels)
        {
            const auto& p = pal();
            const int w = juce::jmax (1, (int) notes.getWidth()), h = juce::jmax (1, (int) notes.getHeight());
            bgScale = pixels;
            bg = juce::Image (juce::Image::ARGB, juce::roundToInt ((float) w * pixels), juce::roundToInt ((float) h * pixels), true);
            juce::Graphics g (bg);
            g.addTransform (juce::AffineTransform::scale (pixels));
            const bool light = isLightTheme();
            const auto keyRow = light ? juce::Colour (0xfff4efe4) : p.panelHi.withAlpha (0.75f);
            const auto otherRow = light ? juce::Colour (0xffe2dacb) : juce::Colour (0xff0d0a26);
            const int key = page.plan.key;
            const auto& arr = page.proc.song.arrangement;
            std::vector<Chord> chords;
            if (page.section >= 0 && page.section < (int) arr.sections.size()) chords = sectionChords (page.plan, arr.sections[(size_t) page.section]);
            const double total = page.editor.visibleBars() * 4.0;
            const float ox = notes.getX(), oy = notes.getY();
            for (int row = topRow; row < numRows() && rowY (row) - oy < (float) h; ++row)
            {
                const int pitch = noteOfRow (row);
                const float y = rowY (row) - oy;
                if (drumRows)
                {
                    // a row per drum, in turn lighter and darker; a line between the cymbals, the toms, the kit and the rest
                    g.setColour (row % 2 == 0 ? keyRow : keyRow.interpolatedWith (otherRow, 0.45f));
                    g.fillRect (0.0f, y, (float) w, rowH);
                    g.setColour (juce::Colours::black.withAlpha (light ? 0.06f : 0.28f));
                    g.fillRect (0.0f, y + rowH - 1.0f, (float) w, 1.0f);
                    if (pitch == 44 || pitch == 45 || pitch == 35)
                    {
                        g.setColour (p.dim.withAlpha (0.55f));
                        g.fillRect (0.0f, y + rowH - 1.0f, (float) w, 1.0f);
                    }
                    continue;
                }
                g.setColour (inScale (pitch, key) ? keyRow : otherRow);
                g.fillRect (0.0f, y, (float) w, rowH);
                for (size_t bar = 0; bar < chords.size(); ++bar)
                {
                    const auto pcs = chords[bar].pitchClasses();
                    const int pc = pitch % 12;
                    if (std::find (pcs.begin(), pcs.end(), pc) == pcs.end()) continue;
                    const float x0 = (float) beatX (bar * 4.0) - ox, x1 = (float) beatX ((bar + 1) * 4.0) - ox;
                    g.setColour (p.gold.withAlpha (pc == chords[bar].root % 12 ? 0.2f : 0.1f));
                    g.fillRect (x0, y, x1 - x0, rowH);
                }
                g.setColour (juce::Colours::black.withAlpha (light ? 0.06f : 0.28f));
                g.fillRect (0.0f, y + rowH - 1.0f, (float) w, 1.0f);
                if (pitch % 12 == 0)
                {
                    g.setColour (p.dim.withAlpha (0.45f));
                    g.fillRect (0.0f, y + rowH - 1.0f, (float) w, 1.0f);
                }
            }
            // lines: bars, beats, and the snap when there's room
            const double snap = page.editor.snap;
            const double step = snap > 0.0 && snap * pxPerBeat >= 7.0 ? snap : 1.0;
            for (double b = std::floor (scrollBeat / step) * step; b <= scrollBeat + visibleBeats() + step; b += step)
            {
                const float x = (float) beatX (b) - ox;
                const bool bar = std::abs (std::fmod (b, 4.0)) < 1.0e-6, beat = std::abs (b - std::round (b)) < 1.0e-6;
                g.setColour (p.dim.withAlpha (bar ? 0.7f : beat ? 0.32f : 0.13f));
                g.fillRect (x, 0.0f, bar ? 1.5f : 1.0f, (float) h);
            }
            // after the section's end
            const float end = (float) beatX (total) - ox;
            if (end < (float) w)
            {
                g.setColour (juce::Colours::black.withAlpha (0.45f));
                g.fillRect (end, 0.0f, (float) w - end, (float) h);
            }
            bgValid = true;
        }

        void drawRuler (juce::Graphics& g) const
        {
            const auto& p = pal();
            g.setColour (p.panelHi.withAlpha (0.9f));
            g.fillRoundedRectangle (ruler.withTrimmedBottom (3.0f), 6.0f);
            // the playhead's row, along the very top
            g.setColour (p.bgTop.withAlpha (0.55f));
            g.fillRoundedRectangle (ruler.withHeight (timeH), 6.0f);
            const auto& arr = page.proc.song.arrangement;
            std::vector<Chord> chords;
            if (page.section >= 0 && page.section < (int) arr.sections.size()) chords = sectionChords (page.plan, arr.sections[(size_t) page.section]);
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (ruler.toNearestInt());
            for (int bar = 0; bar < page.editor.visibleBars(); ++bar)
            {
                const float x = (float) beatX (bar * 4.0);
                if (x > ruler.getRight() || x + (float) (4.0 * pxPerBeat) < ruler.getX()) continue;
                g.setColour (p.gold.withAlpha (0.8f));
                g.fillRect (x, ruler.getY() + 3.0f, 1.5f, ruler.getHeight() - 6.0f);
                g.setColour (p.dim);
                g.setFont (sans (10.5f));
                g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 5.0f, ruler.getY() + 1.0f, 40.0f, timeH - 2.0f), juce::Justification::centredLeft, false);
                if ((size_t) bar < chords.size())
                {
                    g.setColour (p.gold);
                    g.setFont (sans (13.5f, true));
                    g.drawText (chords[(size_t) bar].name, juce::Rectangle<float> (x + 5.0f, ruler.getY() + timeH + 4.0f, (float) (4.0 * pxPerBeat) - 8.0f, 19.0f),
                                juce::Justification::centredLeft, true);
                }
                for (int beat = 1; beat < 4 && pxPerBeat > 14.0; ++beat)
                {
                    g.setColour (p.dim.withAlpha (0.6f));
                    g.fillRect ((float) beatX (bar * 4.0 + beat), ruler.getY() + timeH - 6.0f, 1.0f, 6.0f);
                    g.fillRect ((float) beatX (bar * 4.0 + beat), ruler.getBottom() - 8.0f, 1.0f, 5.0f);
                }
                // your chords from a mid-bar beat (or a 16th between beats, 1.27.0) on, each to its bar's end (the next over it)
                if (page.section >= 0 && page.section < (int) arr.sections.size())
                {
                    const auto& sec = arr.sections[(size_t) page.section];
                    const int perBar = 4 * stepsPerBeat;
                    std::vector<std::pair<int, juce::String>> mids;          // 16ths into the bar, the chord
                    for (int beat = 1; beat < 4; ++beat)
                        if (auto it = sec.beatChords.find (bar * 4 + beat); it != sec.beatChords.end()) mids.push_back ({ beat * stepsPerBeat, it->second });
                    if (! sec.stepChords.empty())
                        for (int st = 1; st < perBar; ++st)
                            if (st % stepsPerBeat != 0)
                                if (auto it = sec.stepChords.find (bar * perBar + st); it != sec.stepChords.end()) mids.push_back ({ st, it->second });
                    std::sort (mids.begin(), mids.end());
                    for (auto& [st, name] : mids)
                    {
                        const double at = bar * 4.0 + st / (double) stepsPerBeat;
                        const float bx = (float) beatX (at), w = (float) (pxPerBeat * (bar * 4.0 + 4.0 - at));
                        g.setColour (p.panelHi);
                        g.fillRect (bx, ruler.getY() + timeH + 2.0f, w, 21.0f);
                        g.setColour (p.gold.withAlpha (0.7f));
                        g.fillRect (bx, ruler.getY() + timeH + 1.0f, 1.0f, ruler.getHeight() - timeH - 4.0f);
                        g.setColour (p.gold);
                        g.setFont (sans (12.5f, true));
                        g.drawText (name, juce::Rectangle<float> (bx + 4.0f, ruler.getY() + timeH + 4.0f, w - 6.0f, 19.0f), juce::Justification::centredLeft, true);
                    }
                }
            }
            if (page.looping && page.loopTo > page.loopFrom)
            {
                // LOOP: its stretch on the top row, gold ends to drag
                const float a = (float) beatX (page.loopFrom), b = (float) beatX (page.loopTo);
                g.setColour (p.gold.withAlpha (0.3f));
                g.fillRect (juce::Rectangle<float> (a, ruler.getY() + 1.0f, b - a, timeH - 2.0f));
                g.setColour (p.gold);
                for (float x : { a, b }) g.fillRoundedRectangle (x - 3.0f, ruler.getY(), 6.0f, timeH, 2.0f);
            }
            if (playhead >= 0.0)
            {
                const float x = (float) beatX (playhead);
                juce::Path marker;
                marker.addTriangle (x - 7.0f, ruler.getY() + 1.0f, x + 7.0f, ruler.getY() + 1.0f, x, ruler.getY() + timeH - 1.0f);
                g.setColour (p.gold);
                g.fillPath (marker);
            }
        }

        void drawKeys (juce::Graphics& g, juce::Colour colour) const
        {
            const auto& p = pal();
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (keys.toNearestInt());
            for (int row = topRow; row < numRows() && rowY (row) < keys.getBottom(); ++row)
            {
                const int pitch = noteOfRow (row);
                const float y = rowY (row);
                if (drumRows)
                {
                    // the drums' names: click one to hear it
                    const bool hot = pitch == heard && drag == Drag::keys;
                    const bool on = lit.count (pitch) > 0;          // Shift-clicked: dragged out together
                    g.setColour (hot ? p.gold.withAlpha (0.8f) : p.panelHi.withAlpha (row % 2 == 0 ? 0.95f : 0.75f));
                    g.fillRect (keys.getX(), y, keys.getWidth(), rowH);
                    if (on && ! hot)
                    {
                        g.setColour (colour.withAlpha (0.38f));
                        g.fillRect (keys.getX(), y, keys.getWidth(), rowH);
                    }
                    g.setColour (juce::Colours::black.withAlpha (0.25f));
                    g.fillRect (keys.getX(), y + rowH - 1.0f, keys.getWidth(), 1.0f);
                    if (on)
                    {
                        g.setColour (colour.brighter (0.45f));
                        g.drawRect (juce::Rectangle<float> (keys.getX() + 1.0f, y + 1.0f, keys.getWidth() - 2.0f, rowH - 2.0f), 1.6f);
                    }
                    // the drum's name on this kit, and the key it plays in the DAW ("C1 (36)", as Groove Grabber shows it)
                    auto label = juce::Rectangle<float> (keys.getX() + 8.0f, y, keys.getWidth() - 14.0f, rowH);
                    const auto key = drumRowKey (page.kit, pitch);
                    g.setColour (hot ? p.goldText : p.muted);
                    g.setFont (sans (10.5f));
                    g.drawText (key, label, juce::Justification::centredRight, false);
                    g.setColour (hot ? p.goldText : p.text);
                    g.setFont (sans (12.0f, true));
                    g.drawText (drumRowName (page.kit, pitch), label.withTrimmedRight (key.isEmpty() ? 0.0f : 52.0f),
                                juce::Justification::centredLeft, true);
                    continue;
                }
                const bool black = juce::String ("0101001010100").substring (pitch % 12, pitch % 12 + 1) == "1";
                g.setColour (juce::Colour (0xfff3f0fb));
                g.fillRect (keys.getX(), y, keys.getWidth(), rowH);
                g.setColour (juce::Colour (0xffbdb6dc));
                g.fillRect (keys.getX(), y + rowH - 0.6f, keys.getWidth(), 0.6f);
                if (black)
                {
                    g.setColour (juce::Colour (0xff1a1640));
                    g.fillRoundedRectangle (keys.getX(), y + 1.0f, keys.getWidth() * 0.6f, rowH - 2.0f, 2.0f);
                }
                if (pitch == heard && drag == Drag::keys)
                {
                    g.setColour (p.gold.withAlpha (0.7f));
                    g.fillRect (keys.getX(), y, keys.getWidth(), rowH);
                }
                if (rowH >= 9.0f)
                {
                    // every key's name (the C's and the song's key note stand out)
                    const bool home = pitch % 12 == page.plan.key % 12, c = pitch % 12 == 0;
                    g.setColour (home ? p.goldDeep : c ? juce::Colour (0xff4a4470) : juce::Colour (0xff8a84ad));
                    g.setFont (sans (juce::jmin (10.0f, rowH - 3.0f), home || c));
                    g.drawText (noteName (pitch), juce::Rectangle<float> (keys.getX(), y, keys.getWidth() - 5.0f, rowH), juce::Justification::centredRight, false);
                }
            }
        }

        juce::Rectangle<float> naturalArea() const
        {
            return { 3.0f, vel.getY() + 32.0f, keysW() - 7.0f, juce::jmin (18.0f, vel.getHeight() - 34.0f) };
        }

        void drawVelocity (juce::Graphics& g, juce::Colour colour) const
        {
            const auto& p = pal();
            g.setColour (p.panelHi.withAlpha (0.55f));
            g.fillRoundedRectangle (vel, 6.0f);
            g.setColour (p.gold);
            g.setFont (sans (9.5f, true));
            g.drawText ("VELOCITY", juce::Rectangle<float> (0.0f, vel.getY() + 4.0f, keysW() - 6.0f, 12.0f), juce::Justification::centredRight, false);
            g.setColour (p.dim);
            g.setFont (sans (9.5f));
            g.drawText ("how hard", juce::Rectangle<float> (0.0f, vel.getY() + 17.0f, keysW() - 6.0f, 12.0f), juce::Justification::centredRight, false);
            {
                // NATURALIZE: a small button under the title
                const auto b = naturalArea();
                const bool over = b.contains (getMouseXYRelative().toFloat()) && isMouseOver();
                g.setColour (over ? p.gold.withAlpha (0.35f) : p.panelHi.withAlpha (0.9f));
                g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
                g.setColour (p.gold.withAlpha (over ? 1.0f : 0.75f));
                g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
                g.setColour (p.text);
                g.setFont (sans (juce::jmin (8.5f, b.getHeight() - 7.0f), true));
                g.drawFittedText ("NATURALIZE", b.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (vel.toNearestInt());
            const double total = page.editor.visibleBars() * 4.0;
            for (auto& e : page.editor.notes())
            {
                if (e.n.start >= total) continue;
                const float x = (float) beatX (e.n.start) + 3.0f;
                if (x < vel.getX() - 4.0f || x > vel.getRight() + 4.0f) continue;
                const float hgt = (vel.getHeight() - 8.0f) * (float) e.n.velocity / 127.0f;
                const float top = vel.getBottom() - 3.0f - hgt;
                g.setColour (e.selected ? (isLightTheme() ? p.text : juce::Colours::white) : colour);
                g.fillRect (x - 1.0f, top, 2.0f, hgt);
                g.fillEllipse (x - 3.5f, top - 3.5f, 7.0f, 7.0f);
            }
        }

        PianoRollPage& page;
        juce::ScrollBar hbar { false }, vbar { true };
        juce::Rectangle<float> notes, keys, ruler, vel;
        double pxPerBeat = 30.0, scrollBeat = 0.0;
        float rowH = 15.0f;
        std::vector<int> rowNotes;
        int topRow = 12;
        bool drumRows = false;
        juce::Image bg;
        float bgScale = 1.0f;
        bool bgValid = false;
        double playhead = -1.0;
        Drag drag = Drag::none;
        juce::Point<float> downPos;
        double boxBeat = 0.0, boxRow = 0.0;                  // where a box started (beats, rows): it stays there as the view scrolls
        juce::Rectangle<float> box;
        double downBeat = 0.0;
        int downPitch = 60, grabbed = -1, velNote = -1, heard = -1;
        bool draggedOut = false;                             // a drum's name: dragged out to the DAW this press
    public:
        std::set<int> lit;                                   // the drum names Shift-clicked (lane notes)
        void toggleLit (int lane)
        {
            if (! drumRows || std::find (rowNotes.begin(), rowNotes.end(), lane) == rowNotes.end()) return;
            if (lit.count (lane) > 0) lit.erase (lane); else lit.insert (lane);
            repaint();
        }
        // what dragging a drum's name takes: every lit drum (top to bottom) when it's lit, else just that one
        std::vector<int> drumsToDrag (int lane) const
        {
            if (lit.count (lane) == 0) return { lane };
            std::vector<int> out;
            for (int n : rowNotes) if (lit.count (n) > 0) out.push_back (n);
            return out;
        }
        juce::Rectangle<float> keysArea() const              { return keys; }
    };

    //==============================================================================
    PianoRollPage::PianoRollPage (SongSavantProcessor& p) : proc (p)
    {
        grid = std::make_unique<Grid> (*this);
        addAndMakeVisible (*grid);
        addChildComponent (copyPanel);
        addChildComponent (typePanel);

        for (auto* b : { &drawBtn, &selectBtn, &eraseBtn, &ghostsBtn, &aloneBtn, &bandBtn }) b->setComponentID ("tab");
        drawBtn.setTooltip ("Click to add a note, drag a note to move it, drag its end to stretch it (double-click or right-click deletes)");
        selectBtn.setTooltip ("Drag a box around notes to select them (or hold Ctrl with DRAW)");
        eraseBtn.setTooltip ("Click or drag over notes to delete them");
        drawBtn.onClick = [this] { tool = Tool::draw; updateButtons(); };
        selectBtn.onClick = [this] { tool = Tool::select; updateButtons(); };
        eraseBtn.onClick = [this] { tool = Tool::erase; updateButtons(); };

        // the building tools, on the right
        for (auto* b : { &stampBtn, &moreBtn, &triadBtn, &seventhBtn, &spreadBtn }) b->setComponentID ("tab");
        stampBtn.setTooltip ("On: each click places a whole chord (the one picked below), as long as the last note you made");
        stampBtn.onClick = [this] { setStamp (tool != Tool::stamp); };
        moreBtn.setTooltip ("The other chords in the song's key, and a few richer ones");
        moreBtn.onClick = [this] { showMoreChords(); };
        triadBtn.setTooltip ("Three notes: root, third, fifth");
        seventhBtn.setTooltip ("Four notes: with the 7th that fits the key");
        spreadBtn.setTooltip ("Spread wide: root, fifth, and the third an octave up");
        triadBtn.onClick = [this] { voicing = Voicing::triad; updateButtons(); };
        seventhBtn.onClick = [this] { voicing = Voicing::seventh; updateButtons(); };
        spreadBtn.onClick = [this] { voicing = Voicing::spread; updateButtons(); };
        strumBtn.setTooltip ("Notes that start together play one after another, like a strummed guitar");
        arpBtn.setTooltip ("Chords broken up into single notes: up, down, or up and back down");
        quantizeBtn.setTooltip ("Line the notes' starts up with the grid (SNAP), all the way or halfway");
        humanizeBtn.setTooltip ("A little looser: tiny changes in timing and how hard the notes play");
        legatoBtn.setTooltip ("Each note (or chord) lasts until the next one starts");
        chopBtn.setTooltip ("Cut long notes into repeated shorter ones");
        flipBtn.setTooltip ("Back to front, or upside down (kept in the key)");
        keyUpBtn.setTooltip ("Up to the next note of the song's key");
        keyDownBtn.setTooltip ("Down to the next note of the song's key");
        ideaBtn.setTooltip ("Song Savant writes another take on this part in the style (undo brings yours back)");
        strumBtn.onClick = [this] { showShapeMenu (1); };
        arpBtn.onClick = [this] { showShapeMenu (2); };
        quantizeBtn.onClick = [this] { showShapeMenu (3); };
        humanizeBtn.onClick = [this] { showShapeMenu (4); };
        legatoBtn.onClick = [this] { shape (5, 1); };
        chopBtn.onClick = [this] { showShapeMenu (6); };
        flipBtn.onClick = [this] { showShapeMenu (7); };
        keyUpBtn.onClick = [this] { shape (8, 1); };
        keyDownBtn.onClick = [this] { shape (9, 1); };
        ideaBtn.onClick = [this] { newIdea(); };
        for (auto* b : { &stampBtn, &moreBtn, &triadBtn, &seventhBtn, &spreadBtn, &strumBtn, &arpBtn, &quantizeBtn, &humanizeBtn,
                         &legatoBtn, &chopBtn, &flipBtn, &keyUpBtn, &keyDownBtn, &ideaBtn })
            addAndMakeVisible (b);
        snapBtn.setTooltip ("What notes line up to as you draw, move and stretch them");
        snapBtn.onClick = [this] { showSnapMenu(); };
        zoomOutBtn.setTooltip ("See more bars (or Ctrl + mouse wheel)");
        zoomInBtn.setTooltip ("Closer in (or Ctrl + mouse wheel)");
        zoomOutBtn.onClick = [this] { grid->zoom (1.0 / 1.4, grid->zoomCentre()); };
        zoomInBtn.onClick = [this] { grid->zoom (1.4, grid->zoomCentre()); };
        ghostsBtn.setTooltip ("Show the other parts faintly behind yours  |  right-click: light up one part (Lead, Strings...)");
        ghostsBtn.onRightClick = [this] { showGhostMenu(); };
        ghostsBtn.onClick = [this] { ghosts = ! ghosts; updateButtons(); grid->repaint(); };
        aloneBtn.setTooltip ("Hear this part on its own");
        bandBtn.setTooltip ("Hear it with the other parts in this section");
        aloneBtn.onClick = [this] { alone = true; proc.setSectionSolo (role); updateButtons(); };
        bandBtn.onClick = [this] { alone = false; proc.setSectionSolo ({}); updateButtons(); };
        playBtn.onClick = [this] { togglePlay(); };
        undoBtn.setTooltip ("Ctrl+Z");
        redoBtn.setTooltip ("Ctrl+Y");
        undoBtn.onClick = [this] { if (recording) stopRecording(); editor.undo(); edited(); };
        redoBtn.onClick = [this] { editor.redo(); edited(); };
        doneBtn.setTooltip ("Back (your changes are kept with the song as you make them)");
        doneBtn.onClick = [this] { if (onDone) onDone(); };
        lengthBtn.setTooltip ("How many bars this section is (every section that plays this pattern)");
        lengthBtn.onClick = [this]
        {
            juce::PopupMenu m;
            const int now = editor.visibleBars();
            for (int b : { 1, 2, 4, 8, 12, 16, 24, 32 }) m.addItem (b, juce::String (b) + (b == 1 ? " bar" : " bars"), true, b == now);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lengthBtn),
                             [safe = juce::Component::SafePointer<PianoRollPage> (this)] (int r) { if (safe != nullptr && r > 0) safe->setLength (r); });
        };
        differentBtn.setTooltip ("Give one of the sections that share this pattern a pattern of its own");
        differentBtn.onClick = [this] { showDifferentMenu(); };
        startBtn.setTooltip ("Start this pattern again: from Song Savant's suggestion, an empty grid, another section or another part");
        startBtn.onClick = [this] { showStartMenu(); };
        dragChip.setTooltip ("Drag this part of this section into your DAW as MIDI  |  right-click: pick which sections to drag");
        dragChip.onRightClick = [this] { showDragMenu(); };

        // a MIDI keyboard: RECORD, STEP INPUT, and the METRONOME (it clicks while it plays, and counts RECORD in)
        recordBtn.setTooltip ("RECORD: play along on your MIDI keyboard while this section loops; what you play is added. "
                              "With METRONOME on, one bar of clicks first. Click again (or Space) to stop.");
        recordBtn.onClick = [this] { toggleRecord(); };
        stepBtn.setComponentID ("tab");
        stepBtn.setTooltip ("STEP INPUT: hold a key (or a chord) on your MIDI keyboard and it goes in at the cursor, as long as "
                            "the snap; the cursor then moves on. Click the grid (or use the left and right arrows) to move the cursor.");
        stepBtn.onClick = [this] { setStepInput (! stepInput); };
        loopBtn.setComponentID ("tab");
        loopBtn.setTooltip ("LOOP: play round part of this section: drag its gold ends on the top row");
        loopBtn.onClick = [this] { setLooping (! looping); };
        metronomeBtn.setComponentID ("tab");
        metronomeBtn.setTooltip ("METRONOME: on, a click on every beat while it plays (and a bar of clicks before RECORD); off, no clicks");
        metronomeBtn.onClick = [this]
        {
            proc.setMetronome (! proc.getMetronome());
            writeFlag ("metronome", proc.getMetronome());
            updateButtons();
        };
        for (auto* b : { &lengthBtn, &differentBtn, &startBtn, &drawBtn, &selectBtn, &eraseBtn, &snapBtn, &zoomOutBtn, &zoomInBtn,
                         &ghostsBtn, &aloneBtn, &bandBtn, &undoBtn, &redoBtn, &doneBtn, &stepBtn, &metronomeBtn, &loopBtn })
            addAndMakeVisible (b);
        addAndMakeVisible (playBtn);
        addAndMakeVisible (recordBtn);
        addAndMakeVisible (dragChip);
        // the keys (Space, Delete, Ctrl+C...) always reach the piano roll, never a button that was just clicked
        for (auto* c : getChildren()) c->setWantsKeyboardFocus (false);
        grid->setWantsKeyboardFocus (true);
        setWantsKeyboardFocus (true);
        updateButtons();
    }

    PianoRollPage::~PianoRollPage()
    {
        stopTimer();
    }

    bool PianoRollPage::isDrums() const
    {
        const auto* p = part();
        return p != nullptr && p->type == PartType::drums;
    }

    //==============================================================================
    // A pattern dropped in: from Groove Grabber (its pads), the DAW, or Song Savant
    bool PianoRollPage::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (auto& f : dragout::othersOnly (files)) if (isMidiFile (juce::File (f))) return part() != nullptr;   // (not our own drag)
        return false;
    }

    void PianoRollPage::filesDropped (const juce::StringArray& files, int x, int y)
    {
        dropHover = false;
        double at = -1.0;
        const auto g = grid->getBounds();
        if (g.contains (x, y)) at = grid->beatAt ((float) (x - g.getX()));
        for (auto& f : dragout::othersOnly (files))
            if (isMidiFile (juce::File (f))) { dropFile (juce::File (f), at); break; }
        repaint();
    }

    bool PianoRollPage::dropFile (const juce::File& file, double atBeat)
    {
        const auto d = readMidiFile (file);
        if (! d.has_value() || part() == nullptr)
        {
            status = "\"" + file.getFileName() + "\" has no notes Song Savant can read.";
            repaint();
            return false;
        }
        auto notes = d->notes;
        if (isDrums())
        {
            // by drum, from the drum map the file says it was made with (or the usual layouts)
            DrumNotes from;
            from.source = d->drumSource;
            notes = drumsToLanes (notes, from);
        }
        if (notes.empty())
        {
            status = "\"" + d->name + "\" has no drums Song Savant knows.";
            repaint();
            return false;
        }
        const double at = atBeat < 0.0 ? 0.0 : atBeat;
        editor.pasteOver (notes, d->bars, at);
        edited();
        if (isDrums())
        {
            // a drum the kit's rows don't show (a Kick 2 from a bigger kit): a row for it too
            const auto rows = drumRowsFor (kit, editor.pattern().notes);
            if (rows != grid->rows())
            {
                grid->setRows (true, rows);
                editor.setRows (grid->rows());
                grid->invalidate();
            }
        }
        const int bar = (int) std::floor (juce::jmax (0.0, at) / 4.0) + 1;
        status = "Dropped \"" + d->name + "\": " + juce::String ((int) notes.size()) + " notes from bar " + juce::String (bar)
                 + (bar - 1 + d->bars > editor.visibleBars() ? " (the bars past the section's end were left out)" : juce::String())
                 + ". Ctrl+Z puts it back.";
        repaint();
        return true;
    }

    void PianoRollPage::paintOverChildren (juce::Graphics& g)
    {
        if (! dropHover) return;
        const auto& p = pal();
        auto r = grid->getBounds().toFloat().reduced (4.0f);
        g.setColour (p.bgTop.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 12.0f);
        juce::Path box, dashed;
        box.addRoundedRectangle (r, 12.0f);
        const float dashes[] = { 10.0f, 7.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (dashed, box, dashes, 2);
        g.setColour (p.gold);
        g.fillPath (dashed);
        g.setFont (serif (24.0f));
        g.drawText ("Drop the pattern on the bar it should start at", r, juce::Justification::centred);
    }

    const ArrangementPart* PianoRollPage::part() const
    {
        for (auto& p : parts) if (p.role == role) return &p;
        return nullptr;
    }

    juce::String PianoRollPage::patternName() const
    {
        const auto& a = proc.song.arrangement;
        return section >= 0 && section < (int) a.sections.size() ? a.sections[(size_t) section].patternFor (role) : juce::String();
    }

    juce::Rectangle<int> PianoRollPage::gridBounds() const   { return grid->getBounds(); }
    juce::Component& PianoRollPage::getGridForTests()        { return *grid; }
    double PianoRollPage::gridScrollBeat() const             { return grid->getScrollBeat(); }
    juce::Point<float> PianoRollPage::gridPointFor (double beat, int note)   { return grid->pointFor (beat, note); }
    juce::Rectangle<float> PianoRollPage::gridNotesArea() const              { return grid->notesArea(); }
    double PianoRollPage::gridBeatAt (float x) const                         { return grid->beatAt (x); }
    std::vector<int> PianoRollPage::getLitDrums() const
    {
        std::vector<int> out;
        for (int n : grid->rows()) if (grid->lit.count (n) > 0) out.push_back (n);
        return out;
    }
    void PianoRollPage::toggleLitDrum (int lane)                             { grid->toggleLit (lane); }
    juce::Point<float> PianoRollPage::gridDrumNamePoint (int lane)
    {
        const auto at = grid->pointFor (0.0, lane);
        return { grid->keysArea().getCentreX(), at.y };
    }
    void PianoRollPage::zoomGridForTests (double factor)     { grid->zoomForTests (factor); }

    juce::Rectangle<float> PianoRollPage::tutorialArea (const juce::String& key) const
    {
        if (key == "panel") return panelArea;
        if (key == "top") return topLine;
        if (key == "title") return titleArea;
        return {};
    }

    void PianoRollPage::refreshData()
    {
        catalog = proc.catalog.catalog();
        auto* pal = proc.song.currentPalette();
        parts = pal != nullptr ? arrangementParts (*pal, catalog.get()) : std::vector<ArrangementPart>();
        if (pal != nullptr) proc.song.updateArrangement (parts);
        plan = proc.song.partsPlan();
        kit = pal != nullptr ? drumNotesFor (*pal, catalog.get()) : generalMidiDrums();
    }

    bool PianoRollPage::open (const juce::String& r, int s)
    {
        refreshData();
        const auto& a = proc.song.arrangement;
        role = r;
        const auto* p = part();
        if (p == nullptr || ! editable (*p) || a.empty()) { role.clear(); section = -1; return false; }
        section = juce::jlimit (0, (int) a.sections.size() - 1, s < 0 ? juce::jmax (0, mainSection (a, role)) : s);
        proc.setSectionSolo (alone ? role : juce::String());
        if (recording) stopRecording();
        {
            SongSavantProcessor::KeyEvent e;
            while (proc.nextKeyEvent (e)) {}             // (keys played before it opened don't count)
        }
        stepChord.clear();
        stepHeld.clear();
        stepCursor = 0.0;
        cue = 0.0;
        dragSections.clear();
        if (looping) setLooping (false);                     // (another section: its own loop when you want one)
        stripMode = 0;
        if (isDrums() && tool == Tool::stamp) tool = Tool::draw;
        status.clear();
        load();
        nameOwnChords();
        buildChordChips();
        buildTabs();
        updateSketch();
        grid->reset (true);
        startTimerHz (15);
        return true;
    }

    void PianoRollPage::load()
    {
        const auto* p = part();
        if (p == nullptr) return;
        const auto& s = proc.song.arrangement.sections[(size_t) section];
        const bool drums = isDrums();
        const auto pattern = proc.song.patternAt (section, *p, kit);
        grid->setRows (drums, drums ? drumRowsFor (kit, pattern.notes) : std::vector<int>());
        editor.setRows (drums ? grid->rows() : std::vector<int>());
        editor.load (pattern, s.bars);
        seenEdits = editor.edits();
        findGhosts();
        // a new note is as long as the part's notes usually are
        std::vector<double> lengths;
        for (auto& e : editor.notes()) lengths.push_back (e.n.length);
        if (! lengths.empty())
        {
            std::nth_element (lengths.begin(), lengths.begin() + (long) lengths.size() / 2, lengths.end());
            editor.lastLength = juce::jlimit (0.25, 8.0, std::round (lengths[lengths.size() / 2] * 4.0) / 4.0);
        }
        else editor.lastLength = p->type == PartType::pad ? 4.0 : p->type == PartType::hook ? 0.5 : 1.0;
        if (drums) editor.lastLength = 0.25;                       // a drum hit: a 16th
        updateDragChip();
        updateButtons();
        repaint();
    }

    void PianoRollPage::edited()
    {
        if (editor.edits() == seenEdits) return;
        if (seenEdits >= 0 && ! status.startsWith ("Dropped")) status.clear();
        seenEdits = editor.edits();
        if (const auto* p = part()) proc.song.storePattern (section, *p, editor.pattern());
        nameOwnChords();
        updateSketch();
        updateButtons();
        updateDragChip();
        grid->repaint();
        repaint (titleArea.getSmallestIntegerContainer());
    }

    void PianoRollPage::updateSketch()
    {
        if (part() == nullptr) return;
        auto mine = playPattern (editor.pattern(), editor.visibleBars(), plan.key);
        if (isDrums()) mine = drumsFromLanes (mine, generalMidiDrums());     // what the sketch's drum sounds follow
        proc.updateSketch (SongSavantProcessor::SketchMode::section,
                           std::make_shared<const SketchSong> (sketchOfSection (plan, proc.song.arrangement, section, parts, &proc.song.patterns, &mine, role)));
    }

    void PianoRollPage::findGhosts()
    {
        ghostNotes.clear();
        ghostColours.clear();
        ghostRoles.clear();
        for (auto& p : parts)
        {
            if (p.role == role || ! melodic (p) || isDrums()) continue;
            const auto c = colourOfRole (parts, p.role);
            for (auto& n : sectionNotes (plan, proc.song.arrangement, section, p, generalMidiDrums(), &proc.song.patterns))
            {
                ghostNotes.push_back (n);
                ghostColours.push_back (c);
                ghostRoles.push_back (p.role);
            }
        }
    }

    int PianoRollPage::ghostNotesOf (const juce::String& r) const
    {
        int n = 0;
        for (auto& x : ghostRoles) if (x == r) ++n;
        return n;
    }

    void PianoRollPage::setGhostFocus (const juce::String& r)
    {
        ghostFocus.clear();
        if (r.isNotEmpty()) { ghostFocus.add (r); ghosts = true; }
        updateButtons();
        grid->repaint();
        repaint (titleArea.getSmallestIntegerContainer());
    }

    void PianoRollPage::toggleGhostFocus (const juce::String& r)
    {
        if (ghostFocus.contains (r)) ghostFocus.removeString (r);
        else { ghostFocus.add (r); ghosts = true; }
        updateButtons();
        grid->repaint();
        repaint (titleArea.getSmallestIntegerContainer());
    }

    void PianoRollPage::naturalizeVelocity()
    {
        editor.naturalize (++naturalTakes * 2654435761u + (juce::uint32) section * 97u);
        edited();
        grid->repaint();
    }

    void PianoRollPage::showGhostMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader ("GHOSTS: THE OTHER PARTS BEHIND YOURS");
        m.addItem (1, "Every part alike", true, ghosts && ghostFocus.isEmpty());
        juce::StringArray roles;
        for (auto& p : parts)
            if (p.role != role && melodic (p) && ! isDrums())
                roles.add (p.role);
        if (! roles.isEmpty())
        {
            m.addSectionHeader ("LIGHT UP (TICK ONE OR MORE)");
            for (int i = 0; i < roles.size(); ++i)
            {
                const int count = ghostNotesOf (roles[i]);
                m.addItem (10 + i, roles[i] + (count == 0 ? "  (nothing here)" : juce::String()), true, ghosts && ghostFocus.contains (roles[i]));
            }
        }
        m.addSeparator();
        m.addItem (2, ghosts ? "Hide the ghosts" : "Show the ghosts");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ghostsBtn),
                         [safe = juce::Component::SafePointer<PianoRollPage> (this), roles] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r == 1) { safe->ghosts = true; safe->setGhostFocus ({}); }
            else if (r == 2) { safe->ghosts = ! safe->ghosts; safe->updateButtons(); safe->grid->repaint(); }
            else if (r - 10 < roles.size())
            {
                // a part ticked (or unticked): the menu again, to tick another
                safe->toggleGhostFocus (roles[r - 10]);
                safe->showGhostMenu();
            }
        });
    }

    void PianoRollPage::preview (int note)
    {
        if (const auto* p = part())
        {
            if (isDrums())
            {
                const auto gm = drumsFromLanes ({ { 0.0, 0.25, note, 100 } }, generalMidiDrums());
                if (! gm.empty()) proc.sketch.preview (gm.front().note, editor.lastVelocity, PartType::drums, Kind::drums);
                return;
            }
            proc.sketch.preview (note, editor.lastVelocity, p->type, p->instrument);
        }
    }

    juce::File PianoRollPage::writeMidi()
    {
        const auto* p = part();
        if (p == nullptr) return {};
        const auto name = p->role + " - " + patternName();
        auto notes = playPattern (editor.pattern(), editor.visibleBars(), plan.key);
        if (isDrums()) notes = drumsFromLanes (notes, kit);
        NamedPart np { p->label + " (" + patternName() + ")", sequenceFromNotes (notes), isDrums() ? drumTag (kit) : juce::String() };
        const auto file = paths::tempDir().getChildFile ("Starter Parts").getChildFile (juce::File::createLegalFileName (
            name + " - " + plan.keyText() + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid"));
        return writeMidiFile (plan, { np }, file, {}, editor.visibleBars()) ? file : juce::File();
    }

    juce::File PianoRollPage::writeDrums (const std::vector<int>& lanes)
    {
        const auto* p = part();
        if (p == nullptr || ! isDrums() || lanes.empty()) return {};
        const std::set<int> only (lanes.begin(), lanes.end());
        const auto what = drumsLabel (kit, lanes);
        const auto ending = " - " + what + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid";
        const auto folder = paths::tempDir().getChildFile ("Starter Parts");
        if (! dragSections.empty())
        {
            // the sections the DRAG tag takes, each in its place in the song
            auto* pal = proc.song.currentPalette();
            if (pal == nullptr) return {};
            const auto& a = proc.song.arrangement;
            std::vector<int> chosen (dragSections.begin(), dragSections.end());
            auto track = arrangePartSections (plan, a, *p, drumNotesFor (*pal, proc.catalog.catalog().get()), &proc.song.patterns, chosen, &only);
            if (track.notes.getNumEvents() == 0) return {};
            track.name = p->label + " - " + what;
            const auto file = folder.getChildFile (juce::File::createLegalFileName (
                p->role + " - " + juce::String ((int) chosen.size()) + (chosen.size() == 1 ? " section" : " sections") + ending));
            return writeArrangement (plan, a, { track }, file) ? file : juce::File();
        }
        auto pattern = editor.pattern();
        pattern.notes.erase (std::remove_if (pattern.notes.begin(), pattern.notes.end(), [&only] (const PatternNote& n) { return only.count (n.note) == 0; }),
                             pattern.notes.end());
        const auto notes = drumsFromLanes (playPattern (pattern, editor.visibleBars(), plan.key), kit);
        if (notes.empty()) return {};
        NamedPart np { p->label + " - " + what + " (" + patternName() + ")", sequenceFromNotes (notes), drumTag (kit) };
        const auto file = folder.getChildFile (juce::File::createLegalFileName (p->role + " - " + patternName() + ending));
        return writeMidiFile (plan, { np }, file, {}, editor.visibleBars()) ? file : juce::File();
    }

    void PianoRollPage::dragDrums (const std::vector<int>& lanes)
    {
        const auto file = writeDrums (lanes);
        const auto what = drumsLabel (kit, lanes);
        if (! file.existsAsFile())
        {
            status = "Nothing to drag: " + what + (lanes.size() == 1 ? " has" : " have") + " no hits "
                   + (dragSections.empty() ? juce::String ("in this pattern") : juce::String ("in the sections the DRAG tag takes"));
            repaint();
            return;
        }
        status = what + ": drop it on a DAW track that has this kit (each drum on its own track: its own mixer channel)";
        repaint();
        if (onDragOutForTests) { dragout::starting (file); onDragOutForTests (file); return; }
        dragFileOut (file, grid.get());
    }

    void PianoRollPage::dragEverySection (bool say)
    {
        dragSections.clear();
        const auto& secs = proc.song.arrangement.sections;
        for (int s = 0; s < (int) secs.size(); ++s) if (secs[(size_t) s].modeFor (role).isNotEmpty()) dragSections.insert (s);
        updateDragChip();
        if (say && isDrums())
        {
            status = "The whole song, one drum at a time: drag a drum's name (on the left) onto its own DAW track. "
                     "Shift-click names to light up several (Snare + Clap) and drag one of them.";
            repaint();
        }
    }

    void PianoRollPage::updateDragChip()
    {
        const auto& a = proc.song.arrangement;
        if (dragSections.empty() || part() == nullptr)
        {
            dragChip.setTitle ((role + " - " + patternName()).toUpperCase());
            dragChip.setFile (writeMidi(), juce::String (editor.visibleBars()) + " bars, " + plan.keyText(), "Nothing to drag yet");
            return;
        }
        juce::StringArray names;
        for (int s : dragSections) if (s >= 0 && s < (int) a.sections.size()) names.add (a.sections[(size_t) s].name);
        dragChip.setTitle ((role + " - " + juce::String (names.size()) + (names.size() == 1 ? " section" : " sections")).toUpperCase());
        dragChip.setFile (writeChosen(), names.joinIntoString (", "), "Nothing to drag yet");
    }

    juce::File PianoRollPage::writeChosen()
    {
        const auto* p = part();
        auto* pal = proc.song.currentPalette();
        const auto& a = proc.song.arrangement;
        if (p == nullptr || pal == nullptr || dragSections.empty()) return {};
        std::vector<int> chosen (dragSections.begin(), dragSections.end());
        const auto drums = drumNotesFor (*pal, proc.catalog.catalog().get());
        const auto track = arrangePartSections (plan, a, *p, drums, &proc.song.patterns, chosen);
        const auto file = paths::tempDir().getChildFile ("Starter Parts").getChildFile (juce::File::createLegalFileName (
            p->role + " - " + juce::String ((int) chosen.size()) + " sections - " + plan.keyText() + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid"));
        return writeArrangement (plan, a, { track }, file) ? file : juce::File();
    }

    void PianoRollPage::showDragMenu()
    {
        // which sections of this part the chip drags: tick them (the menu opens again for the next), then drag the chip
        const auto& a = proc.song.arrangement;
        juce::PopupMenu m;
        m.addSectionHeader ("DRAG WHICH SECTIONS OF THE " + role.toUpperCase());
        m.addItem (1, "Just this one (the " + patternName() + ")", true, dragSections.empty());
        m.addItem (2, "Every section it plays in");
        m.addSeparator();
        int bar = 1;
        for (int s = 0; s < (int) a.sections.size(); ++s)
        {
            const auto& sec = a.sections[(size_t) s];
            const bool plays = sec.modeFor (role).isNotEmpty();
            m.addItem (100 + s, sec.name + "  (bar " + juce::String (bar) + ")" + (plays ? juce::String() : "  (it doesn't play here)"),
                       true, dragSections.count (s) > 0);
            bar += sec.bars;
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dragChip),
                         [safe = juce::Component::SafePointer<PianoRollPage> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            auto& self = *safe;
            if (r == 1) self.dragSections.clear();
            else if (r == 2) self.dragEverySection();
            else
            {
                const int s = r - 100;
                if (self.dragSections.count (s) > 0) self.dragSections.erase (s); else self.dragSections.insert (s);
                self.updateDragChip();
                self.showDragMenu();                     // (tick another)
                return;
            }
            self.updateDragChip();
        });
    }

    void PianoRollPage::buildTabs()
    {
        partTabs.clear();
        sectionTabs.clear();
        for (auto& p : parts)
        {
            if (p.type == PartType::none) continue;
            auto* t = partTabs.add (new PillButton (p.role.toUpperCase() + (proc.song.patterns.hasAny (p.role) ? juce::String (" *") : juce::String()),
                                                    PillButton::Style::subtle));
            t->setComponentID ("tab");
            t->setWantsKeyboardFocus (false);
            t->setToggleState (p.role == role, juce::dontSendNotification);
            if (editable (p))
            {
                const auto r = p.role;
                t->onClick = [this, r] { open (r, section); };
                t->setTooltip (proc.song.patterns.hasAny (p.role) ? "Your own part (*: you changed it somewhere)" : "Edit the " + p.role.toLowerCase());
            }
            else
            {
                t->setEnabled (false);
                t->setTooltip ("Drums come in a later version: for now, change them in Groove Grabber or in your DAW");
            }
            addAndMakeVisible (t);
        }
        const auto& a = proc.song.arrangement;
        // a tab for every section in the song (two verses: VERSE 1 and VERSE 2); the same name shares its notes
        std::map<juce::String, int> count, seen;
        for (auto& sec : a.sections) ++count[sec.name];
        int bar = 1;
        for (int i = 0; i < (int) a.sections.size(); ++i)
        {
            const auto& sec = a.sections[(size_t) i];
            const int nth = ++seen[sec.name];
            const auto pattern = sec.patternFor (role);
            const bool own = pattern != sec.name;
            const bool plays = sec.modeFor (role).isNotEmpty();
            const auto label = sec.name.toUpperCase() + (count[sec.name] > 1 ? " " + juce::String (nth) : juce::String()) + (own ? juce::String (" *") : juce::String());
            auto* t = sectionTabs.add (new PillButton (label, PillButton::Style::subtle));
            t->setComponentID ("tab");
            t->setWantsKeyboardFocus (false);
            t->setToggleState (i == section, juce::dontSendNotification);
            t->setAlpha (plays ? 1.0f : 0.55f);
            juce::StringArray sharing;
            for (int k : sectionsUsing (a, role, pattern)) if (k != i) sharing.add (a.sections[(size_t) k].name + " (bar " + juce::String ([&a, k] { int b = 1; for (int j = 0; j < k; ++j) b += a.sections[(size_t) j].bars; return b; }()) + ")");
            t->setTooltip ((plays ? "Bar " + juce::String (bar) : "The " + role.toLowerCase() + " doesn't play here yet (bar " + juce::String (bar) + "): draw a note to bring it in")
                           + (sharing.isEmpty() ? juce::String()
                                                : "  |  the same notes as " + sharing.joinIntoString (", ") + ": MAKE ONE DIFFERENT changes just this one")
                           + (own ? juce::String ("  |  * its own pattern") : juce::String()));
            t->onClick = [this, i] { open (role, i); };
            addAndMakeVisible (t);
            bar += sec.bars;
        }
        lengthBtn.setButtonText (juce::String (editor.visibleBars()) + (editor.visibleBars() == 1 ? " BAR" : " BARS"));
        differentBtn.setEnabled (sectionsUsing (a, role, patternName()).size() > 1);
        resized();
    }

    void PianoRollPage::updateButtons()
    {
        stampBtn.setToggleState (tool == Tool::stamp, juce::dontSendNotification);
        triadBtn.setToggleState (voicing == Voicing::triad, juce::dontSendNotification);
        seventhBtn.setToggleState (voicing == Voicing::seventh, juce::dontSendNotification);
        spreadBtn.setToggleState (voicing == Voicing::spread, juce::dontSendNotification);
        for (int i = 0; i < chordChips.size(); ++i) chordChips[i]->setToggleState (i == stampIndex, juce::dontSendNotification);
        moreBtn.setToggleState (moreIndex >= 0 && stampIndex == moreIndex, juce::dontSendNotification);
        drawBtn.setToggleState (tool == Tool::draw, juce::dontSendNotification);
        selectBtn.setToggleState (tool == Tool::select, juce::dontSendNotification);
        eraseBtn.setToggleState (tool == Tool::erase, juce::dontSendNotification);
        ghostsBtn.setToggleState (ghosts, juce::dontSendNotification);
        aloneBtn.setToggleState (alone, juce::dontSendNotification);
        bandBtn.setToggleState (! alone, juce::dontSendNotification);
        recordBtn.setToggleState (recording, juce::dontSendNotification);
        stepBtn.setToggleState (stepInput, juce::dontSendNotification);
        metronomeBtn.setToggleState (proc.getMetronome(), juce::dontSendNotification);
        loopBtn.setToggleState (looping, juce::dontSendNotification);
        undoBtn.setEnabled (editor.canUndo());
        redoBtn.setEnabled (editor.canRedo());
        snapBtn.setButtonText ("SNAP: " + snapName (editor.snap));
        const bool playing = proc.sketch.isPlaying();      // (this section, or the whole song started on ARRANGE)
        playBtn.setToggleState (playing, juce::dontSendNotification);
        playBtn.setTooltip (playing ? (proc.isSketchPlaying (SongSavantProcessor::SketchMode::song) ? "Stop the song (Space)" : "Stop (Space)")
                                    : "Hear this section, looped (Space)");
    }

    void PianoRollPage::setLooping (bool on)
    {
        const double total = editor.visibleBars() * 4.0;
        if (on && (loopTo <= loopFrom || loopTo > total + 1.0e-6))
        {
            // round two bars from the playhead's bar
            loopFrom = std::floor (cue / 4.0 + 1.0e-9) * 4.0;
            loopTo = juce::jmin (total, loopFrom + 8.0);
            if (loopTo - loopFrom < 1.0) { loopFrom = 0.0; loopTo = total; }
        }
        looping = on;
        proc.setSectionLoop (looping ? loopFrom : -1.0, loopTo);
        updateButtons();
        grid->repaint();
    }

    void PianoRollPage::setLoopRange (double from, double to)
    {
        const double total = editor.visibleBars() * 4.0;
        loopFrom = juce::jlimit (0.0, juce::jmax (0.0, total - 1.0), from);
        loopTo = juce::jlimit (loopFrom + 1.0, juce::jmax (loopFrom + 1.0, total), to);
        if (looping) proc.setSectionLoop (loopFrom, loopTo);
        grid->repaint();
    }

    double PianoRollPage::sectionStart() const
    {
        double start = 0.0;
        const auto& secs = proc.song.arrangement.sections;
        for (int i = 0; i < section && i < (int) secs.size(); ++i) start += secs[(size_t) i].bars * 4.0;
        return start;
    }

    void PianoRollPage::togglePlay()
    {
        if (recording) { stopRecording(); return; }
        if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::song)) proc.songStop();   // (the song, started on ARRANGE)
        else if (proc.sketch.isPlaying()) proc.stopSketch();
        else
        {
            updateSketch();
            proc.playSection (0.0, looping && (cue < loopFrom || cue >= loopTo) ? loopFrom : cue);   // from the playhead (or the loop)
        }
        updateButtons();
    }

    //==============================================================================
    void PianoRollPage::updateKeyboard()
    {
        const auto* p = part();
        if (p == nullptr) return;
        const auto id = "roll:" + p->role + ":" + juce::String ((int) p->type) + ":" + juce::String ((int) p->instrument) + ":" + kit.source;
        if (proc.keyboardFor == id) return;
        proc.keyboardFor = id;
        proc.setKeyboardPart (p->type, p->instrument, isDrums() ? &kit : nullptr);
    }

    void PianoRollPage::toggleRecord()
    {
        if (recording) { stopRecording(); return; }
        if (part() == nullptr) return;
        updateKeyboard();
        SongSavantProcessor::KeyEvent e;
        while (proc.nextKeyEvent (e)) {}                 // (keys played before RECORD don't count)
        setStepInput (false);
        recHeld.clear();
        editor.beginTake (false);
        recording = true;
        updateSketch();
        proc.playSection (proc.getMetronome() ? 4.0 : 0.0, cue);
        updateButtons();
        repaint();
    }

    void PianoRollPage::stopRecording()
    {
        if (! recording) return;
        // keys still down: up to where it got to
        const double total = editor.visibleBars() * 4.0, now = proc.sketch.getPosition();
        for (auto& [key, h] : recHeld)
        {
            double length = now >= 0.0 ? now - h.start : 0.25;
            if (length <= 0.0) length += total;
            addRecorded (h, isDrums() ? 0.25 : length);
        }
        recHeld.clear();
        editor.endTake();
        recording = false;
        if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::section)) proc.stopSketch();
        status.clear();
        edited();
        updateButtons();
        grid->repaint();
        repaint();
    }

    void PianoRollPage::addRecorded (const Held& h, double length)
    {
        const double total = editor.visibleBars() * 4.0;
        const double start = std::fmod (juce::jmax (0.0, h.start), total);
        PatternNote n;
        n.start = start;
        n.length = juce::jmin (length, total - start);
        n.note = h.pitch;
        n.velocity = h.velocity;
        editor.addTakeNote (n);
        edited();
    }

    void PianoRollPage::setStepInput (bool on)
    {
        if (on && recording) stopRecording();
        stepInput = on;
        stepChord.clear();
        stepHeld.clear();
        stepVelocity = 0;
        if (on) updateKeyboard();
        updateButtons();
        grid->repaint();
        repaint();
    }

    void PianoRollPage::setStepCursor (double beat)
    {
        const double total = editor.visibleBars() * 4.0;
        double b = std::fmod (beat, total);
        if (b < 0.0) b += total;
        stepCursor = juce::jlimit (0.0, total - stepLength(), editor.snapDown (b));
        grid->repaint();
    }

    void PianoRollPage::keyEvent (int note, int velocity, double beat)
    {
        if (part() == nullptr) return;
        const int pitch = isDrums() ? proc.keyboardDrum (note) : note;
        if (pitch < 0) return;
        const double total = editor.visibleBars() * 4.0;
        if (recording)
        {
            if (velocity > 0)
            {
                if (beat <= -999.0) return;                          // (not playing yet)
                if (beat < 0.0) { if (beat < -0.5) return; beat = 0.0; }   // a touch early for the first beat: on it
                recHeld[note] = { beat, velocity, pitch };
                return;
            }
            const auto it = recHeld.find (note);
            if (it == recHeld.end()) return;
            const auto h = it->second;
            recHeld.erase (it);
            double length = beat <= -999.0 ? 0.25 : beat - h.start;
            if (length <= 0.0) length += total;                      // held over the loop's end
            addRecorded (h, isDrums() ? 0.25 : length);
            return;
        }
        if (! stepInput) return;
        if (velocity > 0)
        {
            if (std::find (stepChord.begin(), stepChord.end(), pitch) == stepChord.end()) stepChord.push_back (pitch);
            stepHeld.insert (note);
            stepVelocity = juce::jmax (stepVelocity, velocity);
            return;
        }
        stepHeld.erase (note);
        if (! stepHeld.empty() || stepChord.empty()) return;
        // every key let go: the chord goes in, and the cursor moves on a step
        editor.addStep (stepChord, stepCursor, stepLength(), stepVelocity);
        stepChord.clear();
        stepVelocity = 0;
        stepCursor += stepLength();
        if (stepCursor >= total - 1.0e-6) stepCursor = 0.0;
        edited();
    }

    void PianoRollPage::timerCallback()
    {
        if (! isVisible()) return;
        updateKeyboard();
        SongSavantProcessor::KeyEvent e;
        while (proc.nextKeyEvent (e)) keyEvent (e.note, e.velocity, e.beat);
        if (recording && ! proc.isSketchPlaying (SongSavantProcessor::SketchMode::section)) stopRecording();   // (stopped elsewhere)
        const bool playing = proc.isSketchPlaying (SongSavantProcessor::SketchMode::section);
        const bool song = proc.isSketchPlaying (SongSavantProcessor::SketchMode::song);
        if ((playing || proc.sketch.isPlaying()) != playBtn.getToggleState()) updateButtons();
        if (song)
        {
            // the whole song playing (from ARRANGE): its playhead here while it's in this section
            const double at = proc.songPosition() - sectionStart();
            grid->setPlayhead (at >= 0.0 && at < editor.visibleBars() * 4.0 ? at : -1.0);
        }
        else grid->setPlayhead (playing ? proc.sketch.getPosition() : cue);    // (stopped: where PLAY starts)
    }

    void PianoRollPage::visibilityChanged()
    {
        if (isVisible()) { grabKeyboardFocus(); return; }
        if (recording) stopRecording();
        stepChord.clear();
        stepHeld.clear();
        stopTimer();
        if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::section)) proc.stopSketch();
    }

    void PianoRollPage::themeChanged()
    {
        if (part() != nullptr) findGhosts();       // (the parts' colours change with the theme)
        grid->invalidate();
        repaint();
    }

    //==============================================================================
    //==============================================================================
    // The building tools
    void PianoRollPage::buildChordChips()
    {
        stampChords.clear();
        stampChords.push_back ({ "THIS BAR", std::nullopt });
        if (section >= 0 && section < (int) proc.song.arrangement.sections.size())
            for (auto& c : stepsHere())                  // (the chords mid-bar too, in the order they come)
            {
                bool seen = false;
                for (auto& sc : stampChords) seen = seen || sc.name == c.name;
                if (! seen && stampChords.size() < 7) stampChords.push_back ({ c.name, c });
            }
        stampIndex = 0;
        moreIndex = -1;
        moreBtn.setButtonText ("MORE");
        chordChips.clear();
        for (int i = 0; i < (int) stampChords.size(); ++i)
        {
            auto* b = chordChips.add (new PillButton (stampChords[(size_t) i].name, PillButton::Style::subtle));
            b->setComponentID ("tab");
            b->setWantsKeyboardFocus (false);
            b->setTooltip (i == 0 ? "The song's chord in the bar you click" : "Stamp " + stampChords[(size_t) i].name);
            b->onClick = [this, i] { pickStampChord (i); };
            addAndMakeVisible (b);
        }
        updateButtons();
        resized();
    }

    void PianoRollPage::pickStampChord (int index)
    {
        stampIndex = juce::jlimit (0, (int) stampChords.size() - 1, index);
        setStamp (true);
    }

    void PianoRollPage::setStamp (bool on)
    {
        tool = on ? Tool::stamp : Tool::draw;
        updateButtons();
    }

    void PianoRollPage::showMoreChords()
    {
        const int tonic = plan.tonic();
        const bool minor = plan.minor(), flats = plan.flats();
        std::vector<Chord> found;
        juce::PopupMenu m;
        m.addSectionHeader ("In " + plan.keyText());
        const juce::StringArray numerals = minor ? juce::StringArray { "i", juce::String::fromUTF8 ("ii\xc2\xb0"), "III", "iv", "v", "VI", "VII" }
                                                 : juce::StringArray { "I", "ii", "iii", "IV", "V", "vi", juce::String::fromUTF8 ("vii\xc2\xb0") };   // (the ° as UTF-8: "iiÂ°" otherwise)
        for (auto& n : numerals)
            if (auto c = chordFromRoman (n, tonic, minor, flats))
            {
                found.push_back (*c);
                m.addItem ((int) found.size(), c->name + "   (" + n + ")");
            }
        m.addSectionHeader ("Richer");
        const std::vector<std::pair<int, const char*>> richer = minor
            ? std::vector<std::pair<int, const char*>> { { 0, "m7" }, { 0, "sus2" }, { 5, "m7" }, { 8, "maj7" }, { 10, "7" }, { 7, "7" } }
            : std::vector<std::pair<int, const char*>> { { 0, "sus2" }, { 0, "maj7" }, { 5, "maj7" }, { 7, "7" }, { 7, "sus4" }, { 2, "m7" }, { 9, "m7" } };
        for (auto& [degree, suffix] : richer)
            if (auto c = chordFromName (plan.noteName (tonic + degree) + suffix))
            {
                found.push_back (*c);
                m.addItem ((int) found.size(), c->name);
            }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moreBtn),
                         [safe = juce::Component::SafePointer<PianoRollPage> (this), found] (int r)
        {
            if (safe == nullptr || r <= 0 || r > (int) found.size()) return;
            auto& self = *safe;
            const StampChord pick { found[(size_t) r - 1].name, found[(size_t) r - 1] };
            if (self.moreIndex < 0) { self.stampChords.push_back (pick); self.moreIndex = (int) self.stampChords.size() - 1; }
            else self.stampChords[(size_t) self.moreIndex] = pick;
            self.moreBtn.setButtonText (pick.name);
            self.resized();
            self.pickStampChord (self.moreIndex);
        });
    }

    //==============================================================================
    // Your own chords: click a bar's chord along the top of the grid
    void PianoRollPage::showChordMenu (int beat, juce::Rectangle<int> screenArea)
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        const auto& s = a.sections[(size_t) section];
        const int bar = beat / 4;
        if (bar < 0 || bar >= s.bars) return;
        const auto byBeat = chordsByBeat (plan, s);
        const auto theirs = styleChords (plan, s);
        const auto current = beat < (int) byBeat.size() ? byBeat[(size_t) beat].name : juce::String();
        const bool midBar = beat % 4 != 0, ownMid = midBar && s.beatChords.count (beat) > 0;
        const int tonic = plan.tonic();
        const bool minor = plan.minor(), flats = plan.flats();

        juce::StringArray found;                         // item r: found[r - 1]
        auto add = [&found, &current, ownMid, midBar] (juce::PopupMenu& m, const Chord& c, const juce::String& label)
        {
            found.add (c.name);
            m.addItem (found.size(), label, true, c.name == current && (ownMid || ! midBar));
        };
        juce::PopupMenu m;
        m.addSectionHeader ("BAR " + juce::String (bar + 1) + (midBar ? ", BEAT " + juce::String (beat % 4 + 1) : juce::String())
                            + " OF THE " + s.name.toUpperCase() + (current.isNotEmpty() ? ": " + current : juce::String()));
        if (! isDrums())
        {
            // what picking a chord puts in here
            const bool one = putsOneNote();
            m.addItem (8001, "Put in a chord", true, ! one);
            m.addItem (8002, "Put in one note", true, one);
            m.addSeparator();
        }
        m.addItem (9005, "Type a chord (or a few)...");
        m.addSeparator();
        m.addSectionHeader ("In " + plan.keyText());
        const juce::StringArray numerals = minor ? juce::StringArray { "i", juce::String::fromUTF8 ("ii\xc2\xb0"), "III", "iv", "v", "VI", "VII" }
                                                 : juce::StringArray { "I", "ii", "iii", "IV", "V", "vi", juce::String::fromUTF8 ("vii\xc2\xb0") };   // (the ° as UTF-8: "iiÂ°" otherwise)
        for (auto& n : numerals)
            if (auto c = chordFromRoman (n, tonic, minor, flats)) add (m, *c, c->name + "   (" + n + ")");
        juce::PopupMenu richer, any;
        // richer chords that stay in the key: 7ths, then 9ths and more (the R&B, neo-soul and gospel sound)
        using Degrees = std::vector<std::pair<int, const char*>>;
        const Degrees sevenths = minor ? Degrees { { 0, "m7" }, { 0, "sus2" }, { 5, "m7" }, { 8, "maj7" }, { 3, "maj7" }, { 10, "7" }, { 7, "7" }, { 7, "" }, { 2, "m7b5" } }
                                       : Degrees { { 0, "sus2" }, { 0, "maj7" }, { 5, "maj7" }, { 7, "7" }, { 7, "sus4" }, { 2, "m7" }, { 4, "m7" }, { 9, "m7" }, { 10, "" }, { 5, "m" }, { 11, "m7b5" } };
        const Degrees ninths = minor ? Degrees { { 0, "m9" }, { 0, "m11" }, { 0, "madd9" }, { 5, "m9" }, { 5, "m11" }, { 8, "maj9" }, { 3, "maj9" }, { 10, "9" }, { 10, "13" }, { 10, "9sus4" }, { 7, "7b9" } }
                                     : Degrees { { 0, "maj9" }, { 0, "add9" }, { 0, "6/9" }, { 5, "maj9" }, { 5, "add9" }, { 2, "m9" }, { 2, "m11" }, { 9, "m9" }, { 9, "m11" }, { 7, "9" }, { 7, "13" }, { 7, "9sus4" }, { 4, "7b9" } };
        richer.addSectionHeader ("7ths");
        for (auto& [degree, suffix] : sevenths)
            if (auto c = chordFromName (plan.noteName (tonic + degree) + suffix)) add (richer, *c, c->name);
        richer.addSectionHeader ("9ths, 11ths and 13ths");
        for (auto& [degree, suffix] : ninths)
            if (auto c = chordFromName (plan.noteName (tonic + degree) + suffix)) add (richer, *c, c->name);
        for (int root = 0; root < 12; ++root)
        {
            juce::PopupMenu q;
            const std::vector<std::pair<const char*, std::vector<const char*>>> groups {
                { "Triads",  { "", "m", "5", "sus2", "sus4", "dim", "aug" } },
                { "6ths and 7ths", { "6", "m6", "7", "maj7", "m7", "m7b5", "dim7", "7sus4" } },
                { "9ths",    { "add9", "madd9", "6/9", "9", "maj9", "m9", "7b9", "7#9", "9sus4" } },
                { "11ths and 13ths", { "11", "m11", "13", "m13", "maj13" } } };
            for (auto& [title, suffixes] : groups)
            {
                q.addSectionHeader (title);
                for (auto* suffix : suffixes)
                    if (auto c = chordFromName (plan.noteName (root) + suffix)) add (q, *c, c->name);
            }
            any.addSubMenu (plan.noteName (root), q);
        }
        m.addSubMenu ("Richer (7ths, 9ths...)", richer);
        m.addSubMenu ("Any chord", any);
        m.addSeparator();
        if (midBar)
        {
            const auto barChord = bar * 4 < (int) byBeat.size() ? byBeat[(size_t) bar * 4].name : juce::String();
            m.addItem (9003, "No chord change here" + (barChord.isNotEmpty() ? " (the bar's " + barChord + ")" : juce::String()), ownMid);
        }
        else
        {
            const auto songSavants = bar < (int) theirs.size() ? theirs[(size_t) bar].name : juce::String();
            const auto barNow = bar < (int) sectionChords (plan, s).size() ? sectionChords (plan, s)[(size_t) bar].name : juce::String();
            m.addItem (9001, "Song Savant's chord here" + (songSavants.isNotEmpty() ? " (" + songSavants + ")" : juce::String()),
                       hasOwnChords (a, section) && songSavants != barNow);
        }
        m.addSeparator();
        m.addItem (9004, "Copy these chords to...", sectionNamesInSong (a).size() > 1);
        m.addSeparator();
        m.addSectionHeader ("START OVER");
        m.addItem (9002, "Clear the chords I picked in the " + s.name + " (Song Savant's come back)", hasOwnChords (a, section));
        if (! isDrums())
            m.addItem (9006, "Clear them and this part's notes in the " + s.name, hasOwnChords (a, section) || ! editor.pattern().notes.empty());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (screenArea),
                         [safe = juce::Component::SafePointer<PianoRollPage> (this), found, beat, screenArea] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r == 8001 || r == 8002)
            {
                // chord or note: picked, and the menu again to pick the chord
                safe->setPutsOneNote (r == 8002);
                safe->showChordMenu (beat, screenArea);
            }
            else if (r == 9002) safe->resetChords();
            else if (r == 9005) safe->showTypeChords (beat);
            else if (r == 9006) safe->clearChordsAndNotes();
            else if (r == 9004) safe->showCopyChords();
            else if (r == 9001 || r == 9003) safe->pickChordAt (beat, {});
            else if (r <= found.size()) safe->pickChordAt (beat, found[r - 1]);
        });
    }

    std::pair<int, int> PianoRollPage::visiblePitchesForTests() const   { return grid->visiblePitches(); }

    void PianoRollPage::showCopyChords()
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        auto names = sectionNamesInSong (a);
        names.removeString (a.sections[(size_t) section].name);
        if (names.isEmpty()) return;
        copyPanel.onDone = [this] (const juce::StringArray& picked) { copyChordsTo (picked); };
        copyPanel.setSize (420, 10);
        copyPanel.start ("COPY THE " + a.sections[(size_t) section].name.toUpperCase() + "'S CHORDS TO:", names);
        copyPanel.setTopLeftPosition (juce::jlimit (8, juce::jmax (8, getWidth() - copyPanel.getWidth() - 8), grid->getX() + 120),
                                      grid->getY() + 52);
    }

    void PianoRollPage::copyChordsTo (const juce::StringArray& names)
    {
        auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        for (auto& name : names)
        {
            int target = -1;
            for (size_t i = 0; i < a.sections.size() && target < 0; ++i) if (a.sections[i].name == name) target = (int) i;
            if (target < 0) continue;
            const auto before = chordsByStep (plan, a.sections[(size_t) target]);
            if (! copySectionChords (a, plan, section, name)) continue;
            const auto after = chordsByStep (plan, a.sections[(size_t) target]);
            proc.song.followChords (target, before, after, {}, 1.0 / stepsPerBeat);   // your notes there follow; Song Savant's do by themselves
        }
        status = "The " + a.sections[(size_t) section].name + "'s chords copied to: " + names.joinIntoString (", ");
        chordsChanged();
    }

    void PianoRollPage::setCue (double beat)
    {
        const double total = editor.visibleBars() * 4.0;
        cue = juce::jlimit (0.0, juce::jmax (0.0, total - editor.snap), beat);
        if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::section) && ! recording) proc.playSection (0.0, cue);   // (playing: from there)
        else if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::song)) proc.songMoveTo (sectionStart() + cue);  // (the song: here)
        else grid->setPlayhead (cue);
    }

    void PianoRollPage::pasteHere()
    {
        if (proc.noteClip.empty()) return;
        const double end = editor.pasteAt (proc.noteClip, cue);
        std::vector<PatternNote> pasted;
        for (auto& e : editor.notes()) if (e.selected) pasted.push_back (e.n);
        edited();
        nameChordsFrom (pasted);
        setCue (end);
    }

    void PianoRollPage::nameOwnChords()
    {
        // your chord parts (this one, or the keys and pads under a melody): the strip says the chords they play
        if (proc.song.nameChordsFromParts (section, parts)) chordsChanged();
    }

    void PianoRollPage::nameChordsFrom (const std::vector<PatternNote>& pasted)
    {
        // chords pasted (three or more different notes together, on a beat): the strip says what they are there
        const auto& a = proc.song.arrangement;
        if (isDrums() || section < 0 || section >= (int) a.sections.size()) return;
        std::vector<std::pair<double, std::vector<int>>> groups;
        for (auto& n : pasted)
        {
            bool found = false;
            for (auto& g : groups) if (std::abs (g.first - n.start) < 0.02) { g.second.push_back (n.note); found = true; break; }
            if (! found) groups.push_back ({ n.start, { n.note } });
        }
        bool changed = false;
        for (auto& [start, pitches] : groups)
        {
            const int beat = juce::roundToInt (start);
            if (std::abs (start - beat) > 0.02) continue;
            const auto byBeat = chordsByBeat (plan, proc.song.arrangement.sections[(size_t) section]);
            if (beat < 0 || beat >= (int) byBeat.size()) continue;
            auto same = [] (const Chord& a, const Chord& b)
            {
                auto x = a.pitchClasses(), y = b.pitchClasses();
                std::sort (x.begin(), x.end());
                std::sort (y.begin(), y.end());
                return a.root % 12 == b.root % 12 && x == y;          // (Bb and A#: the same chord, left as it's spelled)
            };
            if (notesOfChord (pitches, byBeat[(size_t) beat])) continue;                   // the chord there, played again
            auto c = chordFromNotes (pitches, plan.key, plan.spelling);
            if (c.has_value()) c = spelledLike (*c, byBeat[(size_t) beat], byBeat);       // Eb, as you typed it, not D#
            if (c.has_value() && ! same (*c, byBeat[(size_t) beat]))
            {
                setBeatChord (proc.song.arrangement, plan, section, beat, c->name);
                changed = true;
            }
        }
        if (changed) chordsChanged();
    }

    bool PianoRollPage::putsOneNote() const
    {
        if (stripMode != 0) return stripMode == 2;
        return ! playsChords (editor.pattern().notes);        // like the part plays already (a chord when it's empty)
    }

    void PianoRollPage::pickChordAt (int beat, const juce::String& chord)    { pickChordsAt ({ { beat, chord } }); }

    void PianoRollPage::pickChordsAt (const std::vector<std::pair<int, juce::String>>& picks)
    {
        std::vector<std::pair<int, juce::String>> steps;
        for (auto& [beat, chord] : picks) steps.push_back ({ beat * stepsPerBeat, chord });
        pickChordsAtSteps (steps);
    }

    void PianoRollPage::pickChordsAtSteps (const std::vector<std::pair<int, juce::String>>& picks)
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size() || picks.empty()) return;
        const bool oneNote = putsOneNote();                   // (decided before anything changes)
        const double span = 1.0 / stepsPerBeat;
        const int perBar = 4 * stepsPerBeat;
        const auto before = stepsHere();
        for (auto& [step, chord] : picks) setStepChord (proc.song.arrangement, plan, section, step, chord);
        const auto after = stepsHere();
        // your other parts' notes follow; Song Savant's follow by themselves
        proc.song.followChords (section, before, after, role, span);
        if (! isDrums())
        {
            if (! proc.song.isMine (section, role)) load();   // Song Savant's part here: as it is for the new chords
            auto notes = editor.pattern().notes;
            const auto was = notes;
            if (proc.song.isMine (section, role))
                for (size_t i = 0; i < before.size() && i < after.size(); ++i)
                    if (before[i].name != after[i].name)
                        notes = followChord (notes, (double) i * span, (double) (i + 1) * span, before[i], after[i], plan.key);
            // a chord picked: it goes in on that beat (or 16th), in the keys you can see (what started there makes way, its
            // length and how hard it played kept)
            for (auto& [step, chord] : picks)
            {
                const auto c = chordFromName (chord);
                if (! c.has_value() || step >= (int) after.size()) continue;
                const double beat = step * span;
                double keepLength = 0.0;
                int velocity = 0;
                for (auto& n : notes)
                    if (std::abs (n.start - beat) < 0.06) { keepLength = juce::jmax (keepLength, n.length); velocity = juce::jmax (velocity, n.velocity); }
                // otherwise as long as the chord lasts (to its bar's end at most), and not over the next note
                int end = step + 1;
                while (end < (int) after.size() && end % perBar != 0 && after[(size_t) end].name == after[(size_t) step].name) ++end;
                double until = end * span;
                for (auto& n : notes) if (n.start > beat + 0.06) until = juce::jmin (until, n.start);
                // the octave you've been using (what's in view); else the middle of what you can see
                const auto [low, high] = grid->visiblePitches();
                auto pitches = chordInRange (*c, voiced (*c), oneNote, low, high);
                if (const int root = rootNear (notes, beat, c->root, low, high); root >= 0)
                {
                    pitches.clear();
                    for (auto i : oneNote ? std::vector<int> { 0 } : voiced (*c)) pitches.push_back (juce::jlimit (0, 127, root + i));
                }
                notes = putChord (notes, beat, keepLength > 0.0 ? keepLength : until - beat, pitches, velocity > 0 ? velocity : 96);
            }
            if (notes != was)
            {
                editor.replaceAll (notes);
                edited();
                const double first = picks.front().first * span;
                for (auto& n : editor.notes()) if (std::abs (n.n.start - first) < 1.0e-6) preview (n.n.note);
            }
        }
        chordsChanged();
    }

    void PianoRollPage::resetChords()
    {
        const auto before = stepsHere();
        clearSectionChords (proc.song.arrangement, section);
        followChords (before);
        chordsChanged();
    }

    void PianoRollPage::clearChordsAndNotes()
    {
        // a clean start: Song Savant's chords back, and this part's notes in this section gone (UNDO brings the notes back)
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        const auto before = stepsHere();
        clearSectionChords (proc.song.arrangement, section);
        proc.song.followChords (section, before, stepsHere(), role, 1.0 / stepsPerBeat);      // (your other parts follow)
        if (! isDrums() && ! editor.pattern().notes.empty())
        {
            editor.replaceAll ({});
            edited();
        }
        status = "A clean start: the " + a.sections[(size_t) section].name + " has Song Savant's chords again, and this part's notes here are gone (UNDO brings them back).";
        chordsChanged();
    }

    void PianoRollPage::showTypeChords (int beat)
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        const auto& s = a.sections[(size_t) section];
        typePanel.onDone = [this, beat] (const juce::String& typed, bool repeat) { return putTypedChords (beat, typed, repeat); };
        typePanel.setSize (juce::jmin (600, getWidth() - 16), 186);
        typePanel.start ("TYPE A CHORD FOR BAR " + juce::String (beat / 4 + 1) + (beat % 4 != 0 ? ", BEAT " + juce::String (beat % 4 + 1) : juce::String())
                             + " OF THE " + s.name.toUpperCase() + " (OR A FEW, ONE BAR EACH)",
                         "REPEAT THEM TO THE END OF THE " + s.name.toUpperCase());
        typePanel.setTopLeftPosition (juce::jlimit (8, juce::jmax (8, getWidth() - typePanel.getWidth() - 8), grid->getX() + 120), grid->getY() + 52);
    }

    juce::String PianoRollPage::putTypedChords (int beat, const juce::String& typed, bool repeat)
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return "No section picked.";
        juce::String notKnown;
        const auto typedChords = chordsWithBeats (typed, notKnown);
        if (notKnown.isNotEmpty())
        {
            if (notKnown.startsWithChar ('(') && notKnown.endsWithChar (')') && typedLength (notKnown.substring (1, notKnown.length() - 1), false) < 0)
                return "Song Savant can't place " + notKnown + ": a chord can last a 16th (1/16) or longer, in 16ths (1/8, 1/4, 3/8, 1/2, dotted 1/4.), "
                       "or beats (1, 2, 1.5), up to 16 beats. Triplets aren't in yet.";
            return "Song Savant doesn't know \"" + notKnown + "\" as a chord. Try a letter, then the kind: Fm9, Bb13, Ebmaj9, C#m7b5, Gsus4, D/F#"
                   " (and how long in brackets after it: Cm9 (1) for a beat, C (1/8) for an 8th note).";
        }
        if (typedChords.empty()) return "Type a chord first, like Fm9.";
        const auto& s = a.sections[(size_t) section];
        const int perBar = 4 * stepsPerBeat, total = s.bars * perBar, from = beat * stepsPerBeat;
        // how long, in words: "1 beat", "an 8th", "1.5 beats"
        auto howLong = [] (int steps)
        {
            if (steps % stepsPerBeat == 0) return juce::String (steps / stepsPerBeat) + (steps == stepsPerBeat ? " beat" : " beats");
            if (steps == 1) return juce::String ("a 16th");
            if (steps == 2) return juce::String ("an 8th");
            if (steps == 3) return juce::String ("a dotted 8th");
            const int rest = steps % stepsPerBeat;
            return juce::String (steps / stepsPerBeat) + (rest == 1 ? ".25" : rest == 2 ? ".5" : ".75") + " beats";
        };
        // each chord from where the one before it ends: a bar each, or as long as it says (1.24.3: Cm9 (1) Dm7b5 (1)
        // Bb7 (2); 1.27.0: note lengths, C (1/8) G (1/4), in 16ths)
        std::vector<std::pair<int, juce::String>> picks;
        juce::StringArray said;
        std::set<int> picked;
        int at = from, placed = 0;
        for (size_t i = 0; at < total && (i < typedChords.size() || repeat); ++i)
        {
            const auto& tc = typedChords[i % typedChords.size()];
            const int length = juce::jmin (tc.steps > 0 ? tc.steps : perBar - at % perBar, total - at);
            picks.push_back ({ at, tc.name });
            picked.insert (at);
            for (int b = (at / perBar + 1) * perBar; b < at + length; b += perBar) { picks.push_back ({ b, tc.name }); picked.insert (b); }   // held over a bar line
            if (i < typedChords.size())
            {
                said.add (length % perBar == 0 && at % perBar == 0 ? tc.name : tc.name + " (" + howLong (length) + ")");
                ++placed;
            }
            at += length;
        }
        const int leftOver = (int) typedChords.size() - placed;
        // what you typed is the whole of those beats: a chord that was halfway through one of them goes
        for (auto& [b, name] : s.beatChords)
            if (const int st = b * stepsPerBeat; st > from && st < at && picked.count (st) == 0) picks.push_back ({ st, {} });
        for (auto& [st, name] : s.stepChords)
            if (st > from && st < at && picked.count (st) == 0) picks.push_back ({ st, {} });
        pickChordsAtSteps (picks);
        status = said.joinIntoString (" ") + " in the " + s.name + " from bar " + juce::String (beat / 4 + 1)
                 + (repeat ? ", repeated to its end" : juce::String())
                 + (leftOver > 0 ? " (" + juce::String (leftOver) + " more than its bars: left out)" : juce::String()) + ".";
        // (1.25.0) no key of yours, and your chords are in another: say so (Groove Grabber gets theirs)
        if (const auto songPlan = proc.song.partsPlan(); ! songPlan.keyGiven && proc.song.ownChordsKey() >= 0)
            if (const auto [chordsKey, spelling] = keyForGrooveGrabber (proc.song); chordsKey != songPlan.key)
                status << " They're in " << keyName (chordsKey, spelling) << "; the song is in " << songPlan.keyText()
                       << " (Song Savant's pick): set Key on the SONG page.";
        repaint();
        return {};
    }

    std::vector<Chord> PianoRollPage::chordsHere() const
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return {};
        return sectionChords (plan, a.sections[(size_t) section]);
    }

    std::vector<Chord> PianoRollPage::stepsHere() const
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return {};
        return chordsByStep (plan, a.sections[(size_t) section]);
    }

    void PianoRollPage::followChords (const std::vector<Chord>& before)
    {
        // your own notes follow the new chords (a chord per 16th, `before` from stepsHere): this part's here (one step
        // for UNDO), and your other parts' in the sections that share these chords. Song Savant's own parts follow them
        // by themselves.
        const auto after = stepsHere();
        const double span = 1.0 / stepsPerBeat;
        proc.song.followChords (section, before, after, role, span);
        if (isDrums()) return;
        if (proc.song.isMine (section, role))
        {
            if (editor.followChords (before, after, plan.key, span)) edited();
        }
        else load();                                      // Song Savant's part: its new notes for the new chords
    }

    void PianoRollPage::chordsChanged()
    {
        // the gold chord notes, the chord chips, the other parts (Song Savant's follow the new chords) and what plays
        stampIndex = 0;
        buildChordChips();
        findGhosts();
        updateSketch();
        resized();
        grid->invalidate();
        repaint();
    }

    std::vector<int> PianoRollPage::voiced (const Chord& c) const
    {
        auto iv = c.intervals;
        if (iv.size() < 3) iv = { 0, 4, 7 };
        std::sort (iv.begin(), iv.end());
        const int third = iv[1], fifth = iv[2];
        // a chord with more than a 7th in its name (a 6th, 9th, 11th, 13th, an added or altered note, a dim7): its own
        // notes, whatever the voicing, or it wouldn't be the chord you picked (Fm9: F Ab C Eb G)
        const bool colour = std::any_of (iv.begin(), iv.end(), [&] (int i) { return i != 0 && i != third && i != fifth && i != 10 && i != 11; });
        if (colour && iv.back() != 12)
        {
            if (iv.size() >= 6) iv.erase (std::find (iv.begin(), iv.end(), fifth));   // 11ths and 13ths: the fifth makes room
            if (voicing == Voicing::spread)
            {
                // the root and fifth low, the rest an octave up
                std::vector<int> v { 0 };
                if (std::find (iv.begin(), iv.end(), 7) != iv.end()) v.push_back (7);
                for (auto i : iv) if (i != 0 && i != 7) v.push_back (i < 12 ? i + 12 : i);
                std::sort (v.begin(), v.end());
                v.erase (std::unique (v.begin(), v.end()), v.end());
                return v;
            }
            return iv;
        }
        switch (voicing)
        {
            case Voicing::triad:
                return { 0, third, fifth };
            case Voicing::seventh:
                if (iv.size() >= 4) return { iv[0], iv[1], iv[2], iv[3] };
                return { 0, third, fifth, inScale (c.root + 11, plan.key) ? 11 : 10 };   // the 7th that's in the key
            case Voicing::spread:
                return { 0, fifth, 12 + third };
        }
        return iv;
    }

    void PianoRollPage::stampAt (double beat, int pitch)
    {
        const auto* p = part();
        if (p == nullptr || stampChords.empty()) return;
        std::optional<Chord> chord = stampChords[(size_t) juce::jlimit (0, (int) stampChords.size() - 1, stampIndex)].chord;
        if (! chord.has_value())           // THIS BAR: the song's chord where you clicked (on that beat, or 16th: 1.27.0)
        {
            const auto chords = stepsHere();
            if (chords.empty()) return;
            chord = chords[(size_t) juce::jlimit (0, (int) chords.size() - 1, (int) std::floor (beat * stepsPerBeat + 1.0e-6))];
        }
        const auto intervals = voiced (*chord);
        editor.stampChord (beat, pitch, chord->root % 12, intervals);
        edited();
        for (auto& e : editor.notes())
            if (e.selected) preview (e.n.note);
    }

    void PianoRollPage::showShapeMenu (int which)
    {
        juce::PopupMenu m;
        PillButton* target = nullptr;
        switch (which)
        {
            case 1: target = &strumBtn;
                m.addItem (1, "Down (the low note first), gentle");
                m.addItem (2, "Down, wider");
                m.addItem (3, "Up (the high note first), gentle");
                m.addItem (4, "Up, wider");
                break;
            case 2: target = &arpBtn;
                m.addItem (1, "Up, in 8ths");
                m.addItem (2, "Up, in 16ths");
                m.addItem (3, "Down, in 16ths");
                m.addItem (4, "Up and back down, in 16ths");
                m.addItem (5, "Up, in 8th triplets");
                break;
            case 3: target = &quantizeBtn;
                m.addItem (1, "Onto the grid (" + snapName (editor.snap > 0.0 ? editor.snap : 0.25).toLowerCase() + ")");
                m.addItem (2, "Halfway (keeps some feel)");
                break;
            case 4: target = &humanizeBtn;
                m.addItem (1, "A little");
                m.addItem (2, "More");
                break;
            case 6: target = &chopBtn;
                m.addItem (1, "Into beats");
                m.addItem (2, "Into 8ths");
                m.addItem (3, isDrums() ? "Into 16ths (a roll)" : "Into 16ths");
                m.addItem (4, "Into 8th triplets");
                if (isDrums()) m.addItem (5, "Into 32nds (a fast roll)");
                break;
            case 7: target = &flipBtn;
                m.addItem (1, "Back to front");
                if (! isDrums()) m.addItem (2, "Upside down (kept in the key)");
                break;
            default: return;
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                         [safe = juce::Component::SafePointer<PianoRollPage> (this), which] (int r) { if (safe != nullptr && r > 0) safe->shape (which, r); });
    }

    void PianoRollPage::shape (int which, int choice)
    {
        const double beatsPerSecond = juce::jmax (40.0, plan.bpm) / 60.0;
        switch (which)
        {
            case 1: editor.strum ((choice == 2 || choice == 4 ? 0.045 : 0.02) * beatsPerSecond, choice >= 3); break;
            case 2:
            {
                const double steps[] = { 0.5, 0.25, 0.25, 0.25, 1.0 / 3.0 };
                const int directions[] = { 1, 1, -1, 0, 1 };
                const int k = juce::jlimit (1, 5, choice) - 1;
                editor.arpeggiate (steps[k], directions[k]);
                break;
            }
            case 3: editor.quantize (editor.snap > 0.0 ? editor.snap : 0.25, choice == 2 ? 0.5 : 1.0); break;
            case 4: editor.humanize ((choice == 2 ? 0.025 : 0.012) * beatsPerSecond, choice == 2 ? 12 : 6, (juce::uint32) (editor.edits() * 31 + 7)); break;
            case 5: editor.legato(); break;
            case 6:
            {
                const double pieces[] = { 1.0, 0.5, 0.25, 1.0 / 3.0, 0.125 };
                editor.chop (pieces[juce::jlimit (1, 5, choice) - 1]);
                break;
            }
            case 7: if (choice == 2) editor.flipPitch (plan.key); else editor.flipTime(); break;
            case 8: editor.moveInKey (1, plan.key); break;
            case 9: editor.moveInKey (-1, plan.key); break;
            default: return;
        }
        edited();
        grid->repaint();
    }

    void PianoRollPage::newIdea()
    {
        const auto* p = part();
        if (p == nullptr) return;
        auto idea = plan;
        idea.seed = plan.seed + (juce::uint32) (++ideas) * 7919u;
        auto fresh = suggestedNotes (idea, proc.song.arrangement.sections[(size_t) section], *p, kit);
        if (isDrums()) fresh = drumsToLanes (fresh, kit);
        editor.replaceAll (fresh);
        edited();
        grid->repaint();
    }

    void PianoRollPage::startFrom (int choice)
    {
        const auto* p = part();
        if (p == nullptr) return;
        const auto& a = proc.song.arrangement;
        const int bars = editor.visibleBars();
        if (choice == 1)
        {
            // Song Savant's suggestion again: it follows NEW IDEA from now on (until you change it)
            auto suggestion = suggestedNotes (plan, a.sections[(size_t) section], *p, kit);
            if (isDrums()) suggestion = drumsToLanes (suggestion, kit);
            editor.replaceAll (suggestion);
            if (a.shape == SongShape::blank)
            {
                edited();                    // a blank song plays only what's yours: the idea becomes yours
                return;
            }
            proc.song.forgetPattern (section, role);
            seenEdits = editor.edits();
            updateSketch();
            updateButtons();
            updateDragChip();
            grid->repaint();
            repaint();
            return;
        }
        if (choice == 2) editor.clear();
        else if (choice >= 200)
        {
            const int k = choice - 200;
            if (k < 0 || k >= (int) parts.size()) return;
            auto notes = sectionNotes (plan, a, section, parts[(size_t) k], kit, &proc.song.patterns);
            if (notes.empty()) notes = playPattern (proc.song.patternAt (section, parts[(size_t) k], kit), bars, plan.key);
            editor.replaceAll (notes);
        }
        else if (choice >= 100)
        {
            const auto names = patternNames (a, role);
            const auto name = names[choice - 100];
            const auto uses = sectionsUsing (a, role, name);
            if (uses.empty()) return;
            editor.replaceAll (playPattern (proc.song.patternAt (uses.front(), *p, kit), bars, plan.key));
        }
        edited();
    }

    void PianoRollPage::makeDifferent (int s)
    {
        const auto* p = part();
        if (p == nullptr) return;
        proc.song.makeDifferent (s, *p, kit);
        open (role, s);
    }

    void PianoRollPage::setLength (int bars)
    {
        const auto* p = part();
        if (p == nullptr) return;
        const bool mine = proc.song.isMine (section, role);
        setPatternBars (proc.song.arrangement, role, patternName(), bars);
        if (mine)
        {
            editor.setVisibleBars (bars);
            proc.song.storePattern (section, *p, editor.pattern());
            seenEdits = editor.edits();
        }
        else load();
        findGhosts();
        updateSketch();
        buildTabs();
        updateDragChip();
        grid->reset (true);
    }

    void PianoRollPage::showSnapMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < (int) std::size (snapChoices); ++i)
            m.addItem (i + 1, snapChoices[i].name, true, std::abs (snapChoices[i].beats - editor.snap) < 1.0e-6);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&snapBtn), [safe = juce::Component::SafePointer<PianoRollPage> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            safe->editor.snap = snapChoices[r - 1].beats;
            safe->updateButtons();
            safe->grid->invalidate();
        });
    }

    void PianoRollPage::showStartMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, proc.song.arrangement.shape == SongShape::blank ? "Song Savant's idea for this part" : "Song Savant's suggestion", true);
        m.addItem (2, "An empty grid (make your own)", true);
        const auto& a = proc.song.arrangement;
        const auto names = patternNames (a, role);
        juce::PopupMenu sections;
        for (int i = 0; i < names.size(); ++i)
            if (names[i] != patternName()) sections.addItem (100 + i, "The " + role.toLowerCase() + " of the " + names[i]);
        if (sections.getNumItems() > 0) m.addSubMenu ("A copy of another section", sections);
        juce::PopupMenu others;
        for (int k = 0; k < (int) parts.size(); ++k)
            if (parts[(size_t) k].role != role && melodic (parts[(size_t) k]) && ! isDrums())
                others.addItem (200 + k, "The " + parts[(size_t) k].role.toLowerCase() + "'s notes here");
        if (others.getNumItems() > 0) m.addSubMenu ("A copy of another part", others);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&startBtn), [safe = juce::Component::SafePointer<PianoRollPage> (this)] (int r)
        {
            if (safe != nullptr && r > 0) safe->startFrom (r);
        });
    }

    void PianoRollPage::showDifferentMenu()
    {
        const auto& a = proc.song.arrangement;
        const auto uses = sectionsUsing (a, role, patternName());
        if (uses.size() < 2) return;
        juce::PopupMenu m;
        m.addSectionHeader ("Which " + patternName() + " gets its own " + role.toLowerCase() + "?");
        for (int i : uses)
        {
            int bar = 1;
            for (int k = 0; k < i; ++k) bar += a.sections[(size_t) k].bars;
            m.addItem (i + 1, "The " + a.sections[(size_t) i].name + " at bar " + juce::String (bar));
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&differentBtn), [safe = juce::Component::SafePointer<PianoRollPage> (this)] (int r)
        {
            if (safe != nullptr && r > 0) safe->makeDifferent (r - 1);
        });
    }

    bool PianoRollPage::keyPressed (const juce::KeyPress& key)
    {
        using KP = juce::KeyPress;
        const auto cmd = juce::ModifierKeys::commandModifier;
        auto& ed = editor;
        if (stepInput && (key == KP::leftKey || key == KP::rightKey))
        {
            setStepCursor (stepCursor + (key == KP::rightKey ? stepLength() : -stepLength()));   // a rest, or a step back
            return true;
        }
        if (stepInput && key == KP::homeKey) { setStepCursor (0.0); return true; }
        if (key == KP::deleteKey || key == KP::backspaceKey) { ed.eraseSelected(); edited(); return true; }
        if (key == KP ('a', cmd, 0)) { ed.selectAll(); grid->repaint(); return true; }
        if (key == KP ('c', cmd, 0)) { proc.noteClip = ed.copySelected(); return true; }
        if (key == KP ('x', cmd, 0)) { proc.noteClip = ed.copySelected(); ed.eraseSelected(); edited(); return true; }
        if (key == KP ('v', cmd, 0)) { pasteHere(); return true; }
        if (key == KP ('d', cmd, 0)) { ed.duplicateSelected(); edited(); return true; }
        if (key == KP ('z', cmd, 0)) { ed.undo(); edited(); return true; }
        if (key == KP ('y', cmd, 0) || key == KP ('z', cmd | juce::ModifierKeys::shiftModifier, 0)) { ed.redo(); edited(); return true; }
        if (key == KP::upKey || key == KP::downKey)
        {
            const int by = (key.getKeyCode() == KP::upKey ? 1 : -1) * (key.getModifiers().isShiftDown() ? 12 : 1);
            ed.transposeSelected (by);
            for (auto& e : ed.notes()) if (e.selected) { preview (e.n.note); break; }
            edited();
            return true;
        }
        if (key == KP::spaceKey) { togglePlay(); return true; }
        if (key == KP::escapeKey)
        {
            if (ed.numSelected() > 0) { ed.selectNone(); grid->repaint(); }
            else if (onDone) onDone();
            return true;
        }
        return false;
    }

    //==============================================================================
    void PianoRollPage::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        const auto* pt = part();
        if (pt == nullptr) return;
        g.setColour (p.gold);
        g.setFont (sans (12.0f, true));
        auto top = topLine;
        g.drawText ("PART", top.removeFromLeft (52.0f), juce::Justification::centredLeft, false);
        auto second = topLine.translated (0.0f, 44.0f);
        g.drawText ("SECTION", second.removeFromLeft (70.0f), juce::Justification::centredLeft, false);

        // what's open, and whether it's yours
        auto t = titleArea;
        const auto& a = proc.song.arrangement;
        juce::StringArray where;
        for (int i : sectionsUsing (a, role, patternName()))
        {
            int bar = 1;
            for (int k = 0; k < i; ++k) bar += a.sections[(size_t) k].bars;
            where.add (juce::String (bar) + "-" + juce::String (bar + a.sections[(size_t) i].bars - 1));
        }
        g.setColour (p.text);
        g.setFont (serif (19.0f));
        const auto title = pt->label + " in the " + patternName();
        const float tw = juce::GlyphArrangement::getStringWidth (serif (19.0f), title) + 14.0f;
        g.drawText (title, t.removeFromLeft (juce::jmin (tw, t.getWidth() * 0.55f)), juce::Justification::centredLeft, true);
        g.setColour (p.muted);
        g.setFont (sans (12.5f));
        const bool mine = proc.song.isMine (section, role);
        g.drawText ("bars " + where.joinIntoString (", ") + "  |  " + plan.keyText() + "  |  " + juce::String (juce::roundToInt (plan.bpm)) + " BPM  |  "
                        + (mine ? juce::String ("your pattern") : juce::String ("Song Savant's suggestion: change anything to make it yours"))
                        + (ghosts && ! ghostFocus.isEmpty() ? "  |  ghosts: " + ghostFocus.joinIntoString (", ") + " lit up" : juce::String()),
                    t, juce::Justification::centredLeft, true);

        // the building tools
        drawPanel (g, panelArea, 14.0f);
        g.setColour (p.gold);
        g.setFont (sans (11.5f, true));
        if (! stampLabel.isEmpty()) g.drawText ("CHORD STAMP", stampLabel, juce::Justification::centredLeft, false);
        g.drawText ("SHAPE THE NOTES", shapeLabel.withTrimmedBottom (14.0f), juce::Justification::centredLeft, false);
        g.drawText ("IDEAS", ideaLabel, juce::Justification::centredLeft, false);
        g.setColour (p.dim);
        g.setFont (sans (10.5f));
        g.drawText ("the selected notes (or all of them)", shapeLabel.withTrimmedTop (16.0f), juce::Justification::centredLeft, true);

        if (recording || stepInput)
        {
            // the MIDI keyboard's modes: what to do, in place of the usual hints
            g.setColour (recording ? p.bad : p.blue.brighter (0.5f));
            g.setFont (sans (12.5f, true));
            g.drawText (recording ? juce::String ("RECORDING: play along on your MIDI keyboard; what you play goes in where you play it  |  "
                                                  "RECORD or Space: stop  |  UNDO takes the whole take back")
                                  : juce::String ("STEP INPUT: hold a key or a chord on your MIDI keyboard: it goes in at the blue cursor, as long as the snap  |  "
                                                  "click the grid or the arrow keys: move the cursor (a rest)  |  Home: back to the start"),
                        hintArea, juce::Justification::centredLeft, true);
            return;
        }
        if (status.isNotEmpty())
        {
            g.setColour (p.good);
            g.setFont (sans (12.5f, true));
            g.drawText (status, hintArea, juce::Justification::centredLeft, true);
            return;
        }
        g.setColour (p.dim);
        g.setFont (sans (12.0f));
        if (isDrums())
        {
            g.drawText ("A drum's name: click to hear it, drag it into your DAW for just its hits (Shift-click names: several)  |  click: add a hit  |  "
                        "right-click: select (drag: a box)  |  drag: move (Ctrl: a copy)  |  double-click: delete  |  Ctrl+Z: undo  |  Space: play",
                        hintArea, juce::Justification::centredLeft, true);
            return;
        }
        g.drawText ("Top row: the playhead  |  a beat under it: a chord  |  click: add a note  |  right-click: select (drag: a box)  |  drag: move (Ctrl: a copy)  |  drag an end: longer / shorter  |  "
                    "double-click: delete  |  Ctrl+C / V / D  |  Ctrl+Z: undo  |  Space: play",
                    hintArea, juce::Justification::centredLeft, true);
    }

    void PianoRollPage::resized()
    {
        auto r = getLocalBounds().toFloat().reduced (24.0f, 0.0f).withTrimmedBottom (10.0f);
        // the parts, then DONE
        auto row1 = r.removeFromTop (44.0f);
        topLine = row1.withSizeKeepingCentre (row1.getWidth(), 36.0f);
        doneBtn.setBounds (row1.removeFromRight (110.0f).withSizeKeepingCentre (110.0f, 36.0f).toNearestInt());
        row1.removeFromRight (10.0f);
        dragChip.setBounds (row1.removeFromRight (250.0f).toNearestInt());
        row1.removeFromRight (10.0f);
        row1 = row1.withSizeKeepingCentre (row1.getWidth(), 36.0f);
        row1.removeFromLeft (52.0f);
        for (auto* t : partTabs)
        {
            const float w = juce::GlyphArrangement::getStringWidth (sans (13.0f, true), t->getButtonText()) + 30.0f;
            t->setBounds (row1.removeFromLeft (w).toNearestInt());
            row1.removeFromLeft (6.0f);
        }
        r.removeFromTop (4.0f);
        // the sections, then the length, a section of its own, start again
        auto row2 = r.removeFromTop (36.0f);
        startBtn.setBounds (row2.removeFromRight (130.0f).toNearestInt());
        row2.removeFromRight (8.0f);
        differentBtn.setBounds (row2.removeFromRight (190.0f).toNearestInt());
        row2.removeFromRight (8.0f);
        lengthBtn.setBounds (row2.removeFromRight (100.0f).toNearestInt());
        row2.removeFromRight (12.0f);
        row2.removeFromLeft (70.0f);
        {
            // every section's tab: smaller when there are many, so they all fit
            float need = 0.0f;
            for (auto* t : sectionTabs) need += juce::GlyphArrangement::getStringWidth (sans (13.0f, true), t->getButtonText()) + 30.0f + 6.0f;
            const float k = need > 0.0f ? juce::jlimit (0.55f, 1.0f, row2.getWidth() / need) : 1.0f;
            for (auto* t : sectionTabs)
            {
                t->textHeight = k < 1.0f ? 13.0f * k : 0.0f;
                const float w = (juce::GlyphArrangement::getStringWidth (sans (13.0f, true), t->getButtonText()) + 30.0f) * k;
                if (w > row2.getWidth()) { t->setBounds ({}); continue; }
                t->setBounds (row2.removeFromLeft (w).toNearestInt());
                row2.removeFromLeft (6.0f * k);
            }
        }
        r.removeFromTop (8.0f);
        // the tools; play, alone / with the band, undo, redo; the drag chip
        auto row3 = r.removeFromTop (46.0f);
        // a narrow window: everything on this row a little smaller
        const float need = 3 * 88.0f + 8.0f + 136.0f + 86.0f + 102.0f + 44.0f + 6.0f + 84.0f + 140.0f + 12.0f + 84.0f + 84.0f + 24.0f
                           + 44.0f + 4.0f + 112.0f + 4.0f + 116.0f + 4.0f + 70.0f + 10.0f;
        const float k = juce::jlimit (0.7f, 1.0f, row3.getWidth() / need);
        auto place = [&row3, k] (juce::Component& c, float w, bool fromRight, float h = 34.0f)
        {
            auto area = fromRight ? row3.removeFromRight (w * k) : row3.removeFromLeft (w * k);
            c.setBounds (area.withSizeKeepingCentre (w * k, h).toNearestInt());
        };
        place (redoBtn, 78.0f, true);
        row3.removeFromRight (6.0f);
        place (undoBtn, 78.0f, true);
        row3.removeFromRight (12.0f * k);
        place (bandBtn, 140.0f, true);
        place (aloneBtn, 84.0f, true);
        row3.removeFromRight (10.0f * k);
        place (metronomeBtn, 116.0f, true);
        row3.removeFromRight (4.0f);
        place (loopBtn, 70.0f, true);
        row3.removeFromRight (4.0f);
        place (stepBtn, 112.0f, true);
        row3.removeFromRight (6.0f);
        place (playBtn, 44.0f, true, 44.0f);
        row3.removeFromRight (4.0f);
        place (recordBtn, 44.0f, true, 44.0f);
        for (auto* b : { &drawBtn, &selectBtn, &eraseBtn })
        {
            place (*b, 84.0f, false);
            row3.removeFromLeft (4.0f);
        }
        row3.removeFromLeft (8.0f * k);
        place (snapBtn, 130.0f, false);
        row3.removeFromLeft (6.0f * k);
        place (zoomOutBtn, 40.0f, false);
        place (zoomInBtn, 40.0f, false);
        row3.removeFromLeft (6.0f * k);
        place (ghostsBtn, 96.0f, false);
        r.removeFromTop (4.0f);
        titleArea = r.removeFromTop (30.0f);
        hintArea = r.removeFromBottom (20.0f);
        r.removeFromBottom (4.0f);
        layoutPanel (r.removeFromRight (226.0f));
        r.removeFromRight (10.0f);
        grid->setBounds (r.toNearestInt());
    }

    void PianoRollPage::layoutPanel (juce::Rectangle<float> area)
    {
        panelArea = area;
        auto in = area.reduced (12.0f, 10.0f);
        auto row = [&in] (float h) { auto r = in.removeFromTop (h); in.removeFromTop (5.0f); return r; };
        // the drums: no chords, no strums, no keys; quantize, humanize, chop (rolls), flip and new ideas
        const bool drums = isDrums();
        for (auto* c : std::initializer_list<juce::Component*> { &stampBtn, &moreBtn, &triadBtn, &seventhBtn, &spreadBtn, &strumBtn, &arpBtn,
                                                                 &legatoBtn, &keyUpBtn, &keyDownBtn })
            c->setVisible (! drums);
        for (auto* c : chordChips) c->setVisible (! drums);
        if (drums)
        {
            stampLabel = {};
            shapeLabel = row (30.0f);
            const float half = (in.getWidth() - 6.0f) / 2.0f;
            for (auto pair : { std::pair<PillButton*, PillButton*> { &quantizeBtn, &humanizeBtn }, { &chopBtn, &flipBtn } })
            {
                auto r = row (28.0f);
                pair.first->setBounds (r.removeFromLeft (half).toNearestInt());
                r.removeFromLeft (6.0f);
                pair.second->setBounds (r.toNearestInt());
            }
            in.removeFromTop (8.0f);
            ideaLabel = row (16.0f);
            ideaBtn.setBounds (row (30.0f).toNearestInt());
            return;
        }
        stampLabel = row (16.0f);
        stampBtn.setBounds (row (28.0f).toNearestInt());
        // the chord chips, as many to a row as fit, then MORE
        auto line = row (26.0f);
        auto place = [&] (juce::Component& c, const juce::String& text)
        {
            const float w = juce::jmax (40.0f, juce::GlyphArrangement::getStringWidth (sans (12.0f, true), text) + 22.0f);
            if (w > line.getWidth()) line = row (26.0f);
            c.setBounds (line.removeFromLeft (w).toNearestInt());
            line.removeFromLeft (4.0f);
        };
        for (auto* c : chordChips) place (*c, c->getButtonText());
        place (moreBtn, moreBtn.getButtonText());
        auto voices = row (26.0f);
        const float vw = (voices.getWidth() - 8.0f) / 3.0f;
        for (auto* b : { &triadBtn, &seventhBtn, &spreadBtn }) { b->setBounds (voices.removeFromLeft (vw).toNearestInt()); voices.removeFromLeft (4.0f); }
        in.removeFromTop (8.0f);
        shapeLabel = row (30.0f);
        const float half = (in.getWidth() - 6.0f) / 2.0f;
        for (auto pair : { std::pair<PillButton*, PillButton*> { &strumBtn, &arpBtn }, { &quantizeBtn, &humanizeBtn }, { &legatoBtn, &chopBtn },
                           { &flipBtn, nullptr }, { &keyUpBtn, &keyDownBtn } })
        {
            auto r = row (28.0f);
            if (pair.second == nullptr) { pair.first->setBounds (r.toNearestInt()); continue; }
            pair.first->setBounds (r.removeFromLeft (half).toNearestInt());
            r.removeFromLeft (6.0f);
            pair.second->setBounds (r.toNearestInt());
        }
        in.removeFromTop (8.0f);
        ideaLabel = row (16.0f);
        ideaBtn.setBounds (row (30.0f).toNearestInt());
    }
}
