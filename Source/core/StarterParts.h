// Song Savant - starter MIDI parts: short parts (8 bars) for the palette, in the song's key and tempo, played the
// way the style plays (StyleGuide): drums from its groove, a bass line, chords, pads and a hook idea. Dragged into
// the DAW as MIDI files.
#pragma once

#include "StyleGuide.h"
#include "Parts.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>

namespace ss
{
    struct Chord
    {
        int root = 0;                       // pitch class, 0 = C
        std::vector<int> intervals;         // semitones above the root: { 0, 3, 7, 10 } for a minor 7th
        juce::String name;                  // "Am7", "Fm9", "Bb13", "G/B"
        int bass = -1;                      // G/B: the B (a pitch class) the bass plays; -1: the root
        std::vector<int> pitchClasses() const;
        int lowest() const                  { return bass >= 0 ? bass : root; }
    };

    // "Am7", "F#", "Bbmaj7", "Csus2", "Fm9", "Bb13", "EbMaj9", "C#m7b5", "G/B" (the bass note after the slash). A kind it
    // doesn't know is read as the plain chord (old songs still open).
    std::optional<Chord> chordFromName (const juce::String&);

    // A chord typed in: the same, but a kind it doesn't know is nothing, so it can say so ("Cm7b5" yes, "Cxyz" no)
    std::optional<Chord> chordFromTyped (const juce::String&);

    // A progression typed in ("Fm9 Bb13 Ebmaj9 Cm9", "Am | F | C | G", "Am, F, C"): each chord's name as Song Savant
    // shows it; `notKnown` is the first word it couldn't read (empty when it read them all)
    juce::StringArray chordsFromTyped (const juce::String&, juce::String& notKnown);

    // The key a progression is in (1.25.0): the key whose notes the chords use, its home chord there (more so first or
    // last) and its V chord: Fm9 Bb13 Ebmaj9 Cm9 is Eb major. 0..11 major, 12..23 minor; -1 with no chords.
    int keyOfChords (const std::vector<Chord>&);

    // A progression typed in with how long each chord lasts (1.24.3). Each chord is a bar ("the rest of its bar": 0)
    // unless it says otherwise: beats in brackets after it ("Cm9 (1) Dm7b5 (1) Bb7 (2)", "(2 beats)", "(1.5)", "(.5)"),
    // a note length (1.27.0: "C (1/8) G (1/4)", "(1/2)", "(1/16)", "(1/1)", dotted "(1/4.)", or "(8th)", "(quarter)",
    // "(half)", "(whole)"), or bar lines ("Fm9 | Bb13 | Cm9 Dm7b5 Bb7"), where the chords in a bar share its 4 beats:
    // 2 chords 2 each, 3 chords 1, 1 and 2, 4 chords 1 each, and a "/" holds the chord before it a beat ("Cm9 / Dm7b5
    // Bb7": 2, 1, 1). Lengths are in 16ths: anything shorter, or not a whole number of 16ths (a triplet), is refused.
    constexpr int stepsPerBeat = 4;         // chords change on 16ths at the finest (1.27.0)
    struct TypedChord
    {
        juce::String name;
        int steps = 0;                      // how long, in 16ths (4 a beat); 0: to the end of its bar
    };
    // What a bracket after a chord says, in 16ths: "1", "2 beats", "1.5", "1/8", "1/4.", "8th", "dotted quarter"...
    // 0: not a length; -1: a length Song Savant can't place (shorter than a 16th, a triplet, longer than 16 beats)
    int typedLength (const juce::String& inBrackets, bool writtenOntoTheChord);
    std::vector<TypedChord> chordsWithBeats (const juce::String&, juce::String& notKnown);

    // Every chord kind Song Savant knows, as shown after the root: "", "m", "7", "m9", "13", "m7b5"...
    juce::StringArray chordKindNames();

    // A Roman numeral in a key: "VI", "i", "bVII", "ii7", "IVmaj7", "i9", "vii°". Upper case is major, lower case minor;
    // the degree counts in the key's own scale (so in A minor, VI is F).
    std::optional<Chord> chordFromRoman (const juce::String& numeral, int tonic, bool minorMode, bool flats);

    juce::String pitchName (int pitchClass, bool flats);
    bool keyUsesFlats (int key, KeySpelling = KeySpelling::usual);    // key: 0..11 major, 12..23 minor
    // A note's name in a key (1.24.2): the key's own notes with its sharps or flats (as it's spelled), and a note from
    // outside it the way musicians write it there: Db, Eb, Ab and Bb in C major (F# for its raised 4th); in a minor key
    // its b2 and b5 flat (Bb, Eb in A minor) and its raised notes sharp (C#, F#, G#)
    juce::String noteNameInKey (int pitchClass, int key, KeySpelling = KeySpelling::usual);

    struct PartsPlan
    {
        int key = 21;                       // 0..11 = C..B major, 12..23 = C..B minor
        KeySpelling spelling = KeySpelling::usual;     // how you spelled it (Db or C#): its name and its chords' names
        bool keyGiven = false;              // false when Song Savant picked the key
        double bpm = 120;
        int bars = 8;
        std::vector<Chord> chords;          // one per bar
        juce::String chordSource;           // "Key Compass: Back Roads", or the style's progression
        StyleGuide guide;
        juce::uint32 seed = 1;              // a new seed is a new idea

        int tonic() const                   { return key % 12; }
        bool minor() const                  { return key >= 12; }
        bool flats() const                  { return keyUsesFlats (key, spelling); }
        juce::String keyText() const        { return keyName (key, spelling); }     // "Db Major"
        juce::String noteName (int pc) const { return noteNameInKey (pc, key, spelling); }
        juce::String chordLine() const;     // "Am - F - C - G"
    };

    // A progression's chords in a key: { "i", "VI", "III", "VII" } in A minor = "Am - F - C - G" (a minor progression
    // in a major key is played from the relative minor, and the other way round)
    juce::String progressionInKey (const juce::StringArray& numerals, int key, KeySpelling = KeySpelling::usual);

    // The chords for one of the style's progressions (0 = the plan's main one, 1 = the next...), one per bar
    std::vector<Chord> progressionChords (const PartsPlan&, int index, int bars);

    // The plan for the song: its key and tempo (or the style's), and its chords (the Key Compass song's when given)
    PartsPlan planParts (const SongBrief&, const juce::StringArray& songChords = {}, juce::uint32 seed = 1);

    enum class PartType { drums, bass, chords, pad, hook, none };
    PartType partTypeFor (const PartSpec&);
    juce::String partTypeName (PartType);

    // Which key plays which drum: General MIDI, or the pads' names in a Cubase drum map (a Song Savant one, say)
    struct DrumNotes
    {
        std::map<juce::String, int> notes;  // "kick" -> 36, "snare" -> 38...
        juce::String source = "General MIDI";
        juce::StringArray rows;             // the kit's own drums, top to bottom (lane ids; empty: Song Savant's usual rows)
        std::map<juce::String, juce::String> names;    // a drum's name on this kit ("perc" -> "Perc 1")
        int note (const juce::String& lane) const;
    };
    DrumNotes generalMidiDrums();
    std::optional<DrumNotes> drumNotesFromMap (const juce::File& cubaseDrumMap);

    static constexpr int ticksPerQuarter = 480;
    // `instrument`: the card's kind of sound, so a guitar strums or picks and a piano doesn't strum like a guitar
    juce::MidiMessageSequence makePart (const PartsPlan&, PartType, const DrumNotes& = generalMidiDrums(), Kind instrument = Kind::other);
    juce::String describePart (const PartsPlan&, PartType, const DrumNotes& = generalMidiDrums(), Kind instrument = Kind::other);
    juce::String chordStyleFor (const PartsPlan&, Kind instrument);

    struct NamedPart
    {
        juce::String name;
        juce::MidiMessageSequence notes;
        juce::String text;                  // a text event at its start (a drum track: "drums: <its drum map>")
    };
    // A MIDI file with the tempo, time and key signature, and one track per part. Markers (in ticks) name places in
    // the song (sections); `bars` is its length when it isn't the plan's.
    bool writeMidiFile (const PartsPlan&, const std::vector<NamedPart>&, const juce::File&,
                        const std::vector<std::pair<double, juce::String>>& markers = {}, int bars = 0);
}
