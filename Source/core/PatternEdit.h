// Song Savant - editing a pattern in the piano roll: adding, moving, stretching and deleting notes, selecting them,
// copying, pasting and duplicating, how hard they play (velocity), with undo and redo. Nothing is drawn here (the
// piano roll draws it), so every action can be tested on its own.
#pragma once

#include "Patterns.h"
#include "StarterParts.h"

namespace ss
{
    struct EditNote
    {
        PatternNote n;
        bool selected = false;
    };

    // What Ctrl+C keeps: the notes, from the start of the bar where they began
    struct NoteClip
    {
        std::vector<PatternNote> notes;           // starts from `fromBar`'s first beat
        double fromBar = 0.0;                     // where they came from (in beats)
        bool empty() const                        { return notes.empty(); }
    };

    // A bar's chord changed: the notes that start in [fromBeat, toBeat) move from the old chord to the new one. A note of
    // the old chord goes to the same note of the new one (its root to the new root, its 3rd to the new 3rd, its 7th to
    // the new 7th...), as close to where it was as it can (when the new chord has no such note, the nearest one it has);
    // the notes in between move as far as the root did and stay in the key (0..11 major, 12..23 minor). The drums never.
    std::vector<PatternNote> followChord (std::vector<PatternNote>, double fromBeat, double toBeat, const Chord& from, const Chord& to, int key);

    // Notes played together, made into this chord: each to the nearest note of the chord, then its main notes (root,
    // 3rd, 7th, 5th: as many as there are notes) all there, a doubled or extra one moved to one that's missing. Only
    // the chord's own notes come out (the same number, lowest first).
    std::vector<int> voiceAs (std::vector<int> pitches, const Chord&);
    // The notes starting on `beat` made the chord's own (a chord picked there again): played together, `voiceAs`;
    // one note that isn't in the chord, its nearest chord note
    std::vector<PatternNote> fitToChord (std::vector<PatternNote>, double beat, const Chord&);
    // A chord (or one note) put in at `beat` from the piano roll's chord strip, `length` beats long. Notes still
    // sounding at `beat` stop there. When the part played something just before (within two bars), the new notes are
    // those moved to the new chord (`chordsOnBeats`: the chord on each beat), so they sound like the part; otherwise
    // the chord's `intervals` are stacked on its root at or below `centre` (one note: the root nearest `centre`).
    std::vector<PatternNote> placeChord (std::vector<PatternNote>, double beat, double length, const Chord&, bool oneNote,
                                         const std::vector<int>& intervals, int centre, const std::vector<Chord>& chordsOnBeats,
                                         int key, int velocity);
    // Where a chord picked on the strip goes: its notes (`intervals` on the root; one note: the root) placed in the keys
    // you can see (`low`..`high`), as near their middle as they fit
    std::vector<int> chordInRange (const Chord&, const std::vector<int>& intervals, bool oneNote, int low, int high);
    // The octave you've been using, for a chord with this root put in at `beat`: the root where you played it before
    // (the latest before `beat`, else the next after), or the one nearest the lowest note of the chord just before it.
    // Only what's in view (`low`..`high`) counts; -1 when none of it is (the chord then goes in the view's middle).
    int rootNear (const std::vector<PatternNote>&, double beat, int rootPitchClass, int low, int high);
    // These pitches put in at `beat`, `length` beats long: the notes that started on that beat make way, and notes
    // still sounding there stop there
    std::vector<PatternNote> putChord (std::vector<PatternNote>, double beat, double length, const std::vector<int>& pitches, int velocity);
    // The chord these notes make (three or more different notes): its name spelled for the key (`noteNameInKey`), the
    // lowest note as the root when it can be ("C E G" is C, "E G C" is C too); nothing when they make no chord it knows
    std::optional<Chord> chordFromNotes (const std::vector<int>& pitches, int key, KeySpelling = KeySpelling::usual);
    // That chord with its root spelled the way the song already writes that note (1.24.2): the chord it replaces first
    // (`here`), then the section's (`around`). You typed Ebmaj9, your notes there make Ebmaj7: Ebmaj7, not D#maj7.
    Chord spelledLike (Chord, const Chord& here, const std::vector<Chord>& around);
    // Whether these notes are all the chord's own (some of its notes, played again halfway through its bar): then they
    // don't make a new chord there (1.24.2: Eb G D under an Ebmaj9 isn't a new Ebmaj7)
    bool notesOfChord (const std::vector<int>& pitches, const Chord&);
    // Whether a part mostly plays chords (two or more different notes at once; an octave isn't a chord), from its notes:
    // an empty part counts as chords
    bool playsChords (const std::vector<PatternNote>&);

    class PatternEditor
    {
    public:
        void load (const Pattern&, int visibleBars);           // a fresh start: undo forgets what came before
        Pattern pattern() const;                               // the notes in order
        const std::vector<EditNote>& notes() const             { return items; }
        int bars() const                                       { return pat.bars; }
        int visibleBars() const                                { return visible; }
        void setVisibleBars (int);                             // the section got longer: the pattern repeats into the new bars

        // The rows, top to bottom, when they aren't every semitone (the drums: a row per drum). Moving a note up or down
        // then goes a row at a time.
        void setRows (std::vector<int> topToBottom)            { rows = std::move (topToBottom); }
        const std::vector<int>& getRows() const                { return rows; }
        int shifted (int note, int up) const;                  // up (or down) `up` rows: semitones, or drums

        double snap = 0.25;                                    // in beats (a 16th); 0 = no snap
        double lastLength = 1.0;                               // a new note is as long as the last one you made or stretched
        int lastVelocity = 100;
        double snapNearest (double beats) const;
        double snapDown (double beats) const;

        int noteAt (double beat, int pitch) const;             // the note there (the last drawn on top), -1 if none
        bool nearEnd (int index, double beat, double tolerance) const;   // on the note's right end: stretching, not moving
        bool nearStart (int index, double beat, double tolerance) const; // on its left end: stretching its start

        // ---- one step each (one undo)
        int addNote (double beat, int pitch);                  // at the snap before `beat`: it becomes the only selected note
        void erase (int index);
        void eraseSelected();
        void clear();                                          // an empty grid
        void replaceAll (std::vector<PatternNote>);            // start again from these (the suggestion, another section...)
        void transposeSelected (int semitones);                // up / down (the arrow keys)
        NoteClip copySelected() const;
        void paste (const NoteClip&, double atBar = -1.0);     // at the bar starting at `atBar` beats (-1: where it came from)
        // At the playhead: the first note copied lands on `beat`, the rest after it as they were (selected after).
        // Returns where the pasted notes end (the playhead moves there, ready for the next paste).
        double pasteAt (const NoteClip&, double beat);
        void duplicateSelected();                              // a copy right after the selection
        // ---- from a MIDI keyboard
        // RECORD: a take is one step (one undo), however many notes it adds. `replace`: what was there goes first.
        void beginTake (bool replace);
        void addTakeNote (PatternNote);                        // (kept inside the grid; selected, so the take shows)
        bool inTake() const                                    { return taking; }
        void endTake();                                        // (a take that added nothing leaves nothing to undo)
        // STEP INPUT: the keys held together, at `beat`, `length` long (one step each); the chord is selected after
        void addStep (const std::vector<int>& pitches, double beat, double length, int velocity);
        // A whole pattern dropped in: the bars it covers (from the bar starting at `atBar`), replaced by its notes
        void pasteOver (const std::vector<PatternNote>&, int bars, double atBar);

        // ---- the building tools: one step each, on the selected notes (or every note you can see when none is selected)
        // A chord at a click: its root at or just below the note clicked, the intervals stacked above (selected after)
        int stampChord (double beat, int pitch, int rootPitchClass, const std::vector<int>& intervals);
        void strum (double perNote, bool up);                  // notes that start together, one after another (beats apart)
        void arpeggiate (double step, int direction);          // chords broken up: 1 up, -1 down, 0 up and back down
        void quantize (double grid, double amount);            // starts towards the grid: 1 all the way, 0.5 halfway
        void humanize (double timing, int velocity, juce::uint32 seed);   // a little loose: up to `timing` beats, +-velocity
        void legato();                                         // every note (chord) lasts until the next one starts
        // NATURALIZE (under VELOCITY): how hard each note plays, like a player would: the bar's first beat a little
        // harder, the other beats a touch harder, what's between them softer, and a little different every time;
        // around the notes' own average loudness (one step)
        void naturalize (juce::uint32 seed);
        void moveInKey (int steps, int key);                   // up / down the song's scale (key 0..11 major, 12..23 minor)
        void chop (double piece);                              // long notes cut into pieces about this long
        void flipTime();                                       // back to front
        void flipPitch (int key);                              // upside down, kept in the key

        // Your chords changed (one bar each, `before` and `after` in step): the notes in each bar that changed follow the
        // new chord (one step for UNDO). True when a note moved.
        // (`span`: the beats each chord in the lists covers: 4, a bar each; 1, a beat each)
        bool followChords (const std::vector<Chord>& before, const std::vector<Chord>& after, int key, double span = 4.0);

        // ---- selecting (not an edit: nothing to undo)
        void select (int index, bool addToSelection);
        void selectNone();
        void selectAll();                                      // the notes you can see
        void selectBox (double beatA, double beatB, int pitchA, int pitchB, bool addToSelection);
        void selectBox (double beatA, double beatB, const std::vector<int>& notesInBox, bool addToSelection);   // (the drums' rows)
        int numSelected() const;

        // ---- dragging: begin, update as the mouse moves (from where it started), end (one undo for the whole drag)
        void beginDrag();
        // Ctrl / Alt + drag (1.25.0): a copy. The selected notes move and a copy of each stays where it was (dropped where
        // it started, there's no copy). It can be turned on or off while dragging (the key pressed or let go).
        void setDragCopy (bool);
        bool dragCopies() const                                { return dragging && copying; }
        void dragMove (double beats, int up);                  // every selected note (`up`: semitones, or rows for the drums)
        void dragResize (double beats);                        // every selected note's end
        void dragResizeStart (double beats);                   // every selected note's start (its end stays)
        // that note's velocity; when it's selected, every selected note moves up or down by the same amount, from where it was
        void dragVelocity (int index, int velocity);
        bool endDrag();                                        // true when something changed

        bool canUndo() const                                   { return ! undos.empty(); }
        bool canRedo() const                                   { return ! redos.empty(); }
        void undo();
        void redo();
        int edits() const                                      { return editCount; }   // goes up with every change (and undo)

    private:
        void checkpoint();                                     // what to go back to with undo
        std::vector<size_t> targets() const;                   // what a tool works on
        void changed()                                         { ++editCount; }
        double selectionStart() const;
        Pattern pat;
        int visible = 8;
        std::vector<int> rows;
        std::vector<EditNote> items;
        std::vector<std::vector<EditNote>> undos, redos;
        std::vector<EditNote> dragFrom;
        bool dragging = false, copying = false, taking = false, takeReplaced = false;
        int takeNotes = 0;
        int editCount = 0;
    };
}
