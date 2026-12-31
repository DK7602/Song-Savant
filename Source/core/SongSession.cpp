#include "SongSession.h"
#include "DrumLanes.h"
#include "PatternEdit.h"
#include <set>

namespace ss
{
    SongBrief SongSession::makeBrief() const
    {
        std::optional<Genre> g;
        if (form.genre >= 0 && form.genre < numGenres) g = (Genre) form.genre;
        auto b = readBrief (form.description, g, form.styleId);
        if (form.key >= 0) { b.key = form.key; b.keySpelling = form.keySpelling; }
        if (form.bpm > 0) b.bpm = form.bpm;
        else if (hostBpm > 0) b.bpm = hostBpm;          // inside a DAW: its tempo, unless the BPM box says otherwise
        return b;
    }

    void SongSession::find (const Catalog& c)
    {
        brief = makeBrief();
        seed = 1;
        partsSeed = 1;
        palettes = makePalettes (c, brief, paletteOptions (3, seed));
        current = 0;
        pending.reset();
    }

    std::vector<PartSpec> SongSession::addedSpecs() const
    {
        const auto b = makeBrief();
        std::vector<PartSpec> out;
        for (auto& a : addedParts) out.push_back (addedPartSpec (b, a.kind, a.role));
        return out;
    }

    juce::String SongSession::addPart (const Catalog& c, const juce::String& kind)
    {
        if (palettes.empty() || ! addablePartKinds().contains (kind)) return {};
        // a name no part has yet
        auto taken = [this] (const juce::String& r)
        {
            for (auto& p : palettes) for (auto& s : p.slots) if (s.part.role.equalsIgnoreCase (r)) return true;
            return false;
        };
        juce::String role = kind;
        for (int n = 2; taken (role); ++n) role = kind + " " + juce::String (n);
        const auto spec = addedPartSpec (makeBrief(), kind, role);
        // its sounds, a take for each palette
        const auto more = makePalettes (c, makeBrief(), { (int) palettes.size(), 6, seed, { spec }, true });
        for (size_t i = 0; i < palettes.size() && i < more.size(); ++i)
            if (! more[i].slots.empty()) palettes[i].slots.push_back (more[i].slots.front());
        addedParts.push_back ({ role, kind });
        keepArrangement (c);
        return role;
    }

    PaletteOptions SongSession::paletteOptions (int count, juce::uint32 s) const
    {
        PaletteOptions o;
        o.palettes = count;
        o.alternatives = 6;
        o.seed = s;
        o.extraParts = addedSpecs();
        o.dropRoles = deletedParts;
        return o;
    }

    bool SongSession::deletePart (const Catalog& c, const juce::String& role)
    {
        auto* pal = currentPalette();
        if (pal == nullptr || pal->slots.size() <= 1) return false;
        bool there = false;
        for (auto& sl : pal->slots) there = there || sl.part.role == role;
        if (! there) return false;
        for (auto& a : addedParts)
            if (a.role == role) { removePart (c, role); return true; }
        deletedParts.addIfNotAlreadyThere (role);
        for (auto& p : palettes)
            p.slots.erase (std::remove_if (p.slots.begin(), p.slots.end(), [&role] (const PaletteSlot& sl) { return sl.part.role == role; }), p.slots.end());
        for (auto& sec : arrangement.sections) sec.play.erase (role);
        mutedParts.removeString (role);
        soloedParts.removeString (role);
        keepArrangement (c);
        return true;
    }

    void SongSession::bringBackPart (const Catalog& c, const juce::String& role)
    {
        if (! deletedParts.contains (role) || palettes.empty()) return;
        deletedParts.removeString (role);
        const auto b = makeBrief();
        const auto band = partsFor (b);
        for (size_t i = 0; i < band.size(); ++i)
        {
            if (band[i].role != role) continue;
            auto o = paletteOptions ((int) palettes.size(), seed);
            o.extraParts = { band[i] };
            o.onlyExtraParts = true;
            o.dropRoles.clear();
            const auto more = makePalettes (c, b, o);
            for (size_t k = 0; k < palettes.size() && k < more.size(); ++k)
            {
                if (more[k].slots.empty()) continue;
                // back in its place among the style's parts
                auto& slots = palettes[k].slots;
                size_t at = 0;
                for (size_t j = 0; j < i; ++j)
                    for (size_t q = 0; q < slots.size(); ++q) if (slots[q].part.role == band[j].role) at = juce::jmax (at, q + 1);
                slots.insert (slots.begin() + (long) juce::jmin (at, slots.size()), more[k].slots.front());
            }
            break;
        }
        keepArrangement (c);
    }

    void SongSession::removePart (const Catalog& c, const juce::String& role)
    {
        const auto before = addedParts.size();
        addedParts.erase (std::remove_if (addedParts.begin(), addedParts.end(), [&role] (const AddedPart& a) { return a.role == role; }), addedParts.end());
        if (addedParts.size() == before) return;
        for (auto& p : palettes)
            p.slots.erase (std::remove_if (p.slots.begin(), p.slots.end(), [&role] (const PaletteSlot& s) { return s.part.role == role; }), p.slots.end());
        for (auto& s : arrangement.sections) s.play.erase (role);
        keepArrangement (c);
    }

    void SongSession::keepArrangement (const Catalog& c)
    {
        // the parts changed, the map stays: it's made for these parts now (both the map and the one put aside)
        auto* pal = currentPalette();
        if (pal == nullptr) return;
        const auto parts = arrangementParts (*pal, &c);
        auto fix = [this, &parts] (Arrangement& a)
        {
            if (a.empty()) return;
            auto shape = a.shape;
            if (shape == SongShape::keyCompass && form.sections.isEmpty()) shape = SongShape::full;
            a.signature = arrangementSignature (makeBrief(), parts, keyCompassShape(), shape);
        };
        fix (arrangement);
        fix (arrangementAside);
    }

    void SongSession::newPalettes (const Catalog& c)
    {
        brief = makeBrief();
        std::vector<PaletteSlot> keep;
        if (auto* p = currentPalette())
            for (auto& s : p->slots)
                if (s.locked) keep.push_back (s);
        ++seed;
        palettes = makePalettes (c, brief, paletteOptions (3, seed), keep);
        current = 0;
    }

    void SongSession::forgetSound (const Catalog& c, const juce::String& key)
    {
        auto isIt = [&c, &key] (const Pick& x)
        {
            return x.isValid() && x.sound < (int) c.sounds.size() && soundKey (c.sounds[(size_t) x.sound]) == key;
        };
        for (auto& p : palettes)
            for (auto& slot : p.slots)
            {
                std::vector<Pick> all;
                if (slot.pick.isValid()) all.push_back (slot.pick);
                for (auto& a : slot.alternatives) all.push_back (a);
                const bool wasCurrent = isIt (slot.current());
                std::vector<Pick> keep;
                int choice = 0;
                for (int i = 0; i < (int) all.size(); ++i)
                {
                    if (i == slot.choice) choice = (int) keep.size();     // (the one after it, when it goes)
                    if (! isIt (all[(size_t) i])) keep.push_back (all[(size_t) i]);
                }
                if (keep.size() == all.size()) continue;
                if (wasCurrent) { slot.locked = false; slot.keepKey.clear(); }
                slot.pick = keep.empty() ? Pick() : keep.front();
                slot.alternatives.assign (keep.empty() ? keep.end() : keep.begin() + 1, keep.end());
                slot.choice = keep.empty() ? 0 : juce::jlimit (0, (int) keep.size() - 1, choice);
            }
    }

    bool SongSession::putSound (const Catalog& c, int sound, const juce::String& role)
    {
        auto* pal = currentPalette();
        if (pal == nullptr || sound < 0 || sound >= (int) c.sounds.size()) return false;
        for (auto& slot : pal->slots)
        {
            if (slot.part.role != role) continue;
            // already one of its choices: that one; otherwise first among them
            int at = -1;
            if (slot.pick.sound == sound) at = 0;
            for (size_t i = 0; i < slot.alternatives.size() && at < 0; ++i)
                if (slot.alternatives[i].sound == sound) at = (int) i + 1;
            if (at < 0)
            {
                Pick pk;
                pk.sound = sound;
                juce::StringArray why;
                pk.score = scoreSound (c.sounds[(size_t) sound], slot.part, brief, &why);
                pk.reasons = why;
                pk.reasons.insert (0, "One of your favorites");
                if (! slot.pick.isValid()) { slot.pick = pk; at = 0; }
                else { slot.alternatives.insert (slot.alternatives.begin(), pk); at = 1; }
            }
            slot.choice = at;
            slot.locked = true;
            slot.keepKey = soundKey (c.sounds[(size_t) sound]);
            return true;
        }
        return false;
    }

    void SongSession::resetArrangement (const std::vector<ArrangementPart>& parts)
    {
        auto shape = songShape;
        if (shape == SongShape::keyCompass && form.sections.isEmpty()) shape = SongShape::full;
        arrangement = makeArrangement (partsPlan(), parts, keyCompassShape(), shape);
        arrangement.signature = arrangementSignature (makeBrief(), parts, keyCompassShape(), shape);
    }

    void SongSession::updateArrangement (const std::vector<ArrangementPart>& parts)
    {
        auto shape = songShape;
        if (shape == SongShape::keyCompass && form.sections.isEmpty()) shape = SongShape::full;
        if (arrangement.empty() || arrangement.signature != arrangementSignature (makeBrief(), parts, keyCompassShape(), shape))
            resetArrangement (parts);
    }

    //==============================================================================
    void SongSession::setSongShape (SongShape shape)
    {
        if (shape == songShape) return;
        if ((shape == SongShape::blank) != (songShape == SongShape::blank))
        {
            std::swap (patterns, patternsAside);
            std::swap (arrangement, arrangementAside);
        }
        songShape = shape;
    }

    bool SongSession::isMine (int section, const juce::String& role) const
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return false;
        return patterns.find (role, arrangement.sections[(size_t) section].patternFor (role)) != nullptr;
    }

    Pattern SongSession::patternAt (int section, const ArrangementPart& part, const DrumNotes& drums) const
    {
        const auto plan = partsPlan();
        Pattern p;
        p.key = plan.key;
        if (section < 0 || section >= (int) arrangement.sections.size()) return p;
        const auto& s = arrangement.sections[(size_t) section];
        if (const auto* mine = patterns.find (part.role, s.patternFor (part.role)))
        {
            p = *mine;
            if (! p.drums) p.notes = moveToKey (p.notes, mine->key, plan.key);
            p.key = plan.key;
            return p;
        }
        p.bars = s.bars;
        p.drums = part.type == PartType::drums;
        if (arrangement.shape == SongShape::blank) return p;       // a blank song: an empty grid to write your own
        p.notes = suggestedNotes (plan, s, part, drums);
        if (p.drums) p.notes = drumsToLanes (p.notes, drums);      // drums are kept by drum, not by the kit's notes
        return p;
    }

    void SongSession::storePattern (int section, const ArrangementPart& part, Pattern p)
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return;
        const auto name = arrangement.sections[(size_t) section].patternFor (part.role);
        p.key = partsPlan().key;
        p.drums = part.type == PartType::drums;
        patterns.set (part.role, name, std::move (p));
        for (int i : sectionsUsing (arrangement, part.role, name))
        {
            auto& mode = arrangement.sections[(size_t) i].play[part.role];
            if (mode.isEmpty()) mode = part.type == PartType::drums ? "groove" : "on";
        }
    }

    void SongSession::forgetPattern (int section, const juce::String& role)
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return;
        patterns.remove (role, arrangement.sections[(size_t) section].patternFor (role));
    }

    namespace
    {
        bool underOwnChords (const Arrangement& a, const juce::String& role, const juce::String& name)
        {
            for (auto& s : a.sections)
                if (s.patternFor (role) == name && (s.ownChords || s.midBarChords())) return true;
            return false;
        }

        void keepUnderOwnChords (PatternBook& book, const Arrangement& a, int from, int to)
        {
            for (auto& [role, name] : book.names())
                if (const auto* found = book.find (role, name); found != nullptr && ! found->drums && underOwnChords (a, role, name))
                {
                    auto p = *found;
                    p.notes = moveToKey (p.notes, p.key, from);      // as they played before
                    p.key = to;                                      // ... and they play the same in the new key
                    book.set (role, name, p);
                }
        }
    }

    void SongSession::keyChanged (int from, int to)
    {
        if (from == to || from < 0 || to < 0) return;
        keepUnderOwnChords (patterns, arrangement, from, to);
        keepUnderOwnChords (patternsAside, arrangementAside, from, to);
    }

    int SongSession::ownChordsKey() const
    {
        std::vector<Chord> chords;
        for (auto& s : arrangement.sections)
        {
            if (s.ownChords)
                for (auto& name : s.chords)
                    if (auto c = chordFromName (name)) chords.push_back (*c);
            for (auto& [beat, name] : s.beatChords)
                if (auto c = chordFromName (name)) chords.push_back (*c);
            for (auto& [step, name] : s.stepChords)
                if (auto c = chordFromName (name)) chords.push_back (*c);
        }
        return keyOfChords (chords);
    }

    bool SongSession::keyGiven() const      { return makeBrief().key >= 0; }
    bool SongSession::tempoGiven() const
    {
        if (form.bpm > 0 || hostBpm > 0) return true;                     // the BPM box, or the DAW's tempo
        for (auto& u : readBrief (form.description, std::nullopt, {}).understood)
            if (u.endsWithIgnoreCase (" BPM")) return true;                // "86 BPM" in the words
        return false;
    }

    bool SongSession::nameChordsFromParts (int section, const std::vector<ArrangementPart>& parts)
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return false;
        const auto plan = partsPlan();
        // the least sure first, so a chords part has the last word
        auto rank = [] (PartType t) { return t == PartType::chords ? 3 : t == PartType::pad ? 2 : 1; };
        std::vector<const ArrangementPart*> order;
        for (auto& p : parts) if (p.type != PartType::drums && p.type != PartType::none) order.push_back (&p);
        std::stable_sort (order.begin(), order.end(), [&rank] (auto* a, auto* b) { return rank (a->type) < rank (b->type); });
        auto same = [] (const Chord& a, const Chord& b)
        {
            auto x = a.pitchClasses(), y = b.pitchClasses();
            std::sort (x.begin(), x.end());
            std::sort (y.begin(), y.end());
            return a.root % 12 == b.root % 12 && x == y;
        };
        bool changed = false;
        for (auto* part : order)
        {
            if (! isMine (section, part->role)) continue;
            const auto pattern = patternAt (section, *part, DrumNotes());
            if (pattern.notes.empty() || ! playsChords (pattern.notes)) continue;
            std::vector<std::pair<double, std::vector<int>>> groups;
            for (auto& n : pattern.notes)
            {
                bool found = false;
                for (auto& g : groups) if (std::abs (g.first - n.start) < 0.02) { g.second.push_back (n.note); found = true; break; }
                if (! found) groups.push_back ({ n.start, { n.note } });
            }
            for (auto& [start, pitches] : groups)
            {
                const int beat = juce::roundToInt (start);
                if (std::abs (start - beat) > 0.02) continue;
                const auto byBeat = chordsByBeat (plan, arrangement.sections[(size_t) section]);
                if (beat < 0 || beat >= (int) byBeat.size()) continue;
                if (notesOfChord (pitches, byBeat[(size_t) beat])) continue;               // the chord there, played again
                auto c = chordFromNotes (pitches, plan.key, plan.spelling);
                if (c.has_value()) c = spelledLike (*c, byBeat[(size_t) beat], byBeat);   // Eb, as you typed it, not D#
                if (c.has_value() && ! same (*c, byBeat[(size_t) beat]))
                {
                    setBeatChord (arrangement, plan, section, beat, c->name);
                    changed = true;
                }
            }
        }
        return changed;
    }

    void SongSession::followChords (int section, const std::vector<Chord>& before, const std::vector<Chord>& after, const juce::String& except,
                                    double span)
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return;
        const auto plan = partsPlan();
        const auto name = arrangement.sections[(size_t) section].name;
        std::set<juce::String> done;
        for (auto& s : arrangement.sections)
        {
            if (s.name != name) continue;
            for (auto& [role, mode] : s.play)
            {
                juce::ignoreUnused (mode);
                const auto pattern = s.patternFor (role);
                if (role == except || ! done.insert (role + "|" + pattern).second) continue;
                const auto* mine = patterns.find (role, pattern);
                if (mine == nullptr || mine->drums) continue;
                auto p = *mine;
                p.notes = moveToKey (p.notes, mine->key, plan.key);
                p.key = plan.key;
                const int count = (int) juce::jmin (before.size(), after.size());
                int last = -1;
                for (int i = 0; i < count; ++i) if (before[(size_t) i].name != after[(size_t) i].name) last = i;
                if (last < 0) return;
                // (a shorter pattern repeats in the section: it's written out, so the bar that changed is its own)
                const int lastBar = (int) std::floor (last * span / 4.0 + 1.0e-9);
                if (p.bars <= lastBar) p = unrolled (p, juce::jmax (lastBar + 1, juce::jmin ((int) std::ceil (count * span / 4.0), s.bars)));
                auto notes = p.notes;
                for (int i = 0; i < count && i * span < p.bars * 4.0; ++i)
                    if (before[(size_t) i].name != after[(size_t) i].name)
                        notes = followChord (notes, i * span, (i + 1) * span, before[(size_t) i], after[(size_t) i], plan.key);
                if (notes == p.notes) continue;
                p.notes = std::move (notes);
                patterns.set (role, pattern, std::move (p));
            }
        }
    }

    juce::String SongSession::makeDifferent (int section, const ArrangementPart& part, const DrumNotes& drums)
    {
        if (section < 0 || section >= (int) arrangement.sections.size()) return {};
        const bool mine = isMine (section, part.role);
        const auto copy = patternAt (section, part, drums);
        const auto name = makeSectionDifferent (arrangement, section, part.role);
        if (mine) patterns.set (part.role, name, copy);     // your notes come with it; the suggestion stays the suggestion
        return name;
    }

    std::unique_ptr<juce::XmlElement> SongSession::toXml() const
    {
        auto x = std::make_unique<juce::XmlElement> ("Song");
        x->setAttribute ("description", form.description);
        x->setAttribute ("genre", form.genre);
        x->setAttribute ("style", form.styleId);
        x->setAttribute ("key", form.key);
        if (form.keySpelling != KeySpelling::usual) x->setAttribute ("keySpelling", (int) form.keySpelling);
        x->setAttribute ("bpm", form.bpm);
        x->setAttribute ("fromSong", form.fromSong);
        x->setAttribute ("chords", form.chords.joinIntoString (" "));
        x->setAttribute ("partsSeed", (int) partsSeed);
        x->setAttribute ("songShape", (int) songShape);
        if (savedAs.isNotEmpty()) x->setAttribute ("savedAs", savedAs);
        if (! coachDismissed.isEmpty()) x->setAttribute ("coachDismissed", coachDismissed.joinIntoString ("|"));
        if (! mutedParts.isEmpty()) x->setAttribute ("muted", mutedParts.joinIntoString ("|"));
        if (! deletedParts.isEmpty()) x->setAttribute ("deletedParts", deletedParts.joinIntoString ("|"));
        for (auto& a : addedParts)
        {
            auto* ax = x->createNewChildElement ("AddedPart");
            ax->setAttribute ("role", a.role);
            ax->setAttribute ("kind", a.kind);
        }
        if (! soloedParts.isEmpty()) x->setAttribute ("soloed", soloedParts.joinIntoString ("|"));
        if (loopTo > loopFrom) x->setAttribute ("loop", juce::String (loopFrom) + " " + juce::String (loopTo) + (looping ? " on" : ""));
        if (! arrangement.empty()) x->addChildElement (arrangement.toXml().release());
        if (! patterns.empty()) x->addChildElement (patterns.toXml().release());
        if (! arrangementAside.empty())
        {
            auto aside = arrangementAside.toXml();
            aside->setTagName ("ArrangementAside");
            x->addChildElement (aside.release());
        }
        if (! patternsAside.empty())
        {
            auto aside = patternsAside.toXml();
            aside->setTagName ("PatternsAside");
            x->addChildElement (aside.release());
        }
        for (int i = 0; i < form.sections.size(); ++i)
        {
            auto* sx = x->createNewChildElement ("SongSection");
            sx->setAttribute ("name", form.sections[i]);
            sx->setAttribute ("chords", i < (int) form.sectionChords.size() ? form.sectionChords[(size_t) i].joinIntoString (" ") : juce::String());
        }
        x->setAttribute ("seed", (int) seed);
        x->setAttribute ("current", current);
        x->setAttribute ("made", ! palettes.empty() || (pending != nullptr && pending->getBoolAttribute ("made")));
        if (! palettes.empty())
            for (auto& p : palettes)
            {
                auto* px = x->createNewChildElement ("Palette");
                for (auto& s : p.slots)
                {
                    auto* sx = px->createNewChildElement ("Slot");
                    sx->setAttribute ("role", s.part.role);
                    sx->setAttribute ("choice", s.choice);
                    sx->setAttribute ("locked", s.locked);
                    sx->setAttribute ("keep", s.keepKey);
                }
            }
        else if (pending != nullptr)
            for (auto* px : pending->getChildWithTagNameIterator ("Palette"))
                x->addChildElement (new juce::XmlElement (*px));
        return x;
    }

    void SongSession::fromXml (const juce::XmlElement& x)
    {
        form.description = x.getStringAttribute ("description");
        form.genre = juce::jlimit (-1, numGenres - 1, x.getIntAttribute ("genre", -1));
        form.styleId = x.getStringAttribute ("style");
        form.key = juce::jlimit (-1, 23, x.getIntAttribute ("key", -1));
        form.keySpelling = spellingFrom (x.getIntAttribute ("keySpelling", 0));
        form.bpm = juce::jlimit (0.0, 300.0, x.getDoubleAttribute ("bpm", 0.0));
        form.fromSong = x.getStringAttribute ("fromSong");
        form.chords = juce::StringArray::fromTokens (x.getStringAttribute ("chords"), " ", "");
        form.chords.removeEmptyStrings();
        partsSeed = (juce::uint32) juce::jmax (1, x.getIntAttribute ("partsSeed", 1));
        songShape = (SongShape) juce::jlimit (0, 3, x.getIntAttribute ("songShape", 0));
        savedAs = x.getStringAttribute ("savedAs");
        coachDismissed = juce::StringArray::fromTokens (x.getStringAttribute ("coachDismissed"), "|", "");
        coachDismissed.removeEmptyStrings();
        deletedParts = juce::StringArray::fromTokens (x.getStringAttribute ("deletedParts"), "|", "");
        deletedParts.removeEmptyStrings();
        addedParts.clear();
        for (auto* ax : x.getChildWithTagNameIterator ("AddedPart"))
            if (addablePartKinds().contains (ax->getStringAttribute ("kind")) && ax->getStringAttribute ("role").isNotEmpty())
                addedParts.push_back ({ ax->getStringAttribute ("role"), ax->getStringAttribute ("kind") });
        mutedParts = juce::StringArray::fromTokens (x.getStringAttribute ("muted"), "|", "");
        mutedParts.removeEmptyStrings();
        soloedParts = juce::StringArray::fromTokens (x.getStringAttribute ("soloed"), "|", "");
        soloedParts.removeEmptyStrings();
        {
            const auto loop = juce::StringArray::fromTokens (x.getStringAttribute ("loop"), " ", "");
            loopFrom = loop.size() >= 2 ? juce::jmax (0.0, loop[0].getDoubleValue()) : 0.0;
            loopTo = loop.size() >= 2 ? loop[1].getDoubleValue() : 0.0;
            looping = loop.size() >= 3 && loop[2] == "on" && loopTo > loopFrom;
        }
        arrangement = {};
        if (auto* ax = x.getChildByName ("Arrangement")) arrangement = Arrangement::fromXml (*ax);
        arrangementAside = {};
        if (auto* ax = x.getChildByName ("ArrangementAside")) arrangementAside = Arrangement::fromXml (*ax);
        patterns.clear();
        if (auto* px = x.getChildByName ("Patterns")) patterns = PatternBook::fromXml (*px);
        patternsAside.clear();
        if (auto* px = x.getChildByName ("PatternsAside")) patternsAside = PatternBook::fromXml (*px);
        form.sections.clear();
        form.sectionChords.clear();
        for (auto* sx : x.getChildWithTagNameIterator ("SongSection"))
        {
            form.sections.add (sx->getStringAttribute ("name"));
            auto c = juce::StringArray::fromTokens (sx->getStringAttribute ("chords"), " ", "");
            c.removeEmptyStrings();
            form.sectionChords.push_back (c);
        }
        seed = (juce::uint32) juce::jmax (1, x.getIntAttribute ("seed", 1));
        current = x.getIntAttribute ("current", 0);
        palettes.clear();
        pending = x.getBoolAttribute ("made") ? std::make_unique<juce::XmlElement> (x) : nullptr;
    }

    void SongSession::restore (const Catalog& c)
    {
        if (pending == nullptr) return;
        brief = makeBrief();

        // the same song and seed make the same palettes; then put back what you'd locked and switched
        std::vector<PaletteSlot> keep;
        const juce::XmlElement* saved = nullptr;          // the palette that was showing (by its place among the palettes)
        {
            int i = 0;
            for (auto* px : pending->getChildWithTagNameIterator ("Palette"))
            {
                saved = px;                           // ends on the current one, or the last one
                if (i++ == current) break;
            }
        }
        if (saved != nullptr)
            for (auto* sx : saved->getChildWithTagNameIterator ("Slot"))
                if (sx->getBoolAttribute ("locked"))
                {
                    PaletteSlot s;
                    s.part.role = sx->getStringAttribute ("role");
                    s.keepKey = sx->getStringAttribute ("keep");
                    s.locked = true;
                    keep.push_back (s);
                }
        palettes = makePalettes (c, brief, paletteOptions (3, seed), keep);

        int pi = 0;
        for (auto* px : pending->getChildWithTagNameIterator ("Palette"))
        {
            if (pi >= (int) palettes.size()) break;
            auto& pal = palettes[(size_t) pi++];
            for (auto* sx : px->getChildWithTagNameIterator ("Slot"))
                for (auto& s : pal.slots)
                    if (s.part.role == sx->getStringAttribute ("role") && ! s.locked)
                    {
                        // the switched-to sound, found by name in case the library changed
                        const auto key = sx->getStringAttribute ("keep");
                        for (int i = 0; i < s.numOptions(); ++i)
                        {
                            s.choice = i;
                            if (s.current().isValid() && soundKey (c.sounds[(size_t) s.current().sound]) == key) break;
                            if (i == s.numOptions() - 1) s.choice = 0;
                        }
                    }
        }
        current = juce::jlimit (0, juce::jmax (0, (int) palettes.size() - 1), current);
        pending.reset();
    }

    void SongSession::moveTo (const Catalog& c)
    {
        if (palettes.empty()) return;
        const auto saved = toXml();      // sounds are saved by name, so this finds them again in the new catalog
        fromXml (*saved);
        restore (c);
    }
}
