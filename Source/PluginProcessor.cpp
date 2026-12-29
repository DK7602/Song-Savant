#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "core/Paths.h"
#include "core/DrumLanes.h"
#include <grabber_cloud/grabber_cloud.h>

namespace
{
    // "Only what you have": the other Grabber Audio apps see Song Savant is on this computer (the app or the plug-in)
    void markSongSavantInstalled (juce::AudioProcessor::WrapperType type)
    {
        auto format = ga::Format::standalone;
        auto file = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        if (type != juce::AudioProcessor::wrapperType_Standalone && type != juce::AudioProcessor::wrapperType_Undefined)
        {
            format = type == juce::AudioProcessor::wrapperType_AudioUnit ? ga::Format::au
                   : type == juce::AudioProcessor::wrapperType_LV2 ? ga::Format::lv2 : ga::Format::vst3;
            // the plug-in's own file, or the bundle (Song Savant.vst3) it's inside
            file = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            for (auto f = file; f.getParentDirectory() != f; f = f.getParentDirectory())
                if (f.hasFileExtension ("vst3;component;lv2")) { file = f; break; }
        }
        if (type == juce::AudioProcessor::wrapperType_Undefined) return;      // (the tests: not an app or a plug-in)
        ga::markInstalled (ga::apps::songSavant, SS_VERSION, format, file);
    }
}

SongSavantProcessor::SongSavantProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    locationProvider = [] { return ss::SystemLocations::forThisComputer(); };
    markSongSavantInstalled (wrapperType);
    setKeyboardPart (ss::PartType::chords, ss::Kind::piano);

    // away (the laptop): suggest from the home computer's list; at home: send the list to the cloud after each read
    auto* link = &cloud.get();
    catalog.finish = [link] (const ss::Catalog& here)
    {
        if (ss::cloud::Link::isAway())
            if (auto home = link->homeLibrary(); home != nullptr && ! home->sounds.empty())
                return ss::cloud::awayCatalog (here, *home);
        return here;
    };
    catalog.onBuilt = [link] (std::shared_ptr<const ss::Catalog> c) { link->publishLibrary (c); };
    cloud->addListener (this);
    cloud->start();
}

SongSavantProcessor::~SongSavantProcessor()
{
    cloud->removeListener (this);
    // (the catalog's thread may still be finishing: it stops before `cloud` goes, which its `finish` uses)
}

//==============================================================================
void SongSavantProcessor::setKeyboardPart (ss::PartType type, ss::Kind kind, const ss::DrumNotes* kit)
{
    // the drums: each key plays the drum the kit has there (its own notes first, then its layout), on the sketch's drums
    const auto gm = ss::generalMidiDrums();
    for (int n = 0; n < 128; ++n)
    {
        juce::String lane;
        if (kit != nullptr)
            for (auto& [id, note] : kit->notes)
                if (note == n && ss::laneNote (id) >= 0) { lane = id; break; }
        if (lane.isEmpty()) lane = ss::laneForNote (n, kit != nullptr ? kit->source : juce::String ("General MIDI"));
        const int row = ss::laneNote (lane);
        drumLane[(size_t) n] = row;
        int sound = row < 0 ? -1 : gm.note (lane) >= 0 ? gm.note (lane) : row;
        if (row >= 100)             // a Groove Grabber kit's second sounds and FX (1.25.0): the sketch plays their first sound
        {
            const auto played = ss::drumsFromLanes ({ { 0.0, 0.25, row, 100 } }, gm);
            sound = played.empty() ? -1 : played.front().note;
        }
        drumSound[(size_t) n] = sound;
    }
    keyKind = (int) kind;
    keyType = (int) type;
}

void SongSavantProcessor::keyboardEvent (const juce::MidiMessage& m, int offset)
{
    const auto type = (ss::PartType) keyType.load();
    const bool drums = type == ss::PartType::drums;
    auto push = [this, offset] (int note, int velocity)
    {
        // where the sketch is at this note: the start of this block (where the last one ended), and the offset in it
        KeyEvent e { note, velocity, -1000.0 };
        if (sketch.isPlaying())
        {
            const double spb = juce::jmax (1.0, sketch.getSamplesPerBeat()), loop = sketch.getLoopLength();
            e.beat = sketch.getPosition() + (double) offset / spb;
            if (loop > 0.0 && e.beat >= loop) e.beat = std::fmod (e.beat, loop);
        }
        const auto scope = keyFifo.write (1);
        if (scope.blockSize1 > 0) keyEvents[(size_t) scope.startIndex1] = e;
        else if (scope.blockSize2 > 0) keyEvents[(size_t) scope.startIndex2] = e;
    };
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        if (! drums) sketch.liveNoteOn (n, m.getVelocity(), type, (ss::Kind) keyKind.load(), offset);
        else if (const int d = drumSound[(size_t) n].load(); d >= 0) sketch.liveNoteOn (d, m.getVelocity(), type, ss::Kind::drums, offset);
        ++keyActivity;
        push (n, juce::jmax (1, (int) m.getVelocity()));
    }
    else if (m.isNoteOff())
    {
        if (! drums) sketch.liveNoteOff (m.getNoteNumber());
        push (m.getNoteNumber(), 0);
    }
    else if (m.isSustainPedalOn())  sketch.liveSustain (true);
    else if (m.isSustainPedalOff()) sketch.liveSustain (false);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) sketch.liveAllOff();
}

bool SongSavantProcessor::nextKeyEvent (KeyEvent& e)
{
    const auto scope = keyFifo.read (1);
    if (scope.blockSize1 > 0) { e = keyEvents[(size_t) scope.startIndex1]; return true; }
    if (scope.blockSize2 > 0) { e = keyEvents[(size_t) scope.startIndex2]; return true; }
    return false;
}

void SongSavantProcessor::playSection (double countIn, double from)
{
    sketchMode = SketchMode::section;
    sketch.setSong (sectionSketch);
    applySolo();
    sketch.play (juce::jmax (0.0, from), countIn);
}

void SongSavantProcessor::setMetronome (bool on)
{
    sketch.metronome = on;
}

void SongSavantProcessor::startScan()
{
    auto loc = locationProvider();
    loc.extraFolders = extraFolders;
    scan.start (loc);
}

juce::String SongSavantProcessor::dawName() const
{
    if (wrapperType != wrapperType_Standalone && wrapperType != wrapperType_Undefined)
    {
        const juce::PluginHostType host;
        if (host.isCubase())        return "Cubase";
        if (host.isNuendo())        return "Nuendo";
        if (host.isStudioOne())     return "Studio One";
        if (host.isReaper())        return "REAPER";
        if (host.isFruityLoops())   return "FL Studio";
        if (host.isAbletonLive())   return "Ableton Live";
        if (host.isBitwigStudio())  return "Bitwig Studio";
        if (host.isSonar())         return "Cakewalk";
        if (host.isLogic())         return "Logic Pro";
        return host.getHostDescription();
    }
    // the app on its own: the DAW installed on this computer
    if (locationProvider && ! locationProvider().cubaseInstalls.isEmpty()) return "Cubase";
    return {};
}

void SongSavantProcessor::startCatalog()
{
    catalog.start (locationProvider());
}

juce::String SongSavantProcessor::reportText() const
{
    auto r = scan.result();
    return r != nullptr ? ss::buildReport (*r, scan.locations()) : juce::String();
}

juce::File SongSavantProcessor::saveReport()
{
    const auto text = reportText();
    if (text.isEmpty()) return {};
    auto f = ss::paths::reportFile();
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (text) ? f : juce::File();
}

bool SongSavantProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SongSavantProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    for (const auto meta : midi) keyboardEvent (meta.getMessage(), meta.samplePosition);   // a MIDI keyboard
    midi.clear();
    // inside a DAW: its tempo, and whether it's playing and where
    ss::SketchPlayer::Host host;
    if (isInDaw())
        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
            {
                if (const auto bpm = pos->getBpm())
                {
                    host.known = true;
                    host.bpm = *bpm;
                    hostBpm = *bpm;
                }
                if (const auto ppq = pos->getPpqPosition()) host.ppq = *ppq;
                host.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            }
    sketch.process (buffer, host);
}

void SongSavantProcessor::playSketch (SketchMode m)
{
    sketchMode = m;
    sketch.setSong (sketchFor (m));
    applySolo();
    sketch.play (m == SketchMode::song ? juce::jlimit (0.0, songLength(), songCursor) : 0.0);
}

void SongSavantProcessor::updateSketch (SketchMode m, std::shared_ptr<const ss::SketchSong> s)
{
    sketchFor (m) = s;
    if (m == sketchMode)
    {
        sketch.setSong (std::move (s));
        applySolo();
    }
}

namespace
{
    int partIndex (const ss::SketchSong* s, const juce::String& role)
    {
        if (s != nullptr)
            for (size_t i = 0; i < s->parts.size(); ++i)
                if (s->parts[i].role == role) return (int) i;
        return -1;
    }
}

bool SongSavantProcessor::sketchHasPart (const juce::String& role) const
{
    return role.isNotEmpty() && partIndex (loopSketch.get(), role) >= 0;
}

bool SongSavantProcessor::setSketchSolo (const juce::String& role)
{
    if (role.isNotEmpty() && ! sketchHasPart (role)) return false;
    soloRole = role;
    applySolo();
    return true;
}

void SongSavantProcessor::applySolo()
{
    // only the Song page plays one part on its own; the whole song always plays every part
    int i = -1;
    if (sketchMode == SketchMode::loop && soloRole.isNotEmpty())
    {
        i = partIndex (loopSketch.get(), soloRole);
        if (i < 0) soloRole.clear();             // that card has no part now (a new palette): every part
    }
    if (sketchMode == SketchMode::section && sectionSolo.isNotEmpty())
        i = partIndex (sectionSketch.get(), sectionSolo);
    sketch.setSolo (i);
    // ARRANGE's M and S on each track: the whole song, and the piano roll WITH THE BAND (ALONE plays just its part);
    // then the whole song's LOOP
    juce::uint64 muted = 0, soloed = 0;
    const ss::SketchSong* mixed = sketchMode == SketchMode::song ? songSketch.get()
                                : sketchMode == SketchMode::section && sectionSolo.isEmpty() ? sectionSketch.get() : nullptr;
    if (mixed != nullptr)
    {
        for (auto& r : song.mutedParts) if (const int p = partIndex (mixed, r); p >= 0 && p < 64) muted |= (juce::uint64) 1 << p;
        for (auto& r : song.soloedParts) if (const int p = partIndex (mixed, r); p >= 0 && p < 64) soloed |= (juce::uint64) 1 << p;
    }
    sketch.setMix (muted, soloed);
    if (sketchMode == SketchMode::song && song.looping && song.loopTo > song.loopFrom) sketch.setLoop (song.loopFrom, song.loopTo);
    else if (sketchMode == SketchMode::section && sectionLoopFrom >= 0.0 && sectionLoopTo > sectionLoopFrom) sketch.setLoop (sectionLoopFrom, sectionLoopTo);
    else sketch.setLoop (-1.0, -1.0);
}

void SongSavantProcessor::songPlay()
{
    if (songCursor >= songLength() - 1.0e-6) songCursor = 0.0;      // at the end: from the top
    if (song.looping && song.loopTo > song.loopFrom && (songCursor < song.loopFrom || songCursor >= song.loopTo))
        songCursor = song.loopFrom;                                  // LOOP: from the loop's start
    playSketch (SketchMode::song);
}

void SongSavantProcessor::songPause()
{
    if (! isSketchPlaying (SketchMode::song)) return;
    songCursor = juce::jlimit (0.0, songLength(), songPosition());
    sketch.stop();
}

void SongSavantProcessor::songMoveTo (double beats)
{
    songCursor = juce::jlimit (0.0, songLength(), beats);
    if (isSketchPlaying (SketchMode::song) && ! sketch.isFollowingHost())
    {
        if (songCursor >= songLength()) sketch.stop();             // to the end while it plays: the song's over
        else sketch.play (songCursor);
    }
}

void SongSavantProcessor::songStep (int direction)
{
    const double bar = songPosition() / 4.0;
    double to = std::floor (bar + 1.0e-6);
    if (direction > 0) to += 1.0;
    else if (bar - to < 0.25) to -= 1.0;           // just past a bar line (or on it): the bar before
    songMoveTo (juce::jmax (0.0, to) * 4.0);
}

double SongSavantProcessor::songPosition() const
{
    if (isSketchPlaying (SketchMode::song))
        if (const double p = sketch.getPosition(); p >= 0.0) return juce::jmin (p, songLength());
    return juce::jlimit (0.0, songLength(), songCursor);
}

juce::AudioProcessorEditor* SongSavantProcessor::createEditor()   { return new SongSavantEditor (*this); }

void SongSavantProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement x ("SongSavant");
    x.setAttribute ("version", SS_VERSION);
    x.setAttribute ("page", page);
    x.addChildElement (song.toXml().release());
    // kept by their drive, not its letter (a folder on the SanDisk is found as E: at home and D: on the laptop)
    for (auto& f : extraFolders)
        x.createNewChildElement ("ExtraFolder")->setAttribute ("path", ga::toPortable (f));
    for (auto& p : extraFoldersNotHere)
        x.createNewChildElement ("ExtraFolder")->setAttribute ("path", p);
    copyXmlToBinary (x, dest);
}

void SongSavantProcessor::setStateInformation (const void* data, int size)
{
    auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName ("SongSavant")) return;
    page = juce::jlimit (0, 6, x->getIntAttribute ("page", 0));
    if (auto* s = x->getChildByName ("Song")) song.fromXml (*s);
    // (projects saved before 1.0.2 also hold the drag test's answers, "DragTests": no longer used)
    extraFolders.clear();
    extraFoldersNotHere.clear();
    for (auto* e : x->getChildWithTagNameIterator ("ExtraFolder"))
    {
        const auto stored = ga::upgradePath (e->getStringAttribute ("path"));
        const auto found = ga::fromPortable (stored);
        if (found.connected && found.file.isDirectory()) extraFolders.addIfNotAlreadyThere (found.file);
        else if (ga::isPortable (stored) && ! found.connected) extraFoldersNotHere.addIfNotAlreadyThere (stored);   // (its drive isn't plugged in: kept)
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()   { return new SongSavantProcessor(); }
