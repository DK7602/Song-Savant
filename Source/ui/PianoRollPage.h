// Song Savant - the piano roll: edit a part's pattern in a section, or make your own from an empty grid.
//
// Pick the part and the section across the top; the keyboard is down the left (the song's key brighter, each bar's
// chord lit gold; for the drums, a row per drum), the notes in the middle, how hard each plays (velocity) underneath. Click to add a note, drag it
// to move it, drag its end to stretch it, right-click to delete; drag a box around notes to select them; Ctrl+C / V
// / D / Z / Y. The other parts show faintly (ghost notes). Hear it looped, alone or with the band, and drag it into
// the DAW. Every change is kept with the song straight away: ARRANGE and WHOLE SONG play your version.
// The panel on the right builds parts: a chord stamp (the bar's chord, the song's chords, more in the key), strum,
// arpeggiate, quantize, humanize, legato, move in key, chop, flip, and a new idea for the part in the song's style.
#pragma once

#include "Widgets.h"
#include "core/Arrangement.h"
#include "core/PatternEdit.h"
#include <map>
#include <set>

class SongSavantProcessor;

namespace ss::ui
{
    class PianoRollPage : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        explicit PianoRollPage (SongSavantProcessor&);
        ~PianoRollPage() override;

        // Opens a part (the card's role) in a section of the arrangement. False when there's nothing to edit there.
        bool open (const juce::String& role, int section);
        std::function<void()> onDone;                    // DONE (or Esc with nothing selected)

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        // A MIDI file dropped in (a pattern from Groove Grabber, the DAW, Song Savant): it replaces the bars it covers,
        // from the bar it lands on (from bar 1 when `atBeat` < 0). One step to undo. False when it isn't a MIDI pattern.
        bool dropFile (const juce::File&, double atBeat = -1.0);
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void fileDragEnter (const juce::StringArray&, int, int) override   { dropHover = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override              { dropHover = false; repaint(); }
        void filesDropped (const juce::StringArray&, int x, int y) override;
        bool isDrums() const;
        const juce::String& getStatus() const            { return status; }
        void visibilityChanged() override;
        void themeChanged();

        // for the tests
        PatternEditor& getEditor()                       { return editor; }
        const juce::String& getRole() const              { return role; }
        int getSection() const                           { return section; }
        void edited();                                   // after a change: the song keeps it
        void startFrom (int choice);                     // 1 the suggestion, 2 an empty grid, 100+ another pattern, 200+ another part
        void makeDifferent (int section);
        void setLength (int bars);
        void stampAt (double beat, int pitch);           // the STAMP tool: the chord picked, at a click
        void shape (int tool, int choice);               // a building tool on the selected notes (or all of them)
        void newIdea();                                  // A NEW IDEA FOR THIS PART
        void setStamp (bool on);
        void pickStampChord (int index);                 // 0: the bar's own chord; then the chips, then MORE's
        int numStampChords() const                       { return (int) stampChords.size(); }
        void togglePlay();
        // ---- a MIDI keyboard (also the tests): RECORD plays the section (after a count-in when METRONOME is on) and
        // adds what you play, one take one UNDO; STEP INPUT puts the keys you hold at the cursor, then moves it on a step
        void toggleRecord();
        bool isRecording() const                         { return recording; }
        void setStepInput (bool);
        bool isStepInput() const                         { return stepInput; }
        double getStepCursor() const                     { return stepCursor; }
        void setStepCursor (double beat);
        // The playhead: where PLAY and RECORD start and Ctrl+V pastes. Shown when stopped too; click or drag the row
        // along the very top (over the chords) to move it. Moving it while playing plays from there.
        // GHOSTS' right-click menu: light up one part's ghost notes (the others fade back), or every part alike
        void showGhostMenu();
        void naturalizeVelocity();                           // NATURALIZE, under VELOCITY
        // the DRAG chip's right-click: which sections of this part it drags (none ticked: just the open one)
        void showDragMenu();
        void setDragSections (std::set<int> s)               { dragSections = std::move (s); updateDragChip(); }
        juce::File writeChosen();                            // the ticked sections, each in its place in the song
        bool dragsChosen() const                             { return ! dragSections.empty(); }
        juce::StringArray sectionTabNames() const            { juce::StringArray n; for (auto* t : sectionTabs) n.add (t->getButtonText()); return n; }
        void setGhostFocus (const juce::String& role);        // only this part lit ("" every part alike)
        void toggleGhostFocus (const juce::String& role);     // this part lit up too (or not any more)
        const juce::StringArray& getGhostFocus() const       { return ghostFocus; }
        int ghostNotesOf (const juce::String& role) const;   // (the tests) how many ghost notes that part has here
        void setCue (double beat);
        double getCue() const                                { return cue; }
        double sectionStart() const;                         // where the open section starts in the song (beats)
        // LOOP: play round part of the section; its ends are dragged on the top row (beats from the section's start)
        void setLooping (bool on);
        void setLoopRange (double from, double to);
        bool isLooping() const                               { return looping; }
        double getLoopFrom() const                           { return loopFrom; }
        double getLoopTo() const                             { return loopTo; }
        void pasteHere();                                    // Ctrl+V: at the playhead, which moves to the end of it
        // "Copy these chords to...": the strip's menu opens a box to tick the other sections; COPY gives them this
        // section's chords (bar for bar), and your notes there follow them
        void showCopyChords();
        void copyChordsTo (const juce::StringArray& sectionNames);
        PickSectionsPanel& getCopyChordsPanel()              { return copyPanel; }
        void keyEvent (int note, int velocity, double beat);   // a key down (velocity > 0) or up, where the playback was
        void updateButtonsForTests()                     { updateButtons(); }
        bool isPlayingForTests() const                   { return playBtn.getToggleState(); }   // the play button shows STOP
        juce::File writeMidi();                          // what the drag chip drags
        // One drum on its own DAW track (1.26.0): a drum's name dragged out of the drum roll is a MIDI file of just its
        // hits (`lanes`: every lit name's when it's lit, top to bottom), the way the DRAG tag drags (this pattern, or
        // the sections ticked in its menu, each in its place). Same notes, tempo and drum-map text as the tag's file.
        // No file when those drums have no hits there.
        juce::File writeDrums (const std::vector<int>& lanes);
        void dragDrums (const std::vector<int>& lanes);  // writes it and drags it out (or says there's nothing)
        std::function<void (const juce::File&)> onDragOutForTests;   // set: gets the file instead of the drag
        // The DRAG tag (so the drum names) takes every section the part plays in. `say`: ARRANGE's "Each drum on its own
        // DAW track", the line along the bottom says what to do
        void dragEverySection (bool say = false);
        std::vector<int> getLitDrums() const;            // the drum names Shift-clicked, top to bottom
        void toggleLitDrum (int lane);
        juce::Point<float> gridDrumNamePoint (int lane); // (the tests) the middle of a drum's name, scrolled into view
        // your own chords: a bar's chord (in every section of this name; empty: Song Savant's again), or all back
        void pickChord (int bar, const juce::String& chord)  { pickChordAt (bar * 4, chord); }
        // A chord picked on a beat of the strip along the top: the chord from there (a bar's first beat: the bar's
        // chord), your notes there move to it, and when nothing of this part starts on that beat, the chord's notes
        // (or one note: `oneNote`, see chordOrNote) go in. An empty chord: Song Savant's (or the bar's) back.
        void pickChordAt (int beat, const juce::String& chord);
        void pickChordsAt (const std::vector<std::pair<int, juce::String>>& beatsAndChords);   // a few at once (one UNDO)
        void pickChordsAtSteps (const std::vector<std::pair<int, juce::String>>& stepsAndChords);   // the same, on 16ths (1.27.0)
        void resetChords();                                  // Start over: Song Savant's chords back (your notes follow)
        void clearChordsAndNotes();                          // Start over: that, and this part's notes here gone too
        // "Type a chord...": the box opens; what's typed goes in from `beat` (one bar each, from the next bar's start, or
        // the beats it says: chordsWithBeats),
        // repeated to the section's end when `repeat`. The answer: empty when it went in, or what's wrong.
        void showTypeChords (int beat);
        juce::String putTypedChords (int beat, const juce::String& typed, bool repeat);
        TypeChordsPanel& getTypeChordsPanel()                { return typePanel; }
        void showChordMenu (int beat, juce::Rectangle<int> screenArea);  // a beat along the top, clicked
        // The strip's menu puts in a chord or one note: what the part plays already, a chord when it's empty, until
        // you pick (for this part, until another opens)
        bool putsOneNote() const;
        void setPutsOneNote (bool one)                       { stripMode = one ? 2 : 1; }
        std::pair<int, int> visiblePitchesForTests() const;   // the lowest and highest notes in view
        juce::Rectangle<int> gridBounds() const;
        juce::Component& getGridForTests();                  // (the tests: mouse drags on the grid)
        double gridScrollBeat() const;                       // the first beat in view
        void zoomGridForTests (double factor);
        juce::Point<float> gridPointFor (double beat, int note);   // on the grid (the note's row scrolled into view)
        juce::Rectangle<float> gridNotesArea() const;
        double gridBeatAt (float x) const;
        juce::Rectangle<float> tutorialArea (const juce::String& key) const;   // (the video tutorial: panel, top, title)

    private:
        class Grid;
        friend class Grid;
        void timerCallback() override;
        void refreshData();                              // the palette's parts, the plan, the arrangement
        void load();                                     // the editor gets the part in the section
        void buildTabs();
        void updateButtons();
        void updateSketch();
        void showSnapMenu();
        void showStartMenu();
        void showDifferentMenu();
        void buildChordChips();
        void showMoreChords();
        void showShapeMenu (int tool);
        void layoutPanel (juce::Rectangle<float>);
        std::vector<int> voiced (const Chord&) const;
        const ArrangementPart* part() const;
        void preview (int note);                         // hear a note straight away
        juce::String patternName() const;
        void findGhosts();                               // the other parts in this section (worked out once, not at every repaint)
        void stopRecording();
        void updateKeyboard();                           // the keyboard plays this part's sound
        double stepLength() const                        { return editor.snap > 0.0 ? editor.snap : 0.25; }
        struct Held { double start = 0.0; int velocity = 100, pitch = 60; };
        void addRecorded (const Held&, double length);
        std::map<int, Held> recHeld;                     // keys down while recording (by the key)
        std::vector<int> stepChord;                      // STEP INPUT: the notes held together
        std::set<int> stepHeld;
        int stepVelocity = 0;
        bool recording = false, stepInput = false;
        double stepCursor = 0.0;
        double cue = 0.0;                                    // the playhead while stopped (beats from the section's start)
        bool looping = false;
        double loopFrom = 0.0, loopTo = 0.0;
        PickSectionsPanel copyPanel;
        TypeChordsPanel typePanel;
        std::set<int> dragSections;
        juce::uint32 naturalTakes = 0;
        void updateDragChip();
        void nameChordsFrom (const std::vector<PatternNote>&);   // pasted chords: the strip says what they are
        void nameOwnChords();                                   // your chord part (opened or edited): the strip says its chords
        void chordsChanged();
        std::vector<Chord> chordsHere() const;              // the open section's chord for each bar
        std::vector<Chord> stepsHere() const;               // ... and for each 16th (a chord can change between beats)
        void followChords (const std::vector<Chord>& before);   // your notes follow the chords that changed
        std::vector<PatternNote> ghostNotes;
        std::vector<juce::Colour> ghostColours;
        std::vector<juce::String> ghostRoles;
        juce::StringArray ghostFocus;                    // the parts lit up among the ghosts (none: every part alike)
        DrumNotes kit;                                   // the drum card's own notes (its drum map, or Groove Grabber's pads)
        juce::String status;                             // what just happened (a dropped file), shown for a moment
        bool dropHover = false;

        SongSavantProcessor& proc;
        std::vector<ArrangementPart> parts;
        PartsPlan plan;
        std::shared_ptr<const Catalog> catalog;
        juce::String role;
        int section = -1;
        PatternEditor editor;
        int seenEdits = -1;

        juce::OwnedArray<PillButton> partTabs, sectionTabs;
        PillButton lengthBtn { "8 BARS", PillButton::Style::outline },
                   differentBtn { "MAKE ONE DIFFERENT", PillButton::Style::outline },
                   startBtn { "START FROM", PillButton::Style::outline },
                   drawBtn { "DRAW", PillButton::Style::subtle },
                   selectBtn { "SELECT", PillButton::Style::subtle },
                   eraseBtn { "ERASE", PillButton::Style::subtle },
                   snapBtn { "SNAP: 1/16", PillButton::Style::outline },
                   zoomOutBtn { "-", PillButton::Style::outline },
                   zoomInBtn { "+", PillButton::Style::outline },
                   ghostsBtn { "GHOSTS", PillButton::Style::subtle },
                   aloneBtn { "ALONE", PillButton::Style::subtle },
                   bandBtn { "WITH THE BAND", PillButton::Style::subtle },
                   undoBtn { "UNDO", PillButton::Style::outline },
                   redoBtn { "REDO", PillButton::Style::outline },
                   doneBtn { "DONE", PillButton::Style::gold };
        TransportButton playBtn { TransportButton::Icon::play }, recordBtn { TransportButton::Icon::record };
        PillButton stepBtn { "STEP INPUT", PillButton::Style::subtle },
                   metronomeBtn { "METRONOME", PillButton::Style::subtle },
                   loopBtn { "LOOP", PillButton::Style::subtle };

        // the building tools, on the right
        struct StampChord { juce::String name; std::optional<Chord> chord; };   // no chord: the bar's own
        std::vector<StampChord> stampChords;
        int stripMode = 0;                              // the strip puts in: 0 what the part plays, 1 a chord, 2 one note
        int stampIndex = 0, moreIndex = -1;              // moreIndex: a chord picked from MORE (its place in stampChords)
        enum class Voicing { triad, seventh, spread } voicing = Voicing::triad;
        juce::OwnedArray<PillButton> chordChips;
        PillButton stampBtn { "STAMP CHORDS", PillButton::Style::subtle },
                   moreBtn { "MORE", PillButton::Style::subtle },
                   triadBtn { "TRIAD", PillButton::Style::subtle },
                   seventhBtn { "7TH", PillButton::Style::subtle },
                   spreadBtn { "SPREAD", PillButton::Style::subtle },
                   strumBtn { "STRUM", PillButton::Style::outline },
                   arpBtn { "ARPEGGIATE", PillButton::Style::outline },
                   quantizeBtn { "QUANTIZE", PillButton::Style::outline },
                   humanizeBtn { "HUMANIZE", PillButton::Style::outline },
                   legatoBtn { "LEGATO", PillButton::Style::outline },
                   chopBtn { "CHOP", PillButton::Style::outline },
                   flipBtn { "FLIP", PillButton::Style::outline },
                   keyUpBtn { "IN KEY +", PillButton::Style::outline },
                   keyDownBtn { "IN KEY -", PillButton::Style::outline },
                   ideaBtn { "A NEW IDEA FOR THIS PART", PillButton::Style::outline };
        juce::Rectangle<float> panelArea, stampLabel, shapeLabel, ideaLabel;
        int ideas = 0;
        DragChip dragChip { "THIS PART", DragChip::Kind::midi };
        std::unique_ptr<Grid> grid;
        juce::Rectangle<float> topLine, titleArea, hintArea;
        enum class Tool { draw, select, erase, stamp } tool = Tool::draw;
        bool ghosts = true, alone = false;
    };
}
