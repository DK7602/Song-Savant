// Song Savant - the catalog: every sound you own, from every library Song Savant can read, in one list.
//   Steinberg (HALion, HALion Sonic, Retrologue, Padshop, Groove Agent, Drum Machine): MediaBay's database
//   Arturia (Analog Lab): Arturia's preset database (presets you'd have to buy are marked, never suggested)
//   Cymatics: the preset files in each plug-in's folder (names and folders only, so the kind is a guess)
//   Your own .vstpreset files, when MediaBay isn't there to list them
#pragma once

#include "SoundKinds.h"
#include "SystemLocations.h"
#include <atomic>
#include <set>
#include <vector>

namespace ss
{
    struct Sound
    {
        juce::String name;            // exactly as the instrument shows it (what you search for)
        juce::String instrument;      // the plug-in that plays it: "HALion Sonic", "Retrologue", "Analog Lab V"
        juce::String library;         // "Iconica Sketch", "Retrologue 2", "Factory"
        juce::String origin;          // more about where it comes from: Arturia's synth ("Prophet V3")
        juce::String source;          // "MediaBay", "Arturia", "Cymatics", "Preset file"
        Kind kind = Kind::other;
        juce::String detail;          // a finer kind: "E. Piano", "Synth Bass", "Evolving Pad"
        juce::StringArray styles;     // Pop, Country, 80s, Ambient...
        juce::StringArray character;  // Warm, Bright, Analog, Soft...
        juce::String description;
        int rating = 0;               // 0..5
        bool owned = true;            // false: you'd have to buy it (Arturia "buy")
        bool yours = false;           // a preset you saved yourself
        bool guessed = false;         // its kind was guessed from its name
        bool atHome = false;          // away (the laptop): from the home computer's list, and not on this computer
        juce::String location;        // file path or MediaBay address, for reference
        juce::StringArray pads;       // a Groove Grabber kit: the sounds it has, by Groove Grabber's ids ("kick", "kick2", "perc1"...)
        juce::String searchText;      // everything above in lower case, words separated by single spaces, for searching
        juce::String stylesText;      // the styles in lower case
    };

    struct CatalogSource
    {
        juce::String name;            // "Steinberg (MediaBay)"
        juce::File file;
        int sounds = 0, notOwned = 0;
        int leftOut = 0;              // listed by the maker but not playable here (old instruments, missing files)
        juce::String problem;         // why it couldn't be read, if it couldn't
    };

    struct Catalog
    {
        std::vector<Sound> sounds;    // sorted by kind, then name
        std::vector<CatalogSource> sources;
        juce::Time built;
        double seconds = 0;

        juce::StringArray instruments() const;   // every instrument that has sounds, by name
        int count (Kind, bool ownedOnly = true) const;
    };

    // The libraries one at a time (also used by the tests)
    void prepareForSearch (Sound&);    // fills searchText and stylesText (done by every reader)

    std::vector<Sound> readMediaBay (const juce::File& db, juce::String& problem);
    // Analog Lab's presets. Leaves out ones your Analog Lab can't play: presets for instruments Analog Lab no longer has
    // (the old Prophet V3, also inside layered presets) and, when the preset files can be found at all, ones whose file
    // is missing. leftOut says how many.
    std::vector<Sound> readArturia (const juce::File& db, juce::String& problem, int* leftOut = nullptr);

    // Arturia instruments still in the database but gone from Analog Lab (replaced by newer ones)
    const juce::StringArray& retiredArturiaInstruments();
    const juce::StringArray& retiredArturiaPresets();      // single presets Analog Lab V dropped ("Smoker")
    std::vector<Sound> readCymatics (const juce::Array<juce::File>& roots);
    // The kits you saved in Groove Grabber (Documents/Groove Grabber/Kits/<genre>/*.ggkit), as drum kits (GrooveGrabberLink.cpp)
    std::vector<Sound> readGrooveGrabberKits (const juce::File& kitsFolder);
    bool isGrooveGrabberKit (const Sound&);
    std::vector<Sound> readPresetFiles (const SystemLocations&);

    Catalog buildCatalog (const SystemLocations&, const std::atomic<bool>& cancel);

    // Finding sounds: every word must appear somewhere (name, instrument, library, kind, tags, description)
    struct SoundFilter
    {
        juce::String text;
        std::set<Kind> kinds;         // empty = every kind
        juce::String instrument;      // empty = every instrument
        bool ownedOnly = true;
        bool yoursOnly = false;
    };
    std::vector<int> findSounds (const Catalog&, const SoundFilter&, int limit = 5000);   // indexes into sounds

    // What to do in Cubase (or another DAW) to load it, in plain words
    juce::String howToLoad (const Sound&);

    // Where to paste a copied name: "MediaBay's search (All Media)", "Analog Lab's search", "Cymatics Plinko's preset list"
    juce::String whereToPaste (const Sound&);
    juce::String nameToCopy (const Sound&);     // the preset name, or for a plug-in the name your DAW lists it under
}
