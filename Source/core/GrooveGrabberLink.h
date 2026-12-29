// Song Savant - working with Groove Grabber, both ways:
//   SEND TO GROOVE GRABBER writes the song (description, genre, style, decade, key, tempo, the arrangement's sections)
//   to Documents/Song Savant/Songs/<name>.sssong. Groove Grabber offers it on its BUILD page and in its IMPORT SONG menu,
//   and builds four kits for it from your own samples, tuned to the key.
//   The kits you save in Groove Grabber (Documents/Groove Grabber/Kits/<genre>/*.ggkit) are drum choices here, and the
//   starter drum parts play Groove Grabber's pads (General MIDI drums on 36..51, the 808 on 52, percussion on 53..55).
#pragma once

#include "SongSession.h"

namespace ss
{
    // ---- sending a song
    juce::File grooveGrabberSongsFolder();                 // Documents/Song Savant/Songs
    bool grooveGrabberInstalled();                         // its Documents folder is there
    juce::String songNameFor (const SongSession&);         // the Key Compass song's name, or a short name from the description
    // The words sent as the song's description: yours, with the tempo and key the parts are in when they don't say them
    // ("dark trap, moody, 142 BPM in F minor"), so Groove Grabber's YOUR SONG box shows them (1.24.5)
    // The key Groove Grabber gets (1.25.0): yours (the SONG page's Key or the words), else the key of the chords you
    // typed or picked, else Song Savant's pick. Spelled the way your chords are (Eb, not D#).
    std::pair<int, KeySpelling> keyForGrooveGrabber (const SongSession&);
    juce::String wordsForGrooveGrabber (const SongSession&);
    juce::var songForGrooveGrabber (const SongSession&, const juce::String& drums);
    juce::File sendToGrooveGrabber (const SongSession&, const juce::String& drums);   // the file written (none if it failed)

    // ---- kits saved in Groove Grabber (readGrooveGrabberKits and isGrooveGrabberKit are in Catalog.h)
    // Groove Grabber's pads; with a kit's sounds (`pads`, its ids), the piano roll's rows are that kit's own, in its order
    DrumNotes grooveGrabberDrums (const juce::StringArray& pads = {});
    // one kit file; songDescription: the description of the song Groove Grabber built it for
    std::optional<Sound> grooveGrabberKitFromFile (const juce::File&, juce::String* songDescription = nullptr);

    // ---- a kit you just saved comes back by itself
    juce::StringArray grooveGrabberKitFiles (const juce::File& kitsFolder);   // "path|saved": changes when a kit is saved or deleted
    Catalog withGrooveGrabberKits (const Catalog&, const juce::File& kitsFolder);   // the catalog with the kits read again
    // The newest kit saved since the last look (`before`) that was built for this song (same description, or saved
    // after the song was sent): its soundKey, or empty
    juce::String newKitForSong (const juce::File& kitsFolder, const juce::StringArray& before, const SongSession&, juce::Time sentAt = {});
    // Puts that kit on the drum card of every palette, locked; returns how many cards changed
    int putOnDrumCard (SongSession&, const Catalog&, const juce::String& key);
}
