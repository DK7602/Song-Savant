// Song Savant - the arrangement map: the song's shape (intro, verse, chorus...), which parts of the palette play in
// each section, and the whole song as MIDI (each section's starter parts in place, a marker for each section).
// The shape comes from the style (StyleGuide::form), or from a Key Compass song's own sections and chords.
#pragma once

#include "StarterParts.h"
#include "Palette.h"
#include "Patterns.h"
#include <set>

namespace ss
{
    // One row of the map: a card of the palette that plays a starter part
    struct ArrangementPart
    {
        juce::String role;                        // "Bass"
        juce::String label;                       // "Bass - Warm Analog Bass" (the track's name)
        PartType type = PartType::none;
        Kind instrument = Kind::other;
        bool extra = false;                       // an optional part: it plays where everything plays
    };
    std::vector<ArrangementPart> arrangementParts (const Palette&, const Catalog*);

    // Which key plays which drum for this palette: the drum card's own Song Savant drum map (same name as the sound),
    // or General MIDI
    DrumNotes drumNotesFor (const Palette&, const Catalog*);

    struct ArrangementSection
    {
        juce::String name;                        // "Chorus"
        int bars = 8;
        int progression = 0;                      // the style's progressions: 0 = the main one, 1 = the verse's, 2 = the bridge's
        juce::StringArray chords;                 // from a Key Compass song, one per bar (empty: the style's progression)
        std::map<juce::String, juce::String> play;// role -> "" (silent), "on"; the drums: "light", "groove", "build", "full"
        std::map<juce::String, juce::String> patterns;   // role -> the section's own pattern, when it was made different
        bool ownChords = false;                   // `chords` were picked by you (not a Key Compass song's)
        // Chords you put in mid-bar (the piano roll's strip, on beat 2, 3 or 4): beats from the section's start ->
        // the chord, from there to the end of its bar. A bar's first beat is its chord in `chords`.
        std::map<int, juce::String> beatChords;
        // Chords that start between beats (1.27.0, typed with a note length: "C (1/8) G (1/4)"): the 16th from the
        // section's start (beat x 4 + 1, 2 or 3) -> the chord, from there to the next change or the end of its bar
        std::map<int, juce::String> stepChords;
        bool midBarChords() const                 { return ! beatChords.empty() || ! stepChords.empty(); }
        juce::String modeFor (const juce::String& role) const;
        juce::String patternFor (const juce::String& role) const;   // the pattern the part plays here: its own, or the section's name
    };

    // The song shapes on offer: the style's full song, a short one, the Key Compass song's own sections, and a blank song
    // (one empty section: you add the sections and write every part yourself; nothing is suggested)
    enum class SongShape { full = 0, shortSong = 1, keyCompass = 2, blank = 3 };

    struct Arrangement
    {
        SongShape shape = SongShape::full;
        juce::String signature;                   // what it was made for: the style, the parts, the shape, the Key Compass song
        std::vector<ArrangementSection> sections;
        int totalBars() const;
        bool empty() const                        { return sections.empty(); }
        std::unique_ptr<juce::XmlElement> toXml() const;
        static Arrangement fromXml (const juce::XmlElement&);
    };

    // A Key Compass song's sections and their chords (empty when none is picked)
    struct KeyCompassShape
    {
        juce::String name;
        juce::StringArray sections;
        std::vector<juce::StringArray> chords;
        bool empty() const                        { return sections.isEmpty(); }
    };

    juce::StringArray songShapeNames (const KeyCompassShape&);       // "The full song", "A short song", "Key Compass: Back Roads", "A blank song"
    std::vector<SongShape> songShapes (const KeyCompassShape&);      // (the same, in the same order)
    juce::String arrangementSignature (const SongBrief&, const std::vector<ArrangementPart>&, const KeyCompassShape&, SongShape);
    Arrangement makeArrangement (const PartsPlan&, const std::vector<ArrangementPart>&, const KeyCompassShape&, SongShape);

    // Clicking a box on the map: a part switches on or off; the drums step through off, light, groove, build, full
    void toggleArrangementCell (Arrangement&, int section, const ArrangementPart&);
    const juce::StringArray& drumModes();         // "", "light", "groove", "build", "full"

    // Editing a section (from its menu)
    void setSectionBars (Arrangement&, int section, int bars);
    void copySection (Arrangement&, int section); // a copy right after it
    void removeSection (Arrangement&, int section);
    void moveSection (Arrangement&, int section, int by);
    // Dragged to a new place: `gap` is where it lands, 0 (before the first section) .. the number of sections (the end)
    void moveSectionTo (Arrangement&, int section, int gap);
    // A new section at `at` (0 .. the number of sections). A name the song already has ("Verse") is a copy of the first
    // one (it plays the same pattern); a new kind ("Bridge") gets the style's own length, chords and parts for it.
    void addSection (Arrangement&, int at, const juce::String& name, const PartsPlan&, const std::vector<ArrangementPart>&);
    juce::StringArray sectionNamesInSong (const Arrangement&);                        // each name once, in order
    juce::StringArray newSectionNames (const StyleGuide&, const Arrangement&);         // kinds the song doesn't have yet

    std::vector<Chord> sectionChords (const PartsPlan&, const ArrangementSection&);
    // Your own chord for a bar of a section, in every section of that name ("Chorus": every chorus). The parts Song
    // Savant suggests there follow it; your own notes stay as they are. An empty chord puts Song Savant's back.
    void setSectionChord (Arrangement&, const PartsPlan&, int section, int bar, const juce::String& chord);
    void clearSectionChords (Arrangement&, int section);              // every bar back to Song Savant's (that name's sections)
    bool hasOwnChords (const Arrangement&, int section);              // chosen by you (not a Key Compass song's own)
    // A chord from a beat on (beats from the section's start), in every section of that name: on a bar's first beat
    // it's that bar's chord (setSectionChord); on another beat it plays from there to the bar's end. An empty chord
    // takes a mid-bar one away (on a first beat: Song Savant's chord back). Song Savant's own parts follow the bars' chords.
    void setBeatChord (Arrangement&, const PartsPlan&, int section, int beat, const juce::String& chord);
    // The same on a 16th (1.27.0): `step` is 16ths from the section's start; on a beat it's setBeatChord, between beats
    // the chord plays from there to the next change or its bar's end
    void setStepChord (Arrangement&, const PartsPlan&, int section, int step, const juce::String& chord);
    // "Copy these chords to...": a section's chords (each bar's, and yours mid-bar) given to every section named
    // `toName`, bar for bar; a longer section repeats them, a shorter one takes the first bars. False: no such section.
    bool copySectionChords (Arrangement&, const PartsPlan&, int fromSection, const juce::String& toName);
    // The chord on each beat of a section (its bars x 4): the bars' chords, and yours from a mid-bar beat on
    std::vector<Chord> chordsByBeat (const PartsPlan&, const ArrangementSection&);
    // The chord on each 16th (its bars x 16): the bars' chords, and yours from a beat or a 16th on (1.27.0)
    std::vector<Chord> chordsByStep (const PartsPlan&, const ArrangementSection&);
    std::vector<Chord> styleChords (const PartsPlan&, const ArrangementSection&);   // what Song Savant would play there

    // ---- Patterns (the piano roll). A part plays one pattern per section name ("Chorus": every chorus), unless a
    // section was made different. The patterns you edited are in a PatternBook; the rest are the suggestion.
    juce::StringArray patternNames (const Arrangement&, const juce::String& role);        // in the order they first come
    std::vector<int> sectionsUsing (const Arrangement&, const juce::String& role, const juce::String& pattern);
    juce::String makeSectionDifferent (Arrangement&, int section, const juce::String& role); // its own pattern: its name
    void setPatternBars (Arrangement&, const juce::String& role, const juce::String& pattern, int bars);  // every section using it
    int mainSection (const Arrangement&, const juce::String& role);   // what a card's starter part stands for: its first chorus
    // Song Savant's suggestion for a part in a section (beats from the section's start), whether it plays there or not
    std::vector<PatternNote> suggestedNotes (const PartsPlan&, const ArrangementSection&, const ArrangementPart&, const DrumNotes&);
    // What a part plays in a section: your pattern if you edited it, else the suggestion; nothing where it's switched off.
    // `onlyLanes` (drums): just those drums (lane notes), for a drum dragged out on its own (1.26.0)
    std::vector<PatternNote> sectionNotes (const PartsPlan&, const Arrangement&, int section, const ArrangementPart&,
                                           const DrumNotes&, const PatternBook*, const std::set<int>* onlyLanes = nullptr);
    // A card's starter part (the SONG page): your pattern for its first chorus when you edited it, else the suggestion
    juce::MidiMessageSequence starterPart (const PartsPlan&, const Arrangement&, const PatternBook*, const ArrangementPart&, const DrumNotes&);
    // How long the starter parts are: the plan's 8 bars, or longer when one of your parts is
    int starterBars (const PartsPlan&, const Arrangement&, const PatternBook*, const std::vector<ArrangementPart>&);

    // The whole song: one track per part, each section's part in place (yours where you edited it)
    std::vector<NamedPart> arrangeParts (const PartsPlan&, const Arrangement&, const std::vector<ArrangementPart>&, const DrumNotes&,
                                         const PatternBook* = nullptr);
    // One part only: in one section (`section` >= 0), or across the whole song
    std::vector<NamedPart> arrangePart (const PartsPlan&, const Arrangement&, const ArrangementPart&, const DrumNotes&,
                                        const PatternBook*, int section = -1);
    // One part in some of the sections only (their indices), each where it is in the song (the rest silent)
    NamedPart arrangePartSections (const PartsPlan&, const Arrangement&, const ArrangementPart&, const DrumNotes&,
                                   const PatternBook*, const std::vector<int>& sections, const std::set<int>* onlyLanes = nullptr);
    bool writeArrangement (const PartsPlan&, const Arrangement&, const std::vector<NamedPart>&, const juce::File&);
}
