// Song Savant - the Arrange page: the arrangement map. Sections across (intro, verse, chorus...), the palette's parts
// down; a box for each part in each section. Click a box to switch a part on or off (the drums step through light,
// groove, build and full); click a section's name to change its length, copy, move or delete it; drag a section's name
// left or right to move it; right-click anywhere in a section to add one before or after it. UNDO / REDO (Ctrl+Z / Y)
// take back any change to the map. Hear it with the
// transport (to the start, rewind, play / stop, pause, fast forward, to the end) or click the bar ruler to move the
// playhead. Drag the whole song into the DAW: one track per part, a marker per section.
#pragma once

#include "Widgets.h"
#include <set>
#include "core/Arrangement.h"

class SongSavantProcessor;

namespace ss::ui
{
    class ArrangementGrid : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
    {
    public:
        void show (const Arrangement*, const std::vector<ArrangementPart>*, const PartsPlan*, const PatternBook* = nullptr);
        void setPlayhead (double beats, bool playing);   // where the playhead is (-1: none), and whether it's moving
        double beatsAt (float x) const;          // the bar line nearest x on the ruler, in beats
        float xAt (double beats) const;          // where a point in the song is across the map (-1: nowhere)
        int layout (int width, int height);     // returns the width it needs (more than given: it scrolls)
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override   { hoverSection = hoverPart = -1; hoverHeader = hoverRuler = hoverAdd = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        static bool editable (const ArrangementPart&);
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        std::function<void (int section, int part)> onCell;
        std::function<void (int section, int part)> onCellRevert;  // a double-click: the first click's change taken back
        // a section's menu (click its name, or right-click anywhere in it); section = the number of sections: past the end
        std::function<void (int section, juce::Rectangle<int> screenArea)> onSection;
        std::function<void (int section, int gap)> onMoveSection;  // a section's name dragged to another place (gap 0..n)
        std::function<void (double beats)> onSeek;                 // the ruler was clicked (or dragged)
        // M and S on each track; LOOP's region on the ruler (its ends dragged)
        void setMix (const juce::StringArray* muted, const juce::StringArray* soloed)   { mutedParts = muted; soloedParts = soloed; repaint(); }
        void setLoop (bool on, double from, double to)            { loopOn = on; loopA = from; loopB = to; repaint(); }
        std::function<void (int part)> onMute, onSolo;
        // the right button highlights boxes (a click, a drag along them, or a part's name: all its sections); a
        // highlighted box dragged out takes every highlighted box with it (into the DAW, or onto the map: copies)
        std::set<std::pair<int, int>> picked;                      // (section, part)
        std::function<void (int section, int part)> onDragPicked;  // (the highlighted box that was held)
        void pickPart (int part);                                  // all the sections the part plays in (again: none)
        void clearPicked()                                         { if (! picked.empty()) { picked.clear(); repaint(); } }
        std::function<void (double from, double to)> onLoopChange;
        juce::Rectangle<float> muteArea (int part) const;
        juce::Rectangle<float> soloArea (int part) const;
        bool partHeard (int part) const;                           // not muted, and soloed when any part is
        std::function<void (int section, int part)> onEditCell;    // a box double-clicked: the piano roll
        std::function<void (int section, int part)> onDragCell;    // a box dragged out: that part in that section, as MIDI
        std::function<void (int part)> onDragPart;                 // a part's name dragged out: the whole part
        std::function<void (int section, int part, const juce::File&)> onDropFile;   // a MIDI pattern dropped on a box (section -1: on a name)
        juce::File boxOut;                                         // a box dragged out: dropped back on another box, a copy there
                                                                   // (Song Savant's other drags out don't drop back in: dragFileOut)
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void fileDragMove (const juce::StringArray&, int x, int y) override;
        void fileDragExit (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int x, int y) override;

        // the bar ruler along the top (click to move the playhead), then the sections' names, then a row per part
        static constexpr float labelW = 190.0f, rulerH = 20.0f, headerH = 90.0f;

        // (the tests: a section being dragged, shown landing at `gap`; -1 for none)
        void showMove (int section, int gap, float x = -1.0f);
        int gapAt (float x) const;                                 // the place between sections nearest x
        juce::Rectangle<float> addArea() const;                    // + ADD SECTION, after the last section
        juce::Rectangle<float> addPartArea() const;                // + ADD PART, over the parts' names
        std::function<void (juce::Rectangle<int> screenArea)> onAddPart;
        std::function<void (int part, juce::Rectangle<int> screenArea)> onPartMenu;   // a part's name right-clicked
        static constexpr float addW = 124.0f;

        // SHOW ME (COACH MY SONG): a gold frame round a section for a few seconds
        void highlight (int section);
        int getHighlighted() const                                 { return highlighted; }
        float sectionX (int section) const;                        // where a section starts across the map (-1: none)
        void paintOverChildren (juce::Graphics&) override;
        float stickX() const;                                      // how far the map has scrolled: the names stay there
        void drawLabels (juce::Graphics&);
        juce::Rectangle<float> tutorialArea (const juce::String& key) const;   // (the video tutorial: header:N, cell:S:P, add)

    private:
        juce::Rectangle<float> cellArea (int section, int part) const;
        juce::Rectangle<float> headerArea (int section) const;
        void hitTestAt (juce::Point<float>, int& section, int& part, bool& header) const;

        const Arrangement* arr = nullptr;
        const std::vector<ArrangementPart>* parts = nullptr;
        const PartsPlan* plan = nullptr;
        const PatternBook* book = nullptr;
        std::vector<float> columnX, columnW;
        int pressSection = -1, pressPart = -1, dropSection = -2, dropPart = -1;
        bool pressLabel = false, draggedOut = false, pressHeader = false, menuShown = false;
        int movingSection = -1, moveGap = -1;                      // a section's name being dragged, and where it lands
        float moveX = 0.0f;
        float rowH = 34.0f;
        double playhead = -1.0;
        bool playheadMoving = false, onRuler = false;
        int hoverSection = -1, hoverPart = -1;
        bool hoverHeader = false, hoverRuler = false, hoverAdd = false, hoverAddPart = false;
        int highlighted = -1, highlights = 0;
        const juce::StringArray* mutedParts = nullptr;
        const juce::StringArray* soloedParts = nullptr;
        bool loopOn = false;
        double loopA = 0.0, loopB = 0.0;
        int loopDrag = 0;                                          // 1: its start, 2: its end
        bool rightPicking = false, pickValue = true;               // a right-drag highlighting (or un-highlighting) boxes
    };

    // "How many bars?": a section's length typed in (its menu's "Type the number of bars..."). Enter keeps it, Escape
    // doesn't; clicking away keeps it too.
    class BarsPrompt : public juce::Component
    {
    public:
        BarsPrompt();
        std::function<void (int bars)> onDone;          // what was typed (1..64)
        void start (const juce::String& sectionName, int bars);
        bool isOpen() const                              { return open; }
        void finish (bool keep);
        juce::TextEditor box;
        void paint (juce::Graphics&) override;
        void resized() override;
    private:
        juce::String title;
        bool open = false;
    };

    class ArrangePage : public juce::Component, private juce::Timer
    {
    public:
        explicit ArrangePage (SongSavantProcessor&);
        ~ArrangePage() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void visibilityChanged() override                   { if (isVisible()) refresh(); }
        void themeChanged()                                 { refresh(); }

        void refresh();                                      // the map for the song's current palette (also the tests)
        juce::File writeWholeSong();                         // the MIDI file to drag (also the tests)
        void togglePlay();                                   // PLAY / STOP (also the tests)
        void setShape (SongShape);                           // the shape box (also the tests): a blank song keeps its own map
        std::function<void (const juce::String& role, int section)> onEditPattern;   // a box double-clicked
        // the drums' menu, "Each drum on its own DAW track": the drum roll, its names dragging the whole song (1.26.0)
        std::function<void (const juce::String& role)> onDrumsOneByOne;
        std::function<void (const juce::String& role, int section, const juce::File&)> onDropPattern;   // a MIDI pattern dropped on a box
        juce::File writeBit (int section, int part);         // one box (section >= 0) or a whole part, as MIDI (also the tests)
        juce::File writePicked();                            // the highlighted boxes: a track per part, each in its place
        juce::String positionText() const;                   // "Bar 17 of 72  |  Verse  |  0:34 / 2:02" (also the tests)
        const Arrangement& getArrangement() const;
        bool keyPressed (const juce::KeyPress&) override;    // Ctrl+Z / Ctrl+Y

        // changing the song's sections (the map's drag and menus; also the tests). Each is one step for UNDO.
        void moveSectionTo (int section, int gap);           // gap: 0 (before the first) .. the number of sections
        void addSectionAt (int at, const juce::String& name);
        void changeBars (int section, int by);               // bars added at the end (or taken off it), for every part
        void deleteSection (int section);
        void typeBars (int section, juce::Rectangle<int> near);   // "Type the number of bars...": the box opens near there
        BarsPrompt& getBarsPrompt()                          { return barsPrompt; }
        void toggleMute (int part);                          // a track's M
        void toggleSolo (int part);                          // a track's S
        void setLooping (bool on);                           // LOOP (off -> on: round the section the playhead's in, unless set)
        void loopSection (int section);                      // a section's menu: "Loop this section"
        void copyChords (int section, juce::Rectangle<int> near);
        // A box dragged onto another box: that part's notes in that section, copied there (the box switched on). Drums
        // only onto drums. One step for UNDO. False (and a note) when it can't.
        bool copyBox (int fromSection, int fromPart, int toSection, int toPart);
        // Highlighted boxes dragged onto the map: each copied as copyBox does, keeping where it sits from the box that was
        // held, which lands on `to` (the keys in every section held on the verse's keys, let go on the verse's pad: the pad
        // gets the keys in every section). Empty boxes copy nothing; boxes that would land off the map or drums onto another
        // part are left out. One step for UNDO. False (and a note) when nothing was copied.
        bool copyBoxesTo (const std::vector<std::pair<int, int>>& boxes, juce::Point<int> held, juce::Point<int> to);
        juce::String getNote() const                         { return note; }
        void addPartMenu (juce::Rectangle<int> screenArea);  // + ADD PART: a kind of part (or take one you added away)
        juce::String addPart (const juce::String& kind);     // (also the tests) its name
        void removePart (const juce::String& role);
        bool deletePart (const juce::String& role);          // any part (Delete this part); false: the last one
        void bringBackPart (const juce::String& role);       // a part you deleted
        void partMenu (int part, juce::Rectangle<int> screenArea);   // a part's name right-clicked: highlight, delete   // "Copy its chords to...": tick the sections that get them
        void copyChordsTo (int section, const juce::StringArray& names);   // (one step for UNDO; your notes there follow)
        PickSectionsPanel& getCopyChordsPanel()              { return copyPanel; }
        void blankMap();                                     // BLANK MAP: a blank song (or, in one, its map emptied: UNDO)
        void undo();
        void redo();
        void showSection (int section);                      // SHOW ME: the section framed in gold, scrolled into view
        juce::Rectangle<float> tutorialArea (const juce::String& key) const;   // (the video tutorial: top, tips, transport)
        void forgetUndo()                                    { undos.clear(); redos.clear(); undoFor.clear(); updateUndoButtons(); }
        bool canUndo() const                                 { return ! undos.empty(); }
        bool canRedo() const                                 { return ! redos.empty(); }
        ArrangementGrid& getGrid()                           { return grid; }
        std::function<void (const juce::File&)> onDragOutForTests;   // set: gets the file instead of the drag

    private:
        void timerCallback() override;
        void showTransport();
        void sectionMenu (int section, juce::Rectangle<int> area);
        void changed();
        void edit (const std::function<void (Arrangement&)>&);   // a change to the map, remembered for UNDO
        void updateUndoButtons();
        // a step for UNDO: the map before it, and your patterns before it when the step changed them (a box copied)
        struct MapStep { Arrangement map; std::shared_ptr<PatternBook> patterns; };
        std::vector<MapStep> undos, redos;
        juce::Point<int> lastDragCell { -1, -1 };            // the box dragged out last (grid.boxOut: dropped back on the map, a copy)
        std::vector<std::pair<int, int>> pickedOut;          // the highlighted boxes it took with it (none: just that box)
        bool copyBoxes (const std::vector<std::pair<juce::Point<int>, juce::Point<int>>>& fromTo);   // (copyBox and copyBoxesTo)
        void dragOut (const juce::File&);                    // a box, the highlighted boxes or a part, out of the map
        juce::String undoFor;                                // the arrangement the steps belong to (a new palette forgets them)
        juce::Point<int> lastCell { -1, -1 };                // the box clicked last (a double-click takes it back)

        SongSavantProcessor& proc;
        juce::ComboBox shapeBox;
        PillButton resetBtn { "RESET MAP", PillButton::Style::outline },
                   blankBtn { "BLANK MAP", PillButton::Style::outline },
                   undoBtn { "UNDO", PillButton::Style::outline },
                   redoBtn { "REDO", PillButton::Style::outline },
                   metronomeBtn { "METRONOME", PillButton::Style::subtle },
                   loopBtn { "LOOP", PillButton::Style::subtle };
        void showMix();                                      // M / S / LOOP onto the map and into the player
        using Icon = TransportButton::Icon;
        TransportButton toStartBtn { Icon::toStart }, rewindBtn { Icon::rewind }, playBtn { Icon::play },
                        pauseBtn { Icon::pause }, forwardBtn { Icon::forward }, toEndBtn { Icon::toEnd };
        DragChip wholeSong { "WHOLE SONG", DragChip::Kind::midi };
        // the map's scrolling, telling the map to redraw its frozen names
        struct ScrollView : juce::Viewport
        {
            std::function<void()> onScroll;
            void visibleAreaChanged (const juce::Rectangle<int>& r) override   { juce::Viewport::visibleAreaChanged (r); if (onScroll) onScroll(); }
        };
        ScrollView view;
        ArrangementGrid grid;
        BarsPrompt barsPrompt;
        PickSectionsPanel copyPanel;
        int barsSection = -1;                                // the section the bars box is for

        std::vector<ArrangementPart> parts;
        PartsPlan plan;
        std::shared_ptr<const Catalog> catalog;
        juce::String seen;                                   // what the map was last drawn for
        juce::Rectangle<float> topPanel, titleArea, tipsArea, emptyArea, transportInfo, transportHint;
        juce::String shownPosition;
        bool hasPalette = false, wasPlaying = false;
        juce::String note;                                   // what just happened (a box copied, or why not), under the transport
    };
}
