// Song Savant - the Grabber Audio Cloud (working away from home). No UI: the CLOUD panel (ui/CloudPanel) shows it.
//
// The home computer (with the sounds) puts the list of every sound it has in the cloud (kind "ss.library", a gzipped
// file). The laptop ("away") suggests sounds from that list, so a song made on the trip uses your real sounds at home;
// the ones the laptop doesn't have itself are marked "at home". Saved songs (My Songs) go up as "ss.song" and come
// down on the other computer into its My Songs, always with a backup copy first. Nothing about the cloud happens until
// it's turned on (ga::loadSettings().isOn()); it works offline and catches up.
#pragma once

#include "Catalog.h"
#include <grabber_cloud/grabber_cloud.h>
#include <juce_events/juce_events.h>
#include <map>
#include <memory>
#include <optional>

namespace ss::cloud
{
    // ---- the home computer's sound list
    // Every sound you own and haven't hidden (NOT IN MY LIBRARY), as JSON, gzipped (thousands of sounds: a few hundred KB)
    juce::MemoryBlock packLibrary (const Catalog&, const juce::String& computerName);
    struct HomeLibrary
    {
        std::vector<Sound> sounds;
        juce::String computer;                    // "Home PC"
        juce::Time made;
    };
    std::optional<HomeLibrary> unpackLibrary (const juce::MemoryBlock&);
    // The laptop's catalog: the home computer's sounds (so palettes suggest what you have at home); each one this
    // computer doesn't have too is marked atHome. Sounds only on the laptop aren't suggested (they wouldn't be at home).
    Catalog awayCatalog (const Catalog& here, const HomeLibrary&);

    // ---- songs: keeping My Songs and the cloud in step (a pure step, so the tests can check it)
    struct SongState                              // what this computer last knew of a song in the cloud
    {
        int rev = 0;
        juce::String hash;                        // its text's SHA-256 then (the file's, and the cloud's)
    };
    using SongStates = std::map<juce::String, SongState>;
    juce::String hashOf (const juce::String& text);

    struct SongPlan
    {
        std::vector<ga::Item> download;           // write into My Songs (new, or changed on the other computer)
        juce::StringArray upload;                 // song ids changed here (or new here): send them
        juce::StringArray keepBoth;               // changed on both: yours becomes "Name (this computer)", theirs comes down
        juce::StringArray removeHere;             // deleted on the other computer (and not changed here since)
    };
    // `cloud`: the cloud's songs (ga::Sync::items); `here`: id -> the file's text; `clashing`: ids waiting for the owner
    SongPlan planSongs (const std::vector<ga::Item>& cloud, const std::map<juce::String, juce::String>& here,
                        const SongStates&, const juce::StringArray& clashing);

    // ---- the link (one per program: juce::SharedResourcePointer<Link>)
    class Link
    {
    public:
        Link();
        ~Link();

        static bool isOn()                        { return ga::loadSettings().isOn(); }
        static bool isHome()                      { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::home; }
        static bool isAway()                      { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::away; }

        void start();                             // when the cloud is on: syncs now and every few minutes (more than once is fine)

        // Turning it on and off (they talk to the cloud: call them off the message thread). "" or what went wrong.
        juce::String turnOn (ga::Role, juce::String& codeOut);
        juce::String join (const juce::String& typedCode, ga::Role);
        void turnOff();                           // this computer only: the cloud keeps everything
        void setRole (ga::Role);

        // ---- songs (the message thread)
        void songSaved (const juce::File&);       // SAVE SONG, a rename, a restored backup
        void songDeleted (const juce::String& songId);   // (ask mysongs::songId before deleting the file)
        void keepInStep();                        // My Songs <-> the cloud (after every sync, and when asked)

        struct SongClash
        {
            juce::String id, name, otherComputer;
            juce::Time mine, theirs;
        };
        std::vector<SongClash> clashes();
        enum class Keep { mine, theirs, both };
        void keep (const juce::String& songId, Keep);

        // ---- the home list
        void publishLibrary (std::shared_ptr<const Catalog>);   // the home computer, after each read of the library (any thread)
        std::shared_ptr<const HomeLibrary> homeLibrary();      // away: the last one that came down (null: none yet)

        // ---- how it's going (for the panel)
        void syncNow()                            { sync.syncSoon(); }
        juce::String lastError() const            { return sync.lastError(); }
        juce::int64 lastSynced() const            { return sync.lastSynced(); }
        int waiting() const                       { return sync.waiting(); }
        std::vector<ga::Item> computers() const   { return sync.items ("device"); }
        juce::String computerName (const juce::String& deviceId) const;

        // Something changed (a sync finished, a song came down, a clash, the home list): on the message thread
        struct Listener
        {
            virtual ~Listener() = default;
            virtual void cloudChanged() {}
            virtual void homeLibraryChanged() {}
            virtual void songArrived (const juce::File&) {}     // the cloud wrote a song into My Songs (new or newer)
            virtual void songRemoved (const juce::String&) {}   // the cloud took one away (deleted on the other computer): its id
        };
        void addListener (Listener* l)            { listeners.add (l); }
        void removeListener (Listener* l)         { listeners.remove (l); }

        ga::Sync sync { "ss", { "ss" } };

    private:
        juce::ListenerList<Listener> listeners;
        juce::CriticalSection libraryLock;
        std::shared_ptr<const HomeLibrary> library;
        juce::String libraryHash;
        juce::CriticalSection publishLock;
        bool started = false;

        juce::File stateFile() const              { return sync.folder().getChildFile ("songs.json"); }
        SongStates loadStates (const juce::String& account) const;
        void storeStates (const SongStates&, const juce::String& account) const;
        void fetchLibrary();                      // (the sync thread) a newer home list: download it
        void changedOnSyncThread();
        void uploadSong (const juce::String& id, const juce::File&, SongStates&);
        juce::File writeSong (const ga::Item&, const juce::File& over);     // (tells the listeners)
        juce::File writeSongFile (const ga::Item&, const juce::File& over);
        JUCE_DECLARE_WEAK_REFERENCEABLE (Link)
        JUCE_DECLARE_NON_COPYABLE (Link)
    };
}
