// Song Savant - the song you're working on: what you described, and the palettes made for it. Saved with the
// project (plug-in) or the app, and rebuilt the same way when it's opened again.
#pragma once

#include "Palette.h"
#include "StarterParts.h"
#include "Arrangement.h"
#include <juce_core/juce_core.h>

namespace ss
{
    struct SongForm
    {
        juce::String description;     // "modern country like Morgan Wallen, warm"
        int genre = -1;               // -1 = from the description
        juce::String styleId;         // empty = any style
        int key = -1;                 // -1 = from the description (or none)
        KeySpelling keySpelling = KeySpelling::usual;   // how the picked key is spelled (Db Major or C# Major)
        double bpm = 0;               // 0 = from the description / the style
        juce::String fromSong;        // the Key Compass song it came from, if any
        juce::StringArray chords;     // that song's chords, in order (the starter parts follow them)
        juce::StringArray sections;   // that song's sections ("Verse", "Chorus"...)
        std::vector<juce::StringArray> sectionChords;   // and each section's chords (the arrangement follows them)
    };

    class SongSession
    {
    public:
        SongForm form;
        SongBrief brief;
        std::vector<Palette> palettes;
        int current = 0;
        juce::uint32 seed = 1;
        juce::uint32 partsSeed = 1;                   // starter parts: each NEW IDEA is the next one
        double hostBpm = 0.0;                         // inside a DAW, its tempo: the song follows it (not saved)
        PartsPlan partsPlan() const                   { return planParts (makeBrief(), form.chords, partsSeed); }

        // The arrangement map: made from the style's song shape (or the Key Compass song's sections) and then edited
        Arrangement arrangement;
        SongShape songShape = SongShape::full;
        KeyCompassShape keyCompassShape() const       { return { form.fromSong, form.sections, form.sectionChords }; }
        void updateArrangement (const std::vector<ArrangementPart>&);   // made again when the style, the parts or the shape changed
        void resetArrangement (const std::vector<ArrangementPart>&);    // back to the shape as it comes
        // A new shape. A blank song keeps its own notes: going into one puts your other song's patterns aside, and
        // coming back out brings them back (and the blank song's are put aside for next time).
        void setSongShape (SongShape);

        // Your own parts, made in the piano roll: one pattern per part and section name (saved with the song). They stay
        // until you reset them (NEW IDEA and new palettes leave them alone) and move with the song's key.
        PatternBook patterns;
        PatternBook patternsAside;                    // the other song's (the blank song's, or the full song's while blank)
        Arrangement arrangementAside;                 // ... and its map
        bool isMine (int section, const juce::String& role) const;
        // What the piano roll opens: your pattern (in the song's key) or the suggestion (the section's length)
        Pattern patternAt (int section, const ArrangementPart&, const DrumNotes&) const;
        // Yours from now on, in every section that plays this pattern (switched on where the part was off)
        void storePattern (int section, const ArrangementPart&, Pattern);
        void forgetPattern (int section, const juce::String& role);     // back to Song Savant's suggestion
        // The song's key changed (`from` -> `to`, as partsPlan() gives it; FIND on the SONG page). Your notes under chords
        // you typed or picked stay where they are, like the chords' names (1.25.0); the rest move with the key, as before.
        void keyChanged (int from, int to);
        // The key your own chords are in (the ones you typed or picked on the strip, every section): -1 when there are none
        int ownChordsKey() const;
        // Whether the key is yours: picked on the SONG page or said in the words ("in Eb major"), not Song Savant's pick
        bool keyGiven() const;
        bool tempoGiven() const;                    // the same for the tempo (BPM, "86 BPM" in the words, or the DAW's)
        // Your chords changed in the sections named like `section` (`before` and `after`: a chord per bar): your own
        // notes there follow them, in every part's pattern those sections play (not the drums; not `except`, the part
        // open in the piano roll, which follows in its own editor). Song Savant's parts follow the chords by themselves.
        // (`span`: the beats each chord in the lists covers: 4, a bar each; 1, a beat each)
        // The chord names follow your own chord parts: in the sections named like `section`, where a part of yours
        // that plays chords (keys, pads: mostly three or more different notes at once) starts a chord on a beat, the
        // strip says that chord (a chords part over a pad over the rest). The same chord keeps its spelling. True: changed.
        bool nameChordsFromParts (int section, const std::vector<ArrangementPart>&);
        void followChords (int section, const std::vector<Chord>& before, const std::vector<Chord>& after, const juce::String& except,
                           double span = 4.0);
        // The section gets a pattern of its own (a copy of what it played): its name ("Chorus 3")
        juce::String makeDifferent (int section, const ArrangementPart&, const DrumNotes&);

        // A sound you said isn't in your library: out of every palette (the next choice takes its place, unlocked)
        void forgetSound (const Catalog&, const juce::String& key);
        // A favorite put on a card (USE IT): it becomes the card's sound, locked. False when there's no such card.
        bool putSound (const Catalog&, int sound, const juce::String& role);

        juce::String savedAs;                         // the saved song (FAVORITES) this one was saved as or opened from
        juce::StringArray coachDismissed;             // COACH MY SONG's tips you said you meant (I MEANT THAT), by id
        // ARRANGE's playback: each track's M (muted) and S (soloed), by part role, and LOOP (from / to, in beats)
        juce::StringArray mutedParts, soloedParts;
        bool looping = false;
        double loopFrom = 0.0, loopTo = 0.0;

        SongBrief makeBrief() const;                  // the description, with the form's choices on top
        // Parts you added (ARRANGE's + ADD PART): their names and kinds, saved with the song; every palette has them
        struct AddedPart { juce::String role, kind; };
        std::vector<AddedPart> addedParts;
        std::vector<PartSpec> addedSpecs() const;
        // Adds a part of this kind ("Lead": "Lead 2" when there's a Lead) to every palette, with sounds from the
        // library; the map keeps everything you did (the new part plays nowhere yet). Returns its name ("" none).
        juce::String addPart (const Catalog&, const juce::String& kind);
        void removePart (const Catalog&, const juce::String& role);   // one you added
        // Any part: one you added goes; one of the style's is left out of every palette (saved; NEW PALETTES too) until
        // you bring it back. Your notes for it are kept (back with it). False: it's the only part left.
        juce::StringArray deletedParts;
        bool deletePart (const Catalog&, const juce::String& role);
        void bringBackPart (const Catalog&, const juce::String& role);
        PaletteOptions paletteOptions (int count, juce::uint32 s) const;   // the palettes' options: your added and deleted parts
        void keepArrangement (const Catalog&);        // (the parts changed: the map is theirs now, kept as it is)
        void find (const Catalog&);                   // fresh palettes for the form
        void newPalettes (const Catalog&);            // new takes; locked parts of the current palette stay
        Palette* currentPalette()                     { return current >= 0 && current < (int) palettes.size() ? &palettes[(size_t) current] : nullptr; }

        std::unique_ptr<juce::XmlElement> toXml() const;
        void fromXml (const juce::XmlElement&);       // the palettes come back when restore() gets a catalog
        bool needsRestore() const                     { return pending != nullptr; }
        void restore (const Catalog&);
        void moveTo (const Catalog&);                 // the library was read again: find the same sounds in the new one

    private:
        std::unique_ptr<juce::XmlElement> pending;
    };
}
