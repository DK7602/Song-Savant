// Song Savant - hearing the parts before you drag them: the sketch player. It plays the starter parts (an 8-bar loop)
// or the whole arranged song with simple built-in sounds (synthesised drums, a bass, keys or guitar, a pad, a lead),
// so you hear the idea straight away. Inside a DAW it follows the DAW: its tempo, and its play button and position.
#pragma once

#include "Arrangement.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <deque>
#include <memory>

namespace ss
{
    struct SketchNote
    {
        double start = 0.0, length = 0.0;    // in beats from the start
        int note = 60, velocity = 100;
        int part = 0;                         // index into SketchSong::parts
    };

    struct SketchPart
    {
        juce::String name;                    // "Bass - Warm Analog Bass"
        PartType type = PartType::none;
        Kind instrument = Kind::other;
        juce::String role;                    // "Bass": the card it comes from
    };

    struct SketchSong
    {
        std::vector<SketchPart> parts;
        std::vector<SketchNote> notes;        // in order of start
        double lengthBeats = 32.0;
        double bpm = 120.0;
        bool loop = true;                     // the starter parts loop; the whole song plays once
    };

    // The starter parts, one 8-bar loop (what ALL PARTS drags), or the whole song (what WHOLE SONG drags), or one
    // section looped (the piano roll). Your own patterns play where you made them. The drums are played on General MIDI
    // notes, which is what the sketch's drum sounds follow.
    SketchSong sketchOfParts (const PartsPlan&, const std::vector<ArrangementPart>&, const Arrangement* = nullptr, const PatternBook* = nullptr);
    SketchSong sketchOfSong (const PartsPlan&, const Arrangement&, const std::vector<ArrangementPart>&, const PatternBook* = nullptr);
    SketchSong sketchOfSection (const PartsPlan&, const Arrangement&, int section, const std::vector<ArrangementPart>&,
                                const PatternBook*, const std::vector<PatternNote>* editing = nullptr, const juce::String& editingRole = {});

    class SketchPlayer
    {
    public:
        SketchPlayer();
        ~SketchPlayer();
        void prepare (double sampleRate);

        // ---- the message thread
        void setSong (std::shared_ptr<const SketchSong>);    // takes over at the next block; what's sounding carries on
        // From `fromBeat` (the start, or where the playhead is); inside a DAW that's playing, along with the DAW. Playing
        // already: it jumps there (notes held across that point sound from there on). `countIn` beats of the metronome
        // first (RECORD's count-in): the position runs from -countIn up to `fromBeat`, and nothing else plays until then.
        void play (double fromBeat = 0.0, double countIn = 0.0);
        void stop();
        // One part on its own (an index into SketchSong::parts), or every part (-1). Changes as it plays, in time.
        void setSolo (int part)               { solo = part; }
        // ARRANGE's M and S on each track (bits by part index): muted parts are silent; any soloed: only those play
        void setMix (juce::uint64 mutedParts, juce::uint64 soloedParts)   { muteMask = mutedParts; soloMask = soloedParts; }
        juce::uint64 getMutedParts() const    { return muteMask.load(); }     // (the tests)
        juce::uint64 getSoloedParts() const   { return soloMask.load(); }
        // LOOP on ARRANGE: playing from inside [from, to) beats, it goes round from `from` at `to` (from < 0: off)
        void setLoop (double from, double to) { loopFrom = from; loopTo = to; }
        int getSolo() const                   { return solo.load(); }
        bool isPlaying() const                { return armed.load(); }
        bool isFollowingHost() const          { return followingHost.load(); }   // the DAW is playing: it decides where
        // One note heard straight away, playing or not (a note placed in the piano roll, a key tapped on its keyboard)
        void preview (int note, int velocity, PartType, Kind instrument, double seconds = 0.45);
        double getPosition() const            { return position.load(); }   // beats into the song (-1: silent; below 0 in a count-in)
        double getLoopLength() const          { return loopLength.load(); }  // the loop's beats (0: not a loop)
        double getSamplesPerBeat() const      { return samplesPerBeat.load(); }
        std::atomic<float> volume { 0.8f };
        std::atomic<bool> metronome { false };    // METRONOME: a click on every beat while it plays (the first of the bar higher)

        // ---- your MIDI keyboard (the audio thread, from the processor's MIDI): notes held while the key is down
        void liveNoteOn (int note, int velocity, PartType, Kind, int sampleOffset);
        void liveNoteOff (int note);
        void liveSustain (bool down);                 // the sustain pedal: keys let go while it's down keep sounding
        void liveAllOff();
        int liveVoices() const;                       // (the tests) the keyboard's notes sounding

        // ---- the audio thread
        struct Host { bool known = false, playing = false; double ppq = 0.0, bpm = 0.0; };
        void process (juce::AudioBuffer<float>&, const Host&);

    private:
        struct Voice
        {
            bool active = false, drum = false, releasing = false, live = false, sustained = false;
            int note = 60, part = 0, gate = 0;
            PartType type = PartType::none;
            Kind instrument = Kind::other;
            float vel = 1.0f, env = 0.0f, lp = 0.0f, hpIn = 0.0f, hpOut = 0.0f;
            double phase = 0.0, phase2 = 0.0, freq = 440.0, t = 0.0;
            juce::uint32 seed = 1;
        };
        void startVoice (const SketchNote&, const SketchSong&, double lengthSamples, int offset);
        Voice* startVoice (int note, int velocity, int part, PartType, Kind, double lengthSamples, int offset);
        void render (juce::AudioBuffer<float>&, int from, int to);
        float toneSample (Voice&);
        float drumSample (Voice&);
        void release (Voice&);
        void releaseAll();
        void schedule (const SketchSong&, double from, double to, double samplesPerBeat, int blockLength);
        void chase (const SketchSong&, double at, double samplesPerBeat, int except, juce::uint64 only = ~(juce::uint64) 0);   // the notes already held at `at`
        bool heard (int part) const
        {
            const int s = solo.load();
            if (s >= 0 && s != part) return false;
            if (part < 0 || part >= 64) return true;
            const auto bit = (juce::uint64) 1 << part, so = soloMask.load();
            return so != 0 ? (so & bit) != 0 : (muteMask.load() & bit) == 0;
        }
        void processPart (juce::AudioBuffer<float>&, const Host&);

        double sampleRate = 44100.0;
        std::array<Voice, 64> voices;
        std::atomic<bool> armed { false }, restart { false }, followingHost { false };
        std::atomic<double> position { -1.0 }, startAt { 0.0 }, loopLength { 0.0 }, samplesPerBeat { 22050.0 };
        bool sustainDown = false;
        std::atomic<int> solo { -1 };
        std::atomic<juce::uint64> muteMask { 0 }, soloMask { 0 };
        juce::uint64 lastMute = 0, lastSoloMask = 0;
        std::atomic<double> loopFrom { -1.0 }, loopTo { -1.0 };
        int lastSolo = -1;
        bool ownRunning = false, wasFollowing = false, wasSounding = false;
        double ownPos = 0.0, expectedPos = -1.0;
        juce::SpinLock songLock;
        const SketchSong* song = nullptr;                    // the song to play (set on the message thread)
        const SketchSong* cachedSong = nullptr;              // what the audio thread plays
        std::deque<std::shared_ptr<const SketchSong>> keep;  // the current song and the last few: the audio thread may
                                                             // still be reading one it picked up a moment ago
        struct Preview { int note = 60, velocity = 100; PartType type = PartType::none; Kind instrument = Kind::other; double seconds = 0.4; };
        std::array<Preview, 32> previews;                    // waiting to be heard: written by the message thread,
        juce::AbstractFifo previewFifo { 32 };               // read by the audio thread
    };
}
