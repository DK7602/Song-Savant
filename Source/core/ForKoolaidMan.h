// Song Savant - a saved song, ready for Koolaid Man (only when Koolaid Man is on this computer).
//
// SAVE SONG writes Documents/Song Savant/For Koolaid Man/<the song's id>/:
//   song.wav    the whole song from the sketch player, at the song's tempo, from bar 1
//   drums.wav   the drums alone (the same level as in song.wav, the same length)
//   map.json    the song's id and name, tempo, key, time signature, bars, the sections (name, start bar, bars, energy,
//               the drums' part) and every kick / snare / hat / 808 hit (bar and beat, both from 1)
// Koolaid Man's "Sync to Song Savant" lists these folders, loads the two WAVs, and puts a transition at every section
// change (into a chorus: up; out of one: down). Nothing here talks to the cloud.
#pragma once

#include "Arrangement.h"
#include "Catalog.h"
#include "SketchPlayer.h"
#include <juce_core/juce_core.h>
#include <optional>

namespace ss::koolaid
{
    bool isHere();                                // Koolaid Man is installed on this computer (ga::isInstalled ("km"))
    juce::File folder();                          // Documents/Song Savant/For Koolaid Man
    juce::File folderFor (const juce::String& songId);

    struct Export
    {
        juce::String songId, name;
        int key = -1;                             // PartsPlan::key (-1: none)
        KeySpelling keySpelling = KeySpelling::usual;   // and how it's spelled
        Arrangement arrangement;                  // the sections
        SketchSong song;                          // sketchOfSong: what the sketch player plays (its bpm is the song's)
    };

    int energyOf (const ArrangementSection&, const std::vector<SketchPart>&);   // 1 (nearly nothing) .. 5 (everything, full drums)
    juce::var mapOf (const Export&);              // what map.json holds
    // Renders both WAVs and writes the map (each file whole or not at all). Takes a few seconds for a long song: call it
    // off the message thread. Returns "" or what went wrong, in plain words.
    juce::String write (const Export&, double sampleRate = 44100.0);
    void rename (const juce::String& songId, const juce::String& newName);   // map.json's name, when the folder's there
    void remove (const juce::String& songId);                                // the song was deleted

    // A saved song (its .songsavant file), the way ARRANGE plays it (nothing when it has no palette yet)
    std::optional<Export> exportOf (const juce::File& songFile, const Catalog&);

    // Does it in the background, one song at a time (one for every Song Savant in this program: a
    // SharedResourcePointer). A song already waiting isn't added twice. Only when isHere().
    class Sender
    {
    public:
        Sender();
        ~Sender();                                // (waits for the song being written)
        void send (const juce::File& songFile, std::shared_ptr<const Catalog>);
        bool waitUntilDone (int milliseconds);    // (the tests)
        juce::String lastError() const;           // "" when the last one went well

    private:
        juce::ThreadPool pool;
        juce::CriticalSection lock;
        juce::StringArray waiting;
        juce::String error;
    };
}
