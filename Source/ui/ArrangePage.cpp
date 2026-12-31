#include "ArrangePage.h"
#include "PluginProcessor.h"
#include "core/Paths.h"
#include "core/DrumLanes.h"
#include <limits>

namespace ss::ui
{
    namespace
    {
        Kind kindForPart (const ArrangementPart& p)
        {
            if (p.type == PartType::drums) return Kind::drums;
            if (p.type == PartType::bass) return Kind::bass;
            return p.instrument;
        }

        // each part's own colour (no two alike)
        juce::Colour colourOfPart (const std::vector<ArrangementPart>& parts, size_t index)
        {
            std::vector<Kind> kinds;
            for (auto& p : parts) kinds.push_back (kindForPart (p));
            const auto colours = partColours (kinds);
            return index < colours.size() ? colours[index] : kindColour (Kind::other);
        }

        juce::String modeLabel (const ArrangementPart& p, const juce::String& mode)
        {
            if (mode.isEmpty()) return {};
            return p.type == PartType::drums ? mode.toUpperCase() : juce::String();
        }

        float modeStrength (const juce::String& mode)
        {
            return mode == "light" ? 0.35f : mode == "groove" ? 0.6f : mode == "build" ? 0.75f : 0.95f;
        }
    }

    //==============================================================================
    void ArrangementGrid::show (const Arrangement* a, const std::vector<ArrangementPart>* p, const PartsPlan* pl, const PatternBook* b)
    {
        arr = a;
        parts = p;
        plan = pl;
        book = b;
        repaint();
    }

    bool ArrangementGrid::editable (const ArrangementPart& p)
    {
        return p.type != PartType::none;
    }

    // a MIDI pattern dragged over the map: dropped on a box, it opens that part of that section in the piano roll
    bool ArrangementGrid::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (auto& f : files)
            if (isMidiFile (juce::File (f)) && (! dragout::isOurs (f) || juce::File (f) == boxOut))   // (not our own drag, but a box)
                return parts != nullptr && ! parts->empty();
        return false;
    }

    void ArrangementGrid::fileDragMove (const juce::StringArray&, int x, int y)
    {
        int s, p;
        bool h;
        hitTestAt ({ (float) x, (float) y }, s, p, h);
        if (p < 0 && (float) x - stickX() < labelW && y >= (int) headerH && parts != nullptr) { p = (int) (((float) y - headerH) / rowH); s = -1; }
        if (p >= (int) (parts != nullptr ? parts->size() : 0)) p = -1;
        if (s != dropSection || p != dropPart) { dropSection = s; dropPart = p; repaint(); }
    }

    void ArrangementGrid::fileDragExit (const juce::StringArray&)
    {
        dropSection = -2;
        dropPart = -1;
        repaint();
    }

    void ArrangementGrid::filesDropped (const juce::StringArray& files, int x, int y)
    {
        fileDragMove (files, x, y);
        const int s = dropSection, p = dropPart;
        dropSection = -2;
        dropPart = -1;
        repaint();
        if (p < 0 || parts == nullptr || ! editable ((*parts)[(size_t) p]) || onDropFile == nullptr) return;
        for (auto& f : files)
            if (isMidiFile (juce::File (f)) && (! dragout::isOurs (f) || juce::File (f) == boxOut)) { onDropFile (s, p, juce::File (f)); return; }
    }

    int ArrangementGrid::layout (int width, int height)
    {
        columnX.clear();
        columnW.clear();
        if (arr == nullptr || parts == nullptr || arr->empty()) { setSize (width, height); return width; }
        const int rows = std::max (1, (int) parts->size());
        rowH = juce::jlimit (26.0f, 44.0f, ((float) height - headerH - 8.0f) / (float) rows);
        const float avail = (float) width - labelW - addW - 8.0f;      // (room for + ADD SECTION at the end)
        const float perBar = juce::jmax (7.0f, avail / (float) juce::jmax (1, arr->totalBars()));
        float x = labelW;
        for (auto& s : arr->sections)
        {
            const float w = juce::jmax (78.0f, perBar * (float) s.bars);
            columnX.push_back (x);
            columnW.push_back (w);
            x += w;
        }
        int needed = (int) std::ceil (x + addW + 8.0f);       // (+ ADD SECTION after the last section)
        if (needed <= width + 2) needed = width;          // it fits (rounding aside): no scroll bar
        setSize (needed, (int) (headerH + rowH * (float) rows + 8.0f));
        return needed;
    }

    juce::Rectangle<float> ArrangementGrid::addArea() const
    {
        if (columnX.empty()) return {};
        return { columnX.back() + columnW.back() + 6.0f, rulerH + 2.0f, addW - 12.0f, headerH - rulerH - 4.0f };
    }

    juce::Rectangle<float> ArrangementGrid::addPartArea() const
    {
        return { stickX() + 8.0f, rulerH + 6.0f, labelW - 26.0f, headerH - rulerH - 14.0f };
    }

    void ArrangementGrid::highlight (int section)
    {
        highlighted = section;
        const int mine = ++highlights;
        repaint();
        juce::Timer::callAfterDelay (3500, [safe = juce::Component::SafePointer<ArrangementGrid> (this), mine]
        {
            if (safe != nullptr && safe->highlights == mine)
            {
                safe->highlighted = -1;
                safe->repaint();
            }
        });
    }

    juce::Rectangle<float> ArrangementGrid::tutorialArea (const juce::String& key) const
    {
        const auto bits = juce::StringArray::fromTokens (key, ":", "");
        if (arr == nullptr || columnX.size() != arr->sections.size()) return {};
        const int a = bits[1].getIntValue(), b = bits[2].getIntValue();
        if (bits[0] == "header" && a >= 0 && a < (int) columnX.size()) return headerArea (a);
        if (bits[0] == "cell" && a >= 0 && a < (int) columnX.size() && parts != nullptr && b >= 0 && b < (int) parts->size()) return cellArea (a, b);
        if (bits[0] == "add") return addArea();
        return {};
    }

    float ArrangementGrid::sectionX (int section) const
    {
        return section >= 0 && section < (int) columnX.size() ? columnX[(size_t) section] : -1.0f;
    }

    float ArrangementGrid::stickX() const
    {
        if (auto* vp = findParentComponentOfClass<juce::Viewport>()) return (float) vp->getViewPositionX();
        return 0.0f;
    }

    void ArrangementGrid::paintOverChildren (juce::Graphics& g)
    {
        if (highlighted >= 0 && highlighted < (int) columnX.size())
        {
            const auto r = juce::Rectangle<float> (columnX[(size_t) highlighted], rulerH, columnW[(size_t) highlighted], (float) getHeight() - rulerH).reduced (1.5f);
            g.setColour (pal().gold.withAlpha (0.12f));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (pal().gold);
            g.drawRoundedRectangle (r, 8.0f, 3.0f);
        }
        if (arr == nullptr || parts == nullptr || arr->empty()) return;
        // the parts' names, frozen on the left while the sections scroll under them
        const float stick = stickX();
        juce::Graphics::ScopedSaveState keep (g);
        const auto& pl = pal();
        g.setGradientFill (juce::ColourGradient (pl.bgTop, 0.0f, 0.0f, pl.bgBottom, 0.0f, (float) getHeight(), false));
        g.fillRect (juce::Rectangle<float> (stick, 0.0f, labelW, (float) getHeight()));
        if (stick > 0.5f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));               // (a soft edge: the map goes under here)
            g.fillRect (juce::Rectangle<float> (stick + labelW - 4.0f, 0.0f, 4.0f, (float) getHeight()));
        }
        g.addTransform (juce::AffineTransform::translation (stick, 0.0f));
        drawLabels (g);
    }

    void ArrangementGrid::drawLabels (juce::Graphics& g)
    {
        const auto& pl = pal();
        // the parts, down the left
        for (size_t p = 0; p < parts->size(); ++p)
        {
            const auto& part = (*parts)[p];
            {
                // M and S
                const bool m = mutedParts != nullptr && mutedParts->contains (part.role), so = soloedParts != nullptr && soloedParts->contains (part.role);
                // (another track soloed: this one's M lights too, softer: it's silent because of the solo)
                const bool bySolo = ! m && ! so && soloedParts != nullptr && ! soloedParts->isEmpty();
                for (int k = 0; k < 2; ++k)
                {
                    const auto r = k == 0 ? muteArea ((int) p).translated (-stickX(), 0.0f) : soloArea ((int) p).translated (-stickX(), 0.0f);
                    const bool on = k == 0 ? (m || bySolo) : so;
                    const auto lit = k == 0 ? (bySolo ? pl.warn.withMultipliedSaturation (0.7f).withAlpha (0.6f) : pl.warn) : pl.good;
                    g.setColour (on ? lit : pl.panelHi.withAlpha (0.8f));
                    g.fillRoundedRectangle (r, 5.0f);
                    g.setColour (on ? lit.brighter (0.3f) : pl.dim);
                    g.drawRoundedRectangle (r, 5.0f, 1.0f);
                    g.setColour (on ? pl.goldText : pl.muted);
                    g.setFont (sans (11.5f, true));
                    g.drawText (k == 0 ? "M" : "S", r, juce::Justification::centred, false);
                }
            }
            auto row = juce::Rectangle<float> (0.0f, headerH + rowH * (float) p, labelW - 10.0f - 60.0f, rowH);
            const auto colour = colourOfPart (*parts, p);
            g.setColour (colour);
            g.fillRoundedRectangle (row.removeFromLeft (4.0f).reduced (0.0f, 6.0f), 2.0f);
            row.removeFromLeft (8.0f);
            const auto role = part.role + (part.extra ? "  (extra)" : "");
            const auto sound = part.label.fromFirstOccurrenceOf (" - ", false, false);
            g.setColour (pl.text);
            g.setFont (sans (13.5f, true));
            g.drawText (role, row.withTrimmedBottom (sound.isNotEmpty() && rowH > 30.0f ? rowH * 0.42f : 0.0f), juce::Justification::centredLeft, true);
            if (sound.isNotEmpty() && rowH > 30.0f)
            {
                g.setColour (pl.dim);
                g.setFont (sans (11.0f));
                g.drawText (sound, row.withTrimmedTop (rowH * 0.5f), juce::Justification::topLeft, true);
            }
        }

        // + ADD PART, over the parts' names
        {
            const auto add = addPartArea().translated (-stickX(), 0.0f);
            juce::Path box, dashed;
            box.addRoundedRectangle (add, 8.0f);
            const float dashes[] = { 6.0f, 5.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, box, dashes, 2);
            g.setColour (hoverAddPart ? pl.purple.withAlpha (0.3f) : pl.panelHi.withAlpha (0.25f));
            g.fillRoundedRectangle (add, 8.0f);
            g.setColour (pl.gold.withAlpha (hoverAddPart ? 1.0f : 0.7f));
            g.fillPath (dashed);
            g.setFont (sans (12.5f, true));
            g.drawFittedText ("+ ADD\nPART", add.reduced (6.0f).toNearestInt(), juce::Justification::centred, 2);
        }

    }

    juce::Rectangle<float> ArrangementGrid::headerArea (int s) const
    {
        return { columnX[(size_t) s], rulerH, columnW[(size_t) s], headerH - rulerH };
    }

    float ArrangementGrid::xAt (double beats) const
    {
        if (beats < 0.0 || arr == nullptr || columnX.empty() || columnX.size() != arr->sections.size()) return -1.0f;
        const double bar = beats / 4.0;
        double start = 0.0;
        for (size_t s = 0; s < arr->sections.size(); ++s)
        {
            const double bars = juce::jmax (1, arr->sections[s].bars);
            if (bar < start + bars) return columnX[s] + columnW[s] * (float) ((bar - start) / bars);
            start += bars;
        }
        return columnX.back() + columnW.back();             // (at the very end)
    }

    double ArrangementGrid::beatsAt (float x) const
    {
        if (arr == nullptr || columnX.empty() || columnX.size() != arr->sections.size()) return 0.0;
        double start = 0.0;
        for (size_t s = 0; s < columnX.size(); ++s)
        {
            const double bars = juce::jmax (1, arr->sections[s].bars);
            if (x < columnX[s] + columnW[s] || s + 1 == columnX.size())
            {
                const double f = juce::jlimit (0.0, 1.0, (double) (x - columnX[s]) / (double) columnW[s]);
                return std::round (start + f * bars) * 4.0;
            }
            start += bars;
        }
        return start * 4.0;
    }

    juce::Rectangle<float> ArrangementGrid::cellArea (int s, int p) const
    {
        return juce::Rectangle<float> (columnX[(size_t) s], headerH + rowH * (float) p, columnW[(size_t) s], rowH).reduced (2.0f, 3.0f);
    }

    void ArrangementGrid::hitTestAt (juce::Point<float> pos, int& section, int& part, bool& header) const
    {
        section = part = -1;
        header = false;
        if (arr == nullptr || parts == nullptr) return;
        if (pos.x < stickX() + labelW) return;                             // (under the frozen names)
        for (size_t s = 0; s < columnX.size(); ++s)
            if (pos.x >= columnX[s] && pos.x < columnX[s] + columnW[s]) section = (int) s;
        if (section < 0 || pos.y < rulerH) { section = -1; return; }      // (the ruler: see mouseDown)
        if (pos.y < headerH) { header = true; return; }
        const int p = (int) ((pos.y - headerH) / rowH);
        if (p >= 0 && p < (int) parts->size()) part = p;
    }

    juce::Rectangle<float> ArrangementGrid::soloArea (int part) const
    {
        const float y = headerH + rowH * (float) part;
        return { stickX() + labelW - 10.0f - 26.0f, y + (rowH - 20.0f) * 0.5f, 24.0f, 20.0f };
    }

    juce::Rectangle<float> ArrangementGrid::muteArea (int part) const   { return soloArea (part).translated (-28.0f, 0.0f); }

    void ArrangementGrid::pickPart (int part)
    {
        if (arr == nullptr || parts == nullptr || part < 0 || part >= (int) parts->size()) return;
        std::set<std::pair<int, int>> all;
        for (int s = 0; s < (int) arr->sections.size(); ++s)
            if (arr->sections[(size_t) s].modeFor ((*parts)[(size_t) part].role).isNotEmpty()) all.insert ({ s, part });
        bool every = ! all.empty();
        for (auto& c : all) every = every && picked.count (c) > 0;
        for (auto& c : all) { if (every) picked.erase (c); else picked.insert (c); }
        repaint();
    }

    bool ArrangementGrid::partHeard (int part) const
    {
        if (parts == nullptr || part < 0 || part >= (int) parts->size()) return true;
        const auto& role = (*parts)[(size_t) part].role;
        if (soloedParts != nullptr && ! soloedParts->isEmpty()) return soloedParts->contains (role);
        return mutedParts == nullptr || ! mutedParts->contains (role);
    }

    void ArrangementGrid::mouseMove (const juce::MouseEvent& e)
    {
        int s, p;
        bool h;
        hitTestAt (e.position, s, p, h);
        const bool ruler = e.position.y < rulerH && e.position.x >= stickX() + labelW && ! columnX.empty();
        const bool add = addArea().contains (e.position);
        const bool addPart = addPartArea().contains (e.position);
        if (addPart != hoverAddPart)
        {
            hoverAddPart = addPart;
            setMouseCursor (addPart ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            setTooltip (addPart ? "Add a part: another lead, bass, drums, keys, strings... (it gets a card of sounds on SONG)" : juce::String());
            repaint();
        }
        if (addPart) return;
        if (s != hoverSection || p != hoverPart || h != hoverHeader || ruler != hoverRuler || add != hoverAdd)
        {
            hoverSection = s;
            hoverPart = p;
            hoverHeader = h;
            hoverRuler = ruler;
            hoverAdd = add;
            setMouseCursor ((s >= 0 && (h || p >= 0)) || ruler || add ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            const int lp = parts != nullptr && e.position.x - stickX() < labelW && e.position.y >= headerH ? (int) ((e.position.y - headerH) / rowH) : -1;
            const bool onM = lp >= 0 && lp < (int) parts->size() && muteArea (lp).contains (e.position);
            const bool onS = lp >= 0 && lp < (int) parts->size() && soloArea (lp).contains (e.position);
            setTooltip (onM ? "M: mute this track while the song plays here (WHOLE SONG still has it)"
                        : onS ? "S: hear only the soloed tracks (click more S's to add them)"
                        : add ? "Add a section at the end of the song"
                        : ruler && loopOn ? "Click or drag to move the playhead  |  drag the loop's gold ends to move them"
                        : ruler ? "Click or drag here to move the playhead"
                        : h && s >= 0 ? "Click: change this section (add or remove bars, add a section...)  |  drag it left or right to move it"
                        : p >= 0 && parts != nullptr && (*parts)[(size_t) p].type == PartType::drums
                              ? "Click: no drums, light, groove, build, full  |  drag it into your DAW for just this bit"
                        : p >= 0 ? "Click: switch this part on or off here  |  double-click: the piano roll  |  right-click (or right-drag): highlight  |  drag it (or the highlighted ones) into your DAW, or onto another box to copy it there"
                        : e.position.x - stickX() < labelW && e.position.y >= headerH ? "Drag a part's name into your DAW for the whole part  |  right-click: highlight all its sections, or delete it"
                        : juce::String());
            repaint();
        }
    }

    void ArrangementGrid::mouseDown (const juce::MouseEvent& e)
    {
        if (auto* page = findParentComponentOfClass<ArrangePage>()) page->grabKeyboardFocus();   // (Ctrl+Z / Ctrl+Y)
        menuShown = false;
        movingSection = moveGap = -1;
        loopDrag = 0;
        // a track's M or S
        if (parts != nullptr && e.position.x - stickX() < labelW && e.position.y >= headerH)
        {
            const int p = (int) ((e.position.y - headerH) / rowH);
            if (p >= 0 && p < (int) parts->size())
            {
                if (muteArea (p).expanded (2.0f).contains (e.position)) { menuShown = true; if (onMute) onMute (p); return; }
                if (soloArea (p).expanded (2.0f).contains (e.position)) { menuShown = true; if (onSolo) onSolo (p); return; }
            }
        }
        onRuler = e.position.y < rulerH && e.position.x >= stickX() + labelW && ! columnX.empty();
        // LOOP: grab its start or end on the ruler to move it
        if (onRuler && loopOn)
        {
            if (std::abs (e.position.x - xAt (loopA)) < 8.0f) loopDrag = 1;
            else if (std::abs (e.position.x - xAt (loopB)) < 8.0f) loopDrag = 2;
            if (loopDrag != 0) return;
        }
        if (onRuler && onSeek) onSeek (beatsAt (e.position.x));
        bool h;
        hitTestAt (e.position, pressSection, pressPart, h);
        pressHeader = h && pressSection >= 0;
        if (h) pressPart = -1;
        pressLabel = e.position.x - stickX() < labelW - 10.0f && e.position.y >= headerH && parts != nullptr
                     && (int) ((e.position.y - headerH) / rowH) < (int) parts->size();
        if (pressLabel) pressPart = (int) ((e.position.y - headerH) / rowH);
        draggedOut = false;
        rightPicking = false;

        // the right button highlights: a part's name, all its sections; a box (and the boxes a right-drag goes over)
        if (e.mods.isPopupMenu() && ! onRuler && parts != nullptr)
        {
            if (pressLabel && pressPart >= 0)
            {
                // its menu: highlight all its sections, or delete it
                menuShown = true;
                const auto row = juce::Rectangle<float> (stickX(), headerH + rowH * (float) pressPart, labelW - 10.0f, rowH);
                if (onPartMenu) onPartMenu (pressPart, localAreaToGlobal (row.toNearestInt()));
                else pickPart (pressPart);
                return;
            }
            if (! pressHeader && pressSection >= 0 && pressPart >= 0)
            {
                const auto cell = std::make_pair (pressSection, pressPart);
                pickValue = picked.count (cell) == 0;
                if (pickValue) picked.insert (cell); else picked.erase (cell);
                rightPicking = true;
                menuShown = true;
                repaint();
                return;
            }
        }

        // + ADD PART: the kinds of part
        if (addPartArea().contains (e.position) && onAddPart)
        {
            menuShown = true;
            onAddPart (localAreaToGlobal (addPartArea().toNearestInt()));
            return;
        }
        // + ADD SECTION: the menu to add one at the end
        if (! onRuler && arr != nullptr && addArea().contains (e.position) && onSection)
        {
            menuShown = true;
            onSection ((int) arr->sections.size(), localAreaToGlobal (addArea().toNearestInt()));
            return;
        }
        // right-click a section's name: its menu; past the last section: add one at the end
        if (e.mods.isPopupMenu() && ! onRuler && ! pressLabel && arr != nullptr && ! columnX.empty() && onSection)
        {
            const float end = columnX.back() + columnW.back();
            if (pressSection >= 0)
            {
                menuShown = true;
                onSection (pressSection, localAreaToGlobal (headerArea (pressSection).toNearestInt()));
            }
            else if (e.position.x >= end && e.position.y >= rulerH)
            {
                menuShown = true;
                onSection ((int) arr->sections.size(), localAreaToGlobal (juce::Rectangle<int> ((int) e.position.x, (int) e.position.y, 1, 1)));
            }
        }
    }

    int ArrangementGrid::gapAt (float x) const
    {
        if (columnX.empty()) return -1;
        int best = 0;
        float bestD = std::numeric_limits<float>::max();
        for (size_t i = 0; i <= columnX.size(); ++i)
        {
            const float edge = i < columnX.size() ? columnX[i] : columnX.back() + columnW.back();
            if (const float d = std::abs (x - edge); d < bestD) { bestD = d; best = (int) i; }
        }
        return best;
    }

    void ArrangementGrid::showMove (int section, int gap, float x)
    {
        movingSection = section;
        moveGap = gap;
        moveX = x >= 0.0f ? x : (gap >= 0 && ! columnX.empty() ? (gap < (int) columnX.size() ? columnX[(size_t) gap] : columnX.back() + columnW.back()) : 0.0f);
        repaint();
    }

    void ArrangementGrid::mouseDrag (const juce::MouseEvent& e)
    {
        if (rightPicking)
        {
            // a right-drag: the boxes it goes over are highlighted too (or un-highlighted, if the first one was)
            int s, p;
            bool h;
            hitTestAt (e.position, s, p, h);
            if (s >= 0 && p >= 0 && ! h)
            {
                const auto cell = std::make_pair (s, p);
                if (pickValue ? picked.insert (cell).second : picked.erase (cell) > 0) repaint();
            }
            return;
        }
        if (menuShown) return;
        if (onRuler && loopDrag != 0)
        {
            // an end of the loop, on a bar line (at least a bar long)
            const double at = beatsAt (e.position.x);
            if (loopDrag == 1) loopA = juce::jmin (at, loopB - 4.0);
            else loopB = juce::jmax (at, loopA + 4.0);
            loopA = juce::jmax (0.0, loopA);
            repaint();
            return;
        }
        if (onRuler) { if (onSeek) onSeek (beatsAt (e.position.x)); return; }
        // a section's name dragged left or right: it moves (the gold line shows where it lands)
        if (pressHeader && ! e.mods.isPopupMenu())
        {
            if (movingSection < 0 && e.getDistanceFromDragStart() < 6) return;
            movingSection = pressSection;
            moveGap = gapAt (e.position.x);
            moveX = e.position.x;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            if (auto* vp = findParentComponentOfClass<juce::Viewport>())
            {
                const auto inView = e.getEventRelativeTo (vp).position.toInt();
                vp->autoScroll (inView.x, inView.y, 40, 10);
            }
            repaint();
            return;
        }
        if (draggedOut || e.getDistanceFromDragStart() < 6 || pressPart < 0) return;
        draggedOut = true;               // into the DAW: this box, or the whole part
        if (pressLabel) { if (onDragPart) onDragPart (pressPart); }
        else if (pressSection >= 0 && picked.count ({ pressSection, pressPart }) > 0 && onDragPicked) onDragPicked (pressSection, pressPart);   // every highlighted box
        else if (pressSection >= 0 && onDragCell) onDragCell (pressSection, pressPart);
    }

    void ArrangementGrid::mouseUp (const juce::MouseEvent& e)
    {
        if (rightPicking) { rightPicking = false; menuShown = false; return; }
        if (menuShown) { menuShown = false; return; }
        if (onRuler && loopDrag != 0)
        {
            loopDrag = 0;
            onRuler = false;
            if (onLoopChange) onLoopChange (loopA, loopB);
            return;
        }
        if (onRuler) { onRuler = false; return; }
        if (movingSection >= 0)
        {
            const int from = movingSection, gap = moveGap;
            movingSection = moveGap = -1;
            pressHeader = false;
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            repaint();
            if (gap >= 0 && gap != from && gap != from + 1 && onMoveSection) onMoveSection (from, gap);
            return;
        }
        pressHeader = false;
        if (draggedOut) { draggedOut = false; return; }
        int s, p;
        bool h;
        hitTestAt (e.position, s, p, h);
        if (s < 0) return;
        if (h && onSection) onSection (s, localAreaToGlobal (headerArea (s).toNearestInt()));
        else if (p >= 0 && onCell)
        {
            // a double-click on a part that can be edited: the piano roll (the first click's switch is put back)
            if (e.getNumberOfClicks() >= 2 && parts != nullptr && editable ((*parts)[(size_t) p]) && onEditCell)
            {
                if (onCellRevert) onCellRevert (s, p);
                onEditCell (s, p);
                return;
            }
            onCell (s, p);
        }
    }

    void ArrangementGrid::setPlayhead (double beats, bool playing)
    {
        if (std::abs (beats - playhead) < 1.0e-3 && playing == playheadMoving) return;
        playhead = beats;
        playheadMoving = playing;
        repaint();
    }

    void ArrangementGrid::paint (juce::Graphics& g)
    {
        const auto& pl = pal();
        if (arr == nullptr || parts == nullptr || arr->empty()) return;
        // (the playhead is drawn last, over the boxes)
        struct Playhead
        {
            const ArrangementGrid& grid;
            juce::Graphics& g;
            ~Playhead()
            {
                const float x = grid.xAt (grid.playhead);
                if (x < 0.0f) return;
                // a line down through the sections, and a marker on the ruler (brighter while it plays)
                const auto gold = pal().gold.withAlpha (grid.playheadMoving ? 1.0f : 0.75f);
                g.setColour (gold);
                g.fillRect (x - 1.0f, rulerH - 2.0f, 2.0f, (float) grid.getHeight() - rulerH);
                juce::Path marker;
                marker.addTriangle (x - 7.0f, 2.0f, x + 7.0f, 2.0f, x, rulerH - 1.0f);
                g.fillPath (marker);
            }
        } playheadOnTop { *this, g };

        // a MIDI pattern being dragged over a box: where it will go
        struct DropTarget
        {
            const ArrangementGrid& grid;
            juce::Graphics& g;
            ~DropTarget()
            {
                if (grid.dropPart < 0 || grid.dropSection < -1 || grid.columnX.empty()) return;
                juce::Rectangle<float> r;
                if (grid.dropSection >= 0) r = grid.cellArea (grid.dropSection, grid.dropPart);
                else r = { grid.stickX(), headerH + grid.rowH * (float) grid.dropPart, labelW - 10.0f, grid.rowH };
                g.setColour (pal().gold);
                g.drawRoundedRectangle (r.expanded (1.0f), 6.0f, 2.5f);
            }
        } dropOnTop { *this, g };

        // a section's name being dragged: its column faded, a gold line where it lands, its name with the mouse
        struct Moving
        {
            const ArrangementGrid& grid;
            juce::Graphics& g;
            ~Moving()
            {
                const auto s = grid.movingSection;
                if (s < 0 || grid.arr == nullptr || s >= (int) grid.columnX.size()) return;
                const auto& pl = pal();
                const float bottom = (float) grid.getHeight() - 4.0f;
                g.setColour (pl.bgTop.withAlpha (0.55f));
                g.fillRect (juce::Rectangle<float> (grid.columnX[(size_t) s], rulerH, grid.columnW[(size_t) s], bottom - rulerH));
                const bool lands = grid.moveGap >= 0 && grid.moveGap != s && grid.moveGap != s + 1;
                if (lands)
                {
                    const float x = grid.moveGap < (int) grid.columnX.size() ? grid.columnX[(size_t) grid.moveGap]
                                                                            : grid.columnX.back() + grid.columnW.back();
                    g.setColour (pl.gold);
                    g.fillRoundedRectangle (x - 2.0f, rulerH, 4.0f, bottom - rulerH, 2.0f);
                    juce::Path arrow;
                    arrow.addTriangle (x - 8.0f, rulerH - 2.0f, x + 8.0f, rulerH - 2.0f, x, rulerH + 8.0f);
                    g.fillPath (arrow);
                }
                const auto& name = grid.arr->sections[(size_t) s].name;
                const auto font = sans (13.5f, true);
                const float w = juce::GlyphArrangement::getStringWidth (font, name) + 28.0f;
                auto chip = juce::Rectangle<float> (w, 30.0f).withCentre ({ grid.moveX, rulerH + 34.0f });
                g.setColour (pl.purple.withAlpha (0.92f));
                g.fillRoundedRectangle (chip, 15.0f);
                g.setColour (pl.gold);
                g.drawRoundedRectangle (chip.reduced (0.5f), 15.0f, 1.5f);
                g.setColour (juce::Colours::white);
                g.setFont (font);
                g.drawText (name, chip, juce::Justification::centred, false);
            }
        } movingOnTop { *this, g };

        // the bar ruler: a tick for every bar, a taller one where each section starts
        if (! columnX.empty())
        {
            const float left = columnX.front(), right = columnX.back() + columnW.back();
            auto strip = juce::Rectangle<float> (left, 3.0f, right - left, rulerH - 6.0f);
            g.setColour (pl.panelHi.withAlpha (hoverRuler || onRuler ? 0.9f : 0.45f));
            g.fillRoundedRectangle (strip, 4.0f);
            for (size_t s = 0; s < arr->sections.size() && s < columnX.size(); ++s)
            {
                const int bars = juce::jmax (1, arr->sections[s].bars);
                for (int b = 0; b < bars; ++b)
                {
                    const float x = columnX[s] + columnW[s] * (float) b / (float) bars;
                    const bool first = b == 0;
                    g.setColour ((first ? pl.gold : pl.dim).withAlpha (first ? 0.8f : 0.5f));
                    g.fillRect (x, first ? strip.getY() : strip.getCentreY(), 1.0f, first ? strip.getHeight() : strip.getHeight() * 0.5f);
                }
            }
        }

        // LOOP: its region on the ruler, gold ends to drag
        if (loopOn && loopB > loopA && ! columnX.empty())
        {
            const float a = xAt (loopA), b = xAt (loopB >= 0.0 ? loopB : 0.0);
            const float right = columnX.back() + columnW.back();
            const float xa = a >= 0.0f ? a : columnX.front(), xb = b >= 0.0f ? b : right;
            g.setColour (pl.gold.withAlpha (0.28f));
            g.fillRect (juce::Rectangle<float> (xa, 2.0f, xb - xa, rulerH - 4.0f));
            g.setColour (pl.gold.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (xa, rulerH, xb - xa, (float) getHeight() - rulerH));
            g.setColour (pl.gold);
            for (float x : { xa, xb })
            {
                g.fillRoundedRectangle (x - 3.0f, 1.0f, 6.0f, rulerH - 2.0f, 2.0f);
                g.fillRect (x - 0.5f, rulerH, 1.0f, (float) getHeight() - rulerH);
            }
        }

        // + ADD SECTION, after the last one
        if (const auto add = addArea(); ! add.isEmpty())
        {
            juce::Path box, dashed;
            box.addRoundedRectangle (add, 8.0f);
            const float dashes[] = { 6.0f, 5.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, box, dashes, 2);
            g.setColour (hoverAdd ? pl.purple.withAlpha (0.3f) : pl.panelHi.withAlpha (0.25f));
            g.fillRoundedRectangle (add, 8.0f);
            g.setColour (pl.gold.withAlpha (hoverAdd ? 1.0f : 0.7f));
            g.fillPath (dashed);
            g.setFont (sans (12.5f, true));
            g.drawFittedText ("+ ADD\nSECTION", add.reduced (6.0f).toNearestInt(), juce::Justification::centred, 2);
        }

        // the sections, across
        int bar = 1;
        for (size_t s = 0; s < arr->sections.size(); ++s)
        {
            const auto& sec = arr->sections[s];
            auto head = headerArea ((int) s).reduced (3.0f, 2.0f);
            const bool hot = hoverHeader && hoverSection == (int) s;
            g.setColour (hot ? pl.purple.withAlpha (0.3f) : pl.panelHi.withAlpha (0.6f));
            g.fillRoundedRectangle (head, 8.0f);
            auto in = head.reduced (7.0f, 4.0f);
            g.setColour (pl.dim);
            g.setFont (sans (10.5f));
            g.drawText ("bar " + juce::String (bar), in.removeFromTop (13.0f), juce::Justification::centredLeft, true);
            g.setColour (pl.text);
            g.setFont (sans (13.5f, true));
            g.drawText (sec.name, in.removeFromTop (19.0f), juce::Justification::centredLeft, true);
            g.setColour (pl.gold);
            g.setFont (sans (11.0f));
            juce::String sub = juce::String (sec.bars) + " bars";
            if (plan != nullptr)
            {
                juce::StringArray names;
                for (auto& c : sectionChords (*plan, sec))
                {
                    if (names.size() >= 4) break;
                    if (names.isEmpty() || names[names.size() - 1] != c.name) names.add (c.name);
                }
                sub << "  " << names.joinIntoString (" ");
            }
            g.drawText (sub, in, juce::Justification::topLeft, true);
            bar += sec.bars;

            for (size_t p = 0; p < parts->size(); ++p)
            {
                const auto& part = (*parts)[p];
                const auto mode = sec.modeFor (part.role);
                auto cell = cellArea ((int) s, (int) p);
                const bool over = hoverSection == (int) s && hoverPart == (int) p;
                if (mode.isEmpty())
                {
                    const bool pick = picked.count ({ (int) s, (int) p }) > 0;
                    g.setColour (pick ? juce::Colours::white.withAlpha (0.6f) : pl.dim.withAlpha (over ? 0.6f : 0.25f));
                    g.drawRoundedRectangle (cell.reduced (0.5f), 6.0f, pick ? 1.6f : 1.0f);
                    continue;
                }
                const auto colour = colourOfPart (*parts, p);
                g.setColour (colour.withAlpha (modeStrength (mode) * (over ? 1.0f : 0.85f) * (partHeard ((int) p) ? 1.0f : 0.3f)));   // (muted: faint)
                g.fillRoundedRectangle (cell, 6.0f);
                if (mode == "build")          // a ramp: the build-up
                {
                    juce::Path ramp;
                    ramp.addTriangle (cell.getX(), cell.getBottom(), cell.getRight(), cell.getBottom(), cell.getRight(), cell.getY());
                    g.setColour (pl.text.withAlpha (0.18f));
                    g.fillPath (ramp);
                }
                if (picked.count ({ (int) s, (int) p }) > 0)
                {
                    // highlighted (the right button): a white frame, ready to drag out with the others
                    g.setColour (juce::Colours::white.withAlpha (0.18f));
                    g.fillRoundedRectangle (cell, 6.0f);
                    g.setColour (juce::Colours::white);
                    g.drawRoundedRectangle (cell.reduced (1.0f), 6.0f, 2.2f);
                }
                const auto label = modeLabel (part, mode);
                if (label.isNotEmpty() && cell.getWidth() > 46.0f)
                {
                    g.setColour (pl.text.withAlpha (0.9f));
                    g.setFont (sans (10.5f, true));
                    g.drawText (label, cell, juce::Justification::centred, true);
                }
                // your own pattern here (a pencil), and a section with a pattern of its own (a star)
                const auto pattern = sec.patternFor (part.role);
                const bool own = pattern != sec.name;
                const bool mine = book != nullptr && book->find (part.role, pattern) != nullptr;
                if ((mine || own) && cell.getWidth() > 30.0f)
                {
                    auto corner = juce::Rectangle<float> (cell.getRight() - 16.0f, cell.getY() + 3.0f, 12.0f, 12.0f);
                    g.setColour (juce::Colours::white.withAlpha (0.9f));
                    if (mine)
                    {
                        juce::Path pencil;
                        pencil.addRectangle (-1.6f, -6.0f, 3.2f, 9.0f);
                        pencil.addTriangle (-1.6f, 3.0f, 1.6f, 3.0f, 0.0f, 6.0f);
                        pencil.applyTransform (juce::AffineTransform::rotation (0.7f).translated (corner.getCentreX(), corner.getCentreY()));
                        g.fillPath (pencil);
                        corner = corner.translated (-14.0f, 0.0f);
                    }
                    if (own)
                    {
                        juce::Path star;
                        star.addStar (corner.getCentre(), 5, 2.4f, 6.0f);
                        g.fillPath (star);
                    }
                }
            }
        }
    }

    //==============================================================================
    ArrangePage::ArrangePage (SongSavantProcessor& p) : proc (p)
    {
        metronomeBtn.setComponentID ("tab");
        metronomeBtn.setTooltip ("METRONOME: on, a click on every beat while the song plays; off, no clicks");
        metronomeBtn.onClick = [this]
        {
            proc.setMetronome (! proc.getMetronome());
            writeFlag ("metronome", proc.getMetronome());
            metronomeBtn.setToggleState (proc.getMetronome(), juce::dontSendNotification);
        };
        addChildComponent (metronomeBtn);
        loopBtn.setComponentID ("tab");
        loopBtn.setTooltip ("LOOP: play round a stretch of the song: drag the gold ends on the bar ruler, or right-click a section: Loop this section");
        loopBtn.onClick = [this] { setLooping (! proc.song.looping); };
        addChildComponent (loopBtn);
        grid.onMute = [this] (int part) { toggleMute (part); };
        grid.onAddPart = [this] (juce::Rectangle<int> area) { addPartMenu (area); };
        grid.onPartMenu = [this] (int part, juce::Rectangle<int> area) { partMenu (part, area); };
        grid.onDragPicked = [this] (int s, int part)
        {
            if (const auto f = writePicked(); f.existsAsFile())
            {
                grid.boxOut = f;                             // (dropped back on the map: they're all copied there)
                lastDragCell = { s, part };
                pickedOut.assign (grid.picked.begin(), grid.picked.end());
                dragOut (f);
            }
        };
        grid.onSolo = [this] (int part) { toggleSolo (part); };
        grid.onLoopChange = [this] (double from, double to)
        {
            proc.song.loopFrom = from;
            proc.song.loopTo = to;
            showMix();
        };
        shapeBox.onChange = [this] { setShape ((SongShape) juce::jlimit (0, 3, shapeBox.getSelectedId() - 1)); };
        addAndMakeVisible (shapeBox);
        resetBtn.setTooltip ("Put the map back the way it came for this song shape, undoing your changes to it");
        resetBtn.onClick = [this] { edit ([this] (Arrangement&) { proc.song.resetArrangement (parts); }); };
        addAndMakeVisible (resetBtn);
        blankBtn.setTooltip ("Build your own map from scratch: one empty section, nothing playing, your own sections, chords and notes "
                             "(the song you have now is kept: pick it again in the box)");
        blankBtn.onClick = [this] { blankMap(); };
        addAndMakeVisible (blankBtn);
        barsPrompt.onDone = [this] (int bars)
        {
            const int s = barsSection;
            barsSection = -1;
            edit ([s, bars] (Arrangement& a) { setSectionBars (a, s, bars); });
        };
        addChildComponent (barsPrompt);
        addChildComponent (copyPanel);
        undoBtn.setTooltip ("Take back your last change to the map (Ctrl+Z)");
        undoBtn.onClick = [this] { undo(); };
        redoBtn.setTooltip ("Put it back again (Ctrl+Y)");
        redoBtn.onClick = [this] { redo(); };
        for (auto* b : { &undoBtn, &redoBtn })
        {
            b->setWantsKeyboardFocus (false);
            addChildComponent (b);
        }
        setWantsKeyboardFocus (true);
        wholeSong.setTooltip ("Drag the whole song into Cubase: a track per part, a marker per section");
        addAndMakeVisible (wholeSong);

        // the transport: hear the whole song with simple built-in sounds
        toStartBtn.setTooltip ("To the start of the song");
        toStartBtn.onClick = [this] { proc.songMoveTo (0.0); showTransport(); };
        rewindBtn.setTooltip ("Back a bar (hold it down to keep going back)");
        rewindBtn.onClick = [this] { proc.songStep (-1); showTransport(); };
        playBtn.setTooltip ("Play the whole song from the playhead, with simple built-in sounds");
        playBtn.onClick = [this] { togglePlay(); };
        pauseBtn.setTooltip ("Pause: stops here, and PLAY carries on from here");
        pauseBtn.onClick = [this] { proc.songPause(); showTransport(); };
        forwardBtn.setTooltip ("On a bar (hold it down to keep going)");
        forwardBtn.onClick = [this] { proc.songStep (1); showTransport(); };
        toEndBtn.setTooltip ("To the end of the song");
        toEndBtn.onClick = [this] { proc.songMoveTo (proc.songLength()); showTransport(); };
        for (auto* b : { &rewindBtn, &forwardBtn })
        {
            b->setTriggeredOnMouseDown (true);         // a bar as soon as it's pressed,
            b->setRepeatSpeed (350, 110);              // and on while it's held down
        }
        for (auto* b : { &toStartBtn, &rewindBtn, &playBtn, &pauseBtn, &forwardBtn, &toEndBtn }) addChildComponent (b);
        grid.onSeek = [this] (double beats)
        {
            if (proc.songFollowsDaw() || std::abs (beats - proc.songPosition()) < 1.0e-6) return;
            proc.songMoveTo (beats);
            showTransport();
        };

        grid.onCell = [this] (int s, int part)
        {
            if (part < 0 || part >= (int) parts.size()) return;
            edit ([this, s, part] (Arrangement& a) { toggleArrangementCell (a, s, parts[(size_t) part]); });
            lastCell = { s, part };
        };
        grid.onCellRevert = [this] (int s, int part)
        {
            // a double-click: the first click switched the box; put it back (and forget that step)
            if (lastCell == juce::Point<int> (s, part) && ! undos.empty())
            {
                proc.song.arrangement = undos.back().map;
                undos.pop_back();
                lastCell = { -1, -1 };
                changed();
            }
        };
        grid.onSection = [this] (int s, juce::Rectangle<int> area) { sectionMenu (s, area); };
        grid.onMoveSection = [this] (int s, int gap) { moveSectionTo (s, gap); };
        grid.onEditCell = [this] (int s, int part)
        {
            if (part >= 0 && part < (int) parts.size() && onEditPattern) onEditPattern (parts[(size_t) part].role, s);
        };
        grid.onDragCell = [this] (int s, int part)
        {
            if (const auto f = writeBit (s, part); f.existsAsFile())
            {
                grid.boxOut = f;                             // (dropped back on another box: a copy there)
                lastDragCell = { s, part };
                pickedOut.clear();
                dragOut (f);
            }
        };
        grid.onDropFile = [this] (int s, int part, const juce::File& f)
        {
            if (f == grid.boxOut && lastDragCell.x >= 0)
            {
                // this map's own boxes, dropped on another: copied there (the highlighted ones, keeping where they sit from
                // the one held); on a part's name: nothing
                const auto from = lastDragCell;
                const auto boxes = pickedOut;
                grid.boxOut = juce::File();
                lastDragCell = { -1, -1 };
                pickedOut.clear();
                if (s >= 0)
                {
                    if (boxes.empty()) copyBox (from.x, from.y, s, part);
                    else copyBoxesTo (boxes, from, { s, part });
                }
                return;
            }
            if (part >= 0 && part < (int) parts.size() && onDropPattern) onDropPattern (parts[(size_t) part].role, s, f);
        };
        grid.onDragPart = [this] (int part)
        {
            if (const auto f = writeBit (-1, part); f.existsAsFile())
                dragOut (f);
        };
        view.setComponentID ("map");
        view.onScroll = [this] { grid.repaint(); };
        view.setViewedComponent (&grid, false);
        view.setScrollBarsShown (false, true);
        addAndMakeVisible (view);
        refresh();
        startTimerHz (2);
    }

    ArrangePage::~ArrangePage()   { stopTimer(); }

    const Arrangement& ArrangePage::getArrangement() const   { return proc.song.arrangement; }

    void ArrangePage::timerCallback()
    {
        if (! isVisible()) return;
        refresh();
        showTransport();
    }

    void ArrangePage::showTransport()
    {
        const bool playing = proc.sketch.isPlaying();          // (the song, or anything else playing: STOP stops it)
        const bool withDaw = proc.songFollowsDaw();
        if (playBtn.getToggleState() != playing || playing != wasPlaying)
        {
            wasPlaying = playing;
            playBtn.setToggleState (playing, juce::dontSendNotification);
            playBtn.setTooltip (playing ? "Stop: the playhead goes back to where you started playing"
                                        : "Play the whole song from the playhead, with simple built-in sounds");
            stopTimer();
            startTimerHz (playing ? 15 : 2);          // the playhead moves smoothly while it plays
        }
        // inside Cubase while Cubase plays, it plays along with Cubase: Cubase's own buttons move it
        for (auto* b : { &toStartBtn, &rewindBtn, &forwardBtn, &toEndBtn }) b->setEnabled (! withDaw);
        const bool songPlaying = proc.isSketchPlaying (SongSavantProcessor::SketchMode::song);
        pauseBtn.setEnabled (songPlaying);
        grid.setPlayhead (hasPalette ? proc.songPosition() : -1.0, songPlaying);
        if (songPlaying && grid.getWidth() > view.getWidth())
        {
            // a long song that scrolls: keep the playhead in sight
            const float x = grid.xAt (proc.songPosition());
            const int left = view.getViewPositionX();
            if (x >= 0.0f && (x < (float) left + ArrangementGrid::labelW || x > (float) (left + view.getWidth() - 40)))
                view.setViewPosition (juce::jlimit (0, grid.getWidth() - view.getWidth(), (int) x - (int) ArrangementGrid::labelW - 20), 0);
        }
        const auto text = positionText();
        if (text != shownPosition)
        {
            shownPosition = text;
            repaint (transportInfo.getSmallestIntegerContainer().expanded (4));
        }
    }

    void ArrangePage::setShape (SongShape shape)
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        if (shape == proc.song.songShape) return;
        const bool blankBefore = proc.song.songShape == SongShape::blank;
        proc.song.setSongShape (shape);
        // into or out of a blank song: each keeps its own map (made fresh when there isn't one yet, or the song changed)
        if (blankBefore || shape == SongShape::blank) proc.song.updateArrangement (parts);
        else proc.song.resetArrangement (parts);
        changed();
    }

    void ArrangePage::togglePlay()
    {
        if (proc.isSketchPlaying (SongSavantProcessor::SketchMode::song)) proc.songStop();
        else if (proc.sketch.isPlaying()) proc.stopSketch();     // (something else playing: the piano roll's section, the cards)
        else proc.songPlay();
        showTransport();
    }

    juce::String ArrangePage::positionText() const
    {
        const auto& a = proc.song.arrangement;
        if (! hasPalette || a.empty()) return {};
        const double beats = proc.songPosition();
        const int total = a.totalBars();
        const int bar = (int) std::floor (beats / 4.0 + 1.0e-6) + 1;
        juce::String section;
        int start = 1;
        for (auto& sec : a.sections)
        {
            if (bar < start + sec.bars) { section = sec.name; break; }
            start += sec.bars;
        }
        auto clock = [] (int s)   { return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
        const double bpm = juce::jmax (40.0, plan.bpm);          // (as the WHOLE SONG tag works out the length)
        juce::String t = bar > total ? juce::String ("End") : "Bar " + juce::String (bar) + " of " + juce::String (total);
        if (section.isNotEmpty()) t << "  |  " << section;
        t << "  |  " << clock ((int) std::floor (beats * 60.0 / bpm + 1.0e-6)) << " / " << clock (juce::roundToInt (total * 4 * 60.0 / bpm));
        return t;
    }

    void ArrangePage::refresh()
    {
        catalog = proc.catalog.catalog();
        auto* pal = proc.song.currentPalette();
        hasPalette = pal != nullptr;
        parts = pal != nullptr ? arrangementParts (*pal, catalog.get()) : std::vector<ArrangementPart>();
        if (hasPalette)
        {
            proc.song.updateArrangement (parts);
            // the sections' chords: what your own chord parts play (each section name once)
            juce::StringArray named;
            for (size_t i = 0; i < proc.song.arrangement.sections.size(); ++i)
                if (named.addIfNotAlreadyThere (proc.song.arrangement.sections[i].name)) proc.song.nameChordsFromParts ((int) i, parts);
        }
        plan = proc.song.partsPlan();
        if (proc.song.arrangement.signature != undoFor)
        {
            // a new palette, style or shape: a new map, and the steps back belonged to the old one
            undos.clear();
            redos.clear();
            undoFor = proc.song.arrangement.signature;
        }
        updateUndoButtons();

        // what to draw it for: only redraw (and rewrite the file) when something changed
        juce::String now = proc.song.arrangement.toXml()->toString() + "|" + plan.chordLine() + "|" + juce::String (plan.bpm) + "|" + juce::String (plan.key)
                           + "|" + juce::String (proc.song.patterns.changeCount()) + "/" + juce::String (proc.song.patterns.size());
        for (auto& p : parts) now << "|" << p.label;
        if (now == seen) return;
        seen = now;

        const auto names = songShapeNames (proc.song.keyCompassShape());
        const auto shapes = songShapes (proc.song.keyCompassShape());
        shapeBox.clear (juce::dontSendNotification);
        for (int i = 0; i < names.size() && i < (int) shapes.size(); ++i) shapeBox.addItem (names[i], (int) shapes[(size_t) i] + 1);
        shapeBox.setSelectedId ((int) proc.song.arrangement.shape + 1, juce::dontSendNotification);

        grid.show (hasPalette ? &proc.song.arrangement : nullptr, &parts, &plan, &proc.song.patterns);
        shapeBox.setVisible (hasPalette);
        resetBtn.setVisible (hasPalette);
        blankBtn.setVisible (hasPalette);
        wholeSong.setVisible (hasPalette);
        for (auto* b : { &toStartBtn, &rewindBtn, &playBtn, &pauseBtn, &forwardBtn, &toEndBtn }) b->setVisible (hasPalette);
        for (auto* b : { &undoBtn, &redoBtn }) b->setVisible (hasPalette);
        metronomeBtn.setVisible (hasPalette);
        metronomeBtn.setToggleState (proc.getMetronome(), juce::dontSendNotification);
        loopBtn.setVisible (hasPalette);
        if (hasPalette)         // what the transport plays: the same song as WHOLE SONG
            proc.updateSketch (SongSavantProcessor::SketchMode::song,
                               std::make_shared<const SketchSong> (sketchOfSong (plan, proc.song.arrangement, parts, &proc.song.patterns)));
        if (hasPalette)
        {
            const int bars = proc.song.arrangement.totalBars();
            const int seconds = juce::roundToInt (bars * 4 * 60.0 / juce::jmax (40.0, plan.bpm));
            wholeSong.setFile (writeWholeSong (), juce::String (bars) + " bars, " + juce::String (seconds / 60) + ":" + juce::String (seconds % 60).paddedLeft ('0', 2)
                                                  + " at " + juce::String (juce::roundToInt (plan.bpm)) + " BPM", "No song yet");
        }
        showMix();
        resized();
        showTransport();
        repaint();
    }

    void ArrangePage::changed()
    {
        seen.clear();
        refresh();
    }

    juce::File ArrangePage::writeWholeSong()
    {
        auto* pal = proc.song.currentPalette();
        if (pal == nullptr || proc.song.arrangement.empty()) return {};
        const auto song = arrangeParts (plan, proc.song.arrangement, parts, drumNotesFor (*pal, catalog.get()), &proc.song.patterns);
        const auto file = paths::tempDir().getChildFile ("Starter Parts").getChildFile (juce::File::createLegalFileName (
            "Whole song - " + plan.keyText() + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid"));
        return writeArrangement (plan, proc.song.arrangement, song, file) ? file : juce::File();
    }

    juce::File ArrangePage::writePicked()
    {
        auto* pal = proc.song.currentPalette();
        const auto& a = proc.song.arrangement;
        if (pal == nullptr || a.empty() || grid.picked.empty()) return {};
        const auto drums = drumNotesFor (*pal, catalog.get());
        std::vector<NamedPart> tracks;
        juce::StringArray roles;
        for (int pi = 0; pi < (int) parts.size(); ++pi)
        {
            std::vector<int> sections;
            for (auto& [s, p] : grid.picked) if (p == pi && s >= 0 && s < (int) a.sections.size()) sections.push_back (s);
            if (sections.empty()) continue;
            tracks.push_back (arrangePartSections (plan, a, parts[(size_t) pi], drums, &proc.song.patterns, sections));
            roles.add (parts[(size_t) pi].role);
        }
        if (tracks.empty()) return {};
        const auto file = paths::tempDir().getChildFile ("Starter Parts").getChildFile (juce::File::createLegalFileName (
            roles.joinIntoString (", ") + " - highlighted - " + plan.keyText() + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid"));
        return writeArrangement (plan, a, tracks, file) ? file : juce::File();
    }

    juce::File ArrangePage::writeBit (int section, int partIndex)
    {
        auto* pal = proc.song.currentPalette();
        const auto& a = proc.song.arrangement;
        if (pal == nullptr || a.empty() || partIndex < 0 || partIndex >= (int) parts.size() || section >= (int) a.sections.size()) return {};
        const auto& part = parts[(size_t) partIndex];
        const auto song = arrangePart (plan, a, part, drumNotesFor (*pal, catalog.get()), &proc.song.patterns, section);
        juce::String name = part.role + " - whole song";
        if (section >= 0)
        {
            int bar = 1;
            for (int i = 0; i < section; ++i) bar += a.sections[(size_t) i].bars;
            name = part.role + " - " + a.sections[(size_t) section].name + " (bar " + juce::String (bar) + ")";
        }
        const auto file = paths::tempDir().getChildFile ("Starter Parts").getChildFile (juce::File::createLegalFileName (
            name + " - " + plan.keyText() + " " + juce::String (juce::roundToInt (plan.bpm)) + " BPM.mid"));
        if (section < 0) return writeArrangement (plan, a, song, file) ? file : juce::File();      // with the section markers
        return writeMidiFile (plan, song, file, {}, a.sections[(size_t) section].bars) ? file : juce::File();
    }

    void ArrangePage::sectionMenu (int s, juce::Rectangle<int> area)
    {
        const auto& sections = proc.song.arrangement.sections;
        const int n = (int) sections.size();
        if (s < 0 || s > n) return;

        // what can be added: one more like a section the song has (it plays the same), or a new kind
        const auto inSong = sectionNamesInSong (proc.song.arrangement);
        const auto fresh = newSectionNames (plan.guide, proc.song.arrangement);
        auto addMenu = [&inSong, &fresh] (int base)
        {
            juce::PopupMenu m;
            m.addSectionHeader ("ONE MORE (PLAYS THE SAME)");
            for (int i = 0; i < inSong.size(); ++i) m.addItem (base + i, inSong[i]);
            if (! fresh.isEmpty())
            {
                m.addSectionHeader ("A NEW SECTION");
                for (int i = 0; i < fresh.size(); ++i) m.addItem (base + 500 + i, fresh[i]);
            }
            return m;
        };

        juce::PopupMenu m;
        if (s == n)
        {
            m.addSectionHeader ("THE END OF THE SONG");
            m.addSubMenu ("Add a section at the end", addMenu (2000));
        }
        else
        {
            m.addSectionHeader (sections[(size_t) s].name + "  (" + juce::String (sections[(size_t) s].bars) + " bars)");
            m.addSubMenu ("Add a section before", addMenu (1000));
            m.addSubMenu ("Add a section after", addMenu (2000));
            m.addSeparator();
            // its length: bars added to (or taken off) the end, or a length picked; every part in the section goes with it
            const int bars = sections[(size_t) s].bars;
            auto barsText = [] (int b) { return juce::String (b) + (b == 1 ? " bar" : " bars"); };
            juce::PopupMenu more, fewer, lengths;
            more.addSectionHeader ("AT THE END, FOR EVERY PART");
            fewer.addSectionHeader ("FROM THE END, FOR EVERY PART");
            for (int b : { 1, 2, 4, 8 })
            {
                more.addItem (300 + b, barsText (b) + " more  (" + barsText (bars + b) + ")", bars + b <= 64);
                fewer.addItem (400 + b, barsText (b) + " fewer  (" + barsText (bars - b) + ")", bars - b >= 1);
            }
            juce::Array<int> sizes { 2, 4, 8, 12, 16, 24, 32 };
            if (! sizes.contains (bars)) { sizes.add (bars); sizes.sort(); }
            for (int b : sizes) lengths.addItem (100 + b, barsText (b), true, bars == b);
            m.addSubMenu ("Add bars", more, bars < 64);
            m.addSubMenu ("Remove bars", fewer, bars > 1);
            m.addSubMenu ("Length", lengths);
            m.addItem (5, "Type the number of bars...");
            m.addItem (1, "Copy this section (right after it)");
            m.addItem (6, "Copy its chords to...", sectionNamesInSong (proc.song.arrangement).size() > 1);
            m.addItem (7, "Loop this section");
            m.addItem (2, "Move left", s > 0);
            m.addItem (3, "Move right", s + 1 < n);
            m.addSeparator();
            m.addItem (4, "Delete this section", n > 1);
        }
        juce::Component::SafePointer<ArrangePage> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (area), [safe, s, inSong, fresh, area] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r >= 1000)
            {
                const int at = r >= 2000 ? s + (s < (int) safe->proc.song.arrangement.sections.size() ? 1 : 0) : s;
                const int i = (r % 1000) % 500;
                const auto& names = (r % 1000) >= 500 ? fresh : inSong;
                if (i < names.size()) safe->addSectionAt (at, names[i]);
                return;
            }
            if (r > 400)       safe->changeBars (s, -(r - 400));
            else if (r > 300)  safe->changeBars (s, r - 300);
            else if (r > 100)  safe->edit ([s, r] (Arrangement& a) { setSectionBars (a, s, r - 100); });
            else if (r == 1)   safe->edit ([s] (Arrangement& a) { copySection (a, s); });
            else if (r == 2)   safe->moveSectionTo (s, s - 1);
            else if (r == 3)   safe->moveSectionTo (s, s + 2);
            else if (r == 4)   safe->deleteSection (s);
            else if (r == 5)   safe->typeBars (s, safe->getLocalArea (nullptr, area));
            else if (r == 6)   safe->copyChords (s, safe->getLocalArea (nullptr, area));
            else if (r == 7)   safe->loopSection (s);
        });
    }

    //==============================================================================
    // Changing the map: every change is one step for UNDO
    void ArrangePage::edit (const std::function<void (Arrangement&)>& change)
    {
        auto before = proc.song.arrangement;
        change (proc.song.arrangement);
        if (proc.song.arrangement.toXml()->isEquivalentTo (before.toXml().get(), false)) return;   // (nothing changed)
        note.clear();
        undos.push_back ({ std::move (before), nullptr });
        if (undos.size() > 200) undos.erase (undos.begin());
        redos.clear();
        lastCell = { -1, -1 };
        undoFor = proc.song.arrangement.signature;
        changed();
    }

    void ArrangePage::moveSectionTo (int section, int gap)
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        edit ([section, gap] (Arrangement& a) { ss::moveSectionTo (a, section, gap); });
    }

    void ArrangePage::addSectionAt (int at, const juce::String& name)
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        edit ([this, at, name] (Arrangement& a) { ss::addSection (a, at, name, plan, parts); });
    }

    void ArrangePage::changeBars (int section, int by)
    {
        edit ([section, by] (Arrangement& a)
        {
            if (section >= 0 && section < (int) a.sections.size()) setSectionBars (a, section, a.sections[(size_t) section].bars + by);
        });
    }

    void ArrangePage::deleteSection (int section)
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        edit ([section] (Arrangement& a) { removeSection (a, section); });
    }

    void ArrangePage::typeBars (int section, juce::Rectangle<int> near)
    {
        const auto& sections = proc.song.arrangement.sections;
        if (section < 0 || section >= (int) sections.size()) return;
        barsSection = section;
        // under the section's name, kept inside the page
        auto r = juce::Rectangle<int> (240, 108).withPosition (near.getX(), near.getBottom() + 6);
        r = r.constrainedWithin (getLocalBounds().reduced (8));
        barsPrompt.setBounds (r);
        barsPrompt.start (sections[(size_t) section].name, sections[(size_t) section].bars);
    }

    void ArrangePage::toggleMute (int part)
    {
        if (part < 0 || part >= (int) parts.size()) return;
        auto& m = proc.song.mutedParts;
        const auto& role = parts[(size_t) part].role;
        if (m.contains (role)) m.removeString (role); else m.add (role);
        showMix();
    }

    void ArrangePage::toggleSolo (int part)
    {
        if (part < 0 || part >= (int) parts.size()) return;
        auto& s = proc.song.soloedParts;
        const auto& role = parts[(size_t) part].role;
        if (s.contains (role)) s.removeString (role); else s.add (role);
        showMix();
    }

    void ArrangePage::setLooping (bool on)
    {
        auto& song = proc.song;
        const double length = proc.songLength();
        if (on && (song.loopTo <= song.loopFrom || song.loopFrom >= length))
        {
            // round the section the playhead is in
            const double at = proc.songPosition();
            double start = 0.0;
            for (auto& sec : song.arrangement.sections)
            {
                const double end = start + sec.bars * 4.0;
                if (at < end - 1.0e-6) { song.loopFrom = start; song.loopTo = end; break; }
                start = end;
            }
            if (song.loopTo <= song.loopFrom) { song.loopFrom = 0.0; song.loopTo = juce::jmax (4.0, length); }
        }
        song.looping = on;
        showMix();
    }

    void ArrangePage::loopSection (int section)
    {
        const auto& secs = proc.song.arrangement.sections;
        if (section < 0 || section >= (int) secs.size()) return;
        double start = 0.0;
        for (int i = 0; i < section; ++i) start += secs[(size_t) i].bars * 4.0;
        proc.song.loopFrom = start;
        proc.song.loopTo = start + secs[(size_t) section].bars * 4.0;
        proc.song.looping = true;
        if (proc.songPosition() < proc.song.loopFrom || proc.songPosition() >= proc.song.loopTo) proc.songMoveTo (proc.song.loopFrom);
        showMix();
    }

    void ArrangePage::showMix()
    {
        // (a track that isn't in this palette any more is forgotten)
        auto keepOnly = [this] (juce::StringArray& roles)
        {
            for (int i = roles.size(); --i >= 0;)
            {
                bool found = false;
                for (auto& p : parts) found = found || p.role == roles[i];
                if (! found && ! parts.empty()) roles.remove (i);
            }
        };
        keepOnly (proc.song.mutedParts);
        keepOnly (proc.song.soloedParts);
        grid.setMix (&proc.song.mutedParts, &proc.song.soloedParts);
        grid.setLoop (proc.song.looping, proc.song.loopFrom, proc.song.loopTo);
        loopBtn.setToggleState (proc.song.looping, juce::dontSendNotification);
        proc.songMixChanged();
    }

    void ArrangePage::addPartMenu (juce::Rectangle<int> area)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("ADD A PART (IT GETS A CARD OF SOUNDS ON SONG)");
        const auto kinds = addablePartKinds();
        for (int i = 0; i < kinds.size(); ++i) m.addItem (1 + i, kinds[i]);
        // delete a part (any), or bring back one you deleted
        juce::StringArray roles, deleted = proc.song.deletedParts;
        for (auto& p : parts) roles.add (p.role);
        m.addSeparator();
        juce::PopupMenu del, back;
        for (int i = 0; i < roles.size(); ++i) del.addItem (100 + i, roles[i]);
        for (int i = 0; i < deleted.size(); ++i) back.addItem (200 + i, deleted[i]);
        m.addSubMenu ("Delete a part", del, roles.size() > 1);
        m.addSubMenu ("Bring back a part you deleted", back, ! deleted.isEmpty());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (area),
                         [safe = juce::Component::SafePointer<ArrangePage> (this), kinds, roles, deleted] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r >= 200 && r - 200 < deleted.size()) safe->bringBackPart (deleted[r - 200]);
            else if (r >= 100 && r - 100 < roles.size()) safe->deletePart (roles[r - 100]);
            else if (r - 1 < kinds.size()) safe->addPart (kinds[r - 1]);
        });
    }

    juce::String ArrangePage::addPart (const juce::String& kind)
    {
        if (catalog == nullptr) catalog = proc.catalog.catalog();
        if (catalog == nullptr) return {};
        const auto role = proc.song.addPart (*catalog, kind);
        if (role.isEmpty()) return {};
        undos.clear();                                       // (the map's steps were for the parts before)
        redos.clear();
        changed();
        undoFor = proc.song.arrangement.signature;
        return role;
    }

    void ArrangePage::removePart (const juce::String& role)
    {
        if (catalog == nullptr) catalog = proc.catalog.catalog();
        if (catalog == nullptr) return;
        proc.song.mutedParts.removeString (role);
        proc.song.soloedParts.removeString (role);
        proc.song.removePart (*catalog, role);
        undos.clear();
        redos.clear();
        changed();
        undoFor = proc.song.arrangement.signature;
    }

    void ArrangePage::partMenu (int part, juce::Rectangle<int> area)
    {
        if (part < 0 || part >= (int) parts.size()) return;
        const auto role = parts[(size_t) part].role;
        juce::PopupMenu m;
        m.addSectionHeader (role.toUpperCase());
        m.addItem (1, "Highlight all its sections (to drag them out together, or onto another part to copy them)");
        if (parts[(size_t) part].type == PartType::drums)
            m.addItem (3, "Each drum on its own DAW track... (drag one drum at a time, the whole song)");
        m.addSeparator();
        m.addItem (2, "Delete this part" + juce::String (parts.size() > 1 ? "" : " (it's the only one)"), parts.size() > 1);
        if (! proc.song.deletedParts.isEmpty())
        {
            juce::PopupMenu back;
            for (int i = 0; i < proc.song.deletedParts.size(); ++i) back.addItem (100 + i, proc.song.deletedParts[i]);
            m.addSubMenu ("Bring back a part you deleted", back);
        }
        const auto deleted = proc.song.deletedParts;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (area),
                         [safe = juce::Component::SafePointer<ArrangePage> (this), part, role, deleted] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r == 1) safe->grid.pickPart (part);
            else if (r == 3) { if (safe->onDrumsOneByOne) safe->onDrumsOneByOne (role); }
            else if (r == 2) safe->deletePart (role);
            else if (r >= 100 && r - 100 < deleted.size()) safe->bringBackPart (deleted[r - 100]);
        });
    }

    bool ArrangePage::deletePart (const juce::String& role)
    {
        if (catalog == nullptr) catalog = proc.catalog.catalog();
        if (catalog == nullptr) return false;
        grid.clearPicked();
        if (! proc.song.deletePart (*catalog, role)) return false;
        undos.clear();                                       // (the map's steps were for the parts before)
        redos.clear();
        note = role + " deleted (+ ADD PART > Bring back a part you deleted brings it back, with your notes)";
        changed();
        undoFor = proc.song.arrangement.signature;
        return true;
    }

    void ArrangePage::bringBackPart (const juce::String& role)
    {
        if (catalog == nullptr) catalog = proc.catalog.catalog();
        if (catalog == nullptr) return;
        proc.song.bringBackPart (*catalog, role);
        undos.clear();
        redos.clear();
        note = role + " is back (click its boxes to bring it in where it should play)";
        changed();
        undoFor = proc.song.arrangement.signature;
    }

    void ArrangePage::dragOut (const juce::File& f)
    {
        if (onDragOutForTests) { dragout::starting (f); onDragOutForTests (f); return; }
        dragFileOut (f, &grid);
    }

    bool ArrangePage::copyBox (int fromSection, int fromPart, int toSection, int toPart)
    {
        return copyBoxes ({ { { fromSection, fromPart }, { toSection, toPart } } });
    }

    bool ArrangePage::copyBoxesTo (const std::vector<std::pair<int, int>>& boxes, juce::Point<int> held, juce::Point<int> to)
    {
        std::vector<std::pair<juce::Point<int>, juce::Point<int>>> fromTo;
        const auto by = to - held;
        for (auto& [s, p] : boxes) fromTo.push_back ({ { s, p }, juce::Point<int> (s, p) + by });
        return copyBoxes (fromTo);
    }

    bool ArrangePage::copyBoxes (const std::vector<std::pair<juce::Point<int>, juce::Point<int>>>& fromTo)
    {
        auto& a = proc.song.arrangement;
        auto* pal = proc.song.currentPalette();
        auto say = [this] (const juce::String& text) { note = text; repaint (transportHint.getSmallestIntegerContainer()); return false; };
        if (pal == nullptr) return false;
        const int sections = (int) a.sections.size(), count = (int) parts.size();
        auto onMap = [&] (juce::Point<int> c) { return c.x >= 0 && c.y >= 0 && c.x < sections && c.y < count; };
        // the notes as each box plays them, all read before any is stored (a box can be copied from and onto at once)
        struct Copy { juce::Point<int> from, to; Pattern pattern; };
        std::vector<Copy> copies;
        const auto kit = drumNotesFor (*pal, catalog.get());
        juce::String why;
        int leftOut = 0;
        for (auto& [f, t] : fromTo)
        {
            if (! onMap (f) || f == t) continue;
            const auto& from = parts[(size_t) f.y];
            if (a.sections[(size_t) f.x].modeFor (from.role).isEmpty())
            {
                why = "The " + from.role + " doesn't play in that " + a.sections[(size_t) f.x].name + ": nothing to copy";
                continue;                                    // (an empty box: nothing to copy, and nothing switched off)
            }
            if (! onMap (t)) { ++leftOut; continue; }
            const auto& into = parts[(size_t) t.y];
            if ((from.type == PartType::drums) != (into.type == PartType::drums) || ! ArrangementGrid::editable (into))
            {
                why = from.type == PartType::drums ? "Drums copy only onto drums" : "Only drums copy onto drums";
                ++leftOut;
                continue;
            }
            copies.push_back ({ f, t, proc.song.patternAt (f.x, from, kit) });
        }
        if (copies.empty()) return why.isNotEmpty() ? say (why) : false;

        MapStep step { a, std::make_shared<PatternBook> (proc.song.patterns) };
        for (auto& c : copies) proc.song.storePattern (c.to.x, parts[(size_t) c.to.y], c.pattern);
        undos.push_back (std::move (step));
        if (undos.size() > 200) undos.erase (undos.begin());
        redos.clear();
        lastCell = { -1, -1 };
        undoFor = a.signature;
        const auto& first = copies.front();
        const auto& from = parts[(size_t) first.from.y];
        const auto& into = parts[(size_t) first.to.y];
        if (copies.size() == 1)
            note = "The " + from.role + " in the " + a.sections[(size_t) first.from.x].name + " copied to the " + into.role + " in the "
                   + a.sections[(size_t) first.to.x].name + " (every " + a.sections[(size_t) first.to.x].patternFor (into.role) + " plays it; UNDO takes it back)";
        else
        {
            // one part onto another, the same sections (the keys onto the pad, say): said that way; otherwise, how many
            bool samePair = true, sameSections = true;
            for (auto& c : copies)
            {
                samePair = samePair && c.from.y == first.from.y && c.to.y == first.to.y;
                sameSections = sameSections && c.from.x == c.to.x;
            }
            note = samePair && sameSections
                       ? "The " + from.role + " copied to the " + into.role + " in " + juce::String ((int) copies.size()) + " sections (UNDO takes it back)"
                       : juce::String ((int) copies.size()) + " boxes copied where you let go (UNDO takes them back)";
        }
        if (leftOut > 0)
            note << ". " << leftOut << (leftOut == 1 ? " box was" : " boxes were") << " left out (off the map, or drums onto another part)";
        changed();
        return true;
    }

    void ArrangePage::copyChords (int section, juce::Rectangle<int> near)
    {
        const auto& a = proc.song.arrangement;
        if (section < 0 || section >= (int) a.sections.size()) return;
        auto names = sectionNamesInSong (a);
        names.removeString (a.sections[(size_t) section].name);
        if (names.isEmpty()) return;
        copyPanel.onDone = [this, section] (const juce::StringArray& picked) { copyChordsTo (section, picked); };
        copyPanel.setSize (420, 10);
        copyPanel.start ("COPY THE " + a.sections[(size_t) section].name.toUpperCase() + "'S CHORDS TO:", names);
        auto r = copyPanel.getBounds().withPosition (near.getX(), near.getBottom() + 6);
        copyPanel.setBounds (r.constrainedWithin (getLocalBounds().reduced (8)));
    }

    void ArrangePage::copyChordsTo (int section, const juce::StringArray& names)
    {
        // the chords: one step for UNDO; then your own notes in those sections follow them
        std::vector<std::pair<int, std::vector<Chord>>> before;
        for (auto& name : names)
            for (size_t i = 0; i < proc.song.arrangement.sections.size(); ++i)
                if (proc.song.arrangement.sections[i].name == name)
                {
                    before.push_back ({ (int) i, chordsByStep (plan, proc.song.arrangement.sections[i]) });
                    break;
                }
        edit ([this, section, names] (Arrangement& a) { for (auto& name : names) copySectionChords (a, plan, section, name); });
        for (auto& [i, chords] : before)
            proc.song.followChords (i, chords, chordsByStep (plan, proc.song.arrangement.sections[(size_t) i]), {}, 1.0 / stepsPerBeat);
        changed();
    }

    void ArrangePage::blankMap()
    {
        // a blank song: one empty section, nothing plays, everything yours (the full song waits in the shape box).
        // Already in one: its map starts again from one empty section (UNDO brings it back).
        if (proc.song.songShape != SongShape::blank) setShape (SongShape::blank);
        else edit ([this] (Arrangement&) { proc.song.resetArrangement (parts); });
    }

    //==============================================================================
    BarsPrompt::BarsPrompt()
    {
        box.setInputRestrictions (2, "0123456789");
        box.setJustification (juce::Justification::centred);
        box.setFont (sans (20.0f, true));
        box.setIndents (6, 4);
        box.setTextToShowWhenEmpty ("8", pal().muted);
        box.onReturnKey = [this] { finish (true); };
        box.onEscapeKey = [this] { finish (false); };
        box.onFocusLost = [this] { if (open) finish (true); };
        addAndMakeVisible (box);
    }

    void BarsPrompt::start (const juce::String& sectionName, int bars)
    {
        title = sectionName.toUpperCase() + ": HOW MANY BARS?";
        open = true;
        box.setText (juce::String (bars), false);
        setVisible (true);
        toFront (false);
        repaint();
        box.grabKeyboardFocus();
        box.selectAll();
    }

    void BarsPrompt::finish (bool keep)
    {
        if (! open) return;
        open = false;
        setVisible (false);
        const int bars = box.getText().trim().getIntValue();
        if (keep && bars >= 1 && onDone) onDone (juce::jlimit (1, 64, bars));
    }

    void BarsPrompt::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat();
        g.setColour (p.panelHi);
        g.fillRoundedRectangle (r.reduced (1.0f), 12.0f);
        g.setColour (p.gold.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (1.0f), 12.0f, 1.5f);
        auto in = r.reduced (14.0f, 10.0f);
        g.setFont (sans (12.0f, true));
        g.drawText (title, in.removeFromTop (18.0f), juce::Justification::centredLeft, true);
        g.setColour (p.muted);
        g.setFont (sans (11.5f));
        g.drawText ("1 to 64, then Enter (Esc: never mind)", in.removeFromBottom (16.0f), juce::Justification::centredLeft, true);
    }

    void BarsPrompt::resized()
    {
        box.setBounds (getLocalBounds().reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (30));
    }

    juce::Rectangle<float> ArrangePage::tutorialArea (const juce::String& key) const
    {
        if (key == "top") return topPanel;
        if (key == "tips") return tipsArea;
        if (key == "transport") return transportInfo;
        return {};
    }

    void ArrangePage::showSection (int section)
    {
        refresh();
        grid.highlight (section);
        const float x = grid.sectionX (section);
        if (x >= 0.0f && grid.getWidth() > view.getWidth())
            view.setViewPosition (juce::jlimit (0, grid.getWidth() - view.getWidth(), (int) x - (int) ArrangementGrid::labelW - 20), view.getViewPositionY());
    }

    void ArrangePage::undo()
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        if (undos.empty()) return;
        auto step = undos.back();
        undos.pop_back();
        redos.push_back ({ proc.song.arrangement, step.patterns != nullptr ? std::make_shared<PatternBook> (proc.song.patterns) : nullptr });
        proc.song.arrangement = step.map;
        if (step.patterns != nullptr) proc.song.patterns = *step.patterns;
        lastCell = { -1, -1 };
        changed();
    }

    void ArrangePage::redo()
    {
        grid.clearPicked();                                  // (the sections move: the highlights would land elsewhere)
        if (redos.empty()) return;
        auto step = redos.back();
        redos.pop_back();
        undos.push_back ({ proc.song.arrangement, step.patterns != nullptr ? std::make_shared<PatternBook> (proc.song.patterns) : nullptr });
        proc.song.arrangement = step.map;
        if (step.patterns != nullptr) proc.song.patterns = *step.patterns;
        lastCell = { -1, -1 };
        changed();
    }

    void ArrangePage::updateUndoButtons()
    {
        undoBtn.setEnabled (! undos.empty());
        redoBtn.setEnabled (! redos.empty());
    }

    bool ArrangePage::keyPressed (const juce::KeyPress& key)
    {
        const auto mods = key.getModifiers();
        if (key == juce::KeyPress::escapeKey && ! grid.picked.empty()) { grid.clearPicked(); return true; }
        if (! mods.isCommandDown()) return false;
        const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
        const int code = key.getKeyCode();
        const bool z = c == 'z' || code == 'Z' || code == 'z', y = c == 'y' || code == 'Y' || code == 'y';
        if (z && ! mods.isShiftDown()) { undo(); return true; }
        if (y || (z && mods.isShiftDown())) { redo(); return true; }
        return false;
    }

    void ArrangePage::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        drawPanel (g, topPanel);
        auto t = titleArea;
        g.setColour (p.text);
        g.setFont (serif (24.0f));
        g.drawText ("Arrangement map", t.removeFromTop (30.0f), juce::Justification::centredLeft);
        g.setColour (p.muted);
        g.setFont (sans (12.5f));
        // (narrow: without the style's name, which the box at the bottom shows)
        const juce::String how = "Click a box to switch a part on or off. Drag a section's name to move it; right-click a section to add or delete one.";
        g.drawFittedText (hasPalette ? (t.getWidth() > 450.0f ? plan.guide.name + ": which parts play where. " + how : how)
                                     : juce::String ("The map uses your palette's parts."), t.toNearestInt(), juce::Justification::centredLeft, 2, 0.95f);

        if (! hasPalette)
        {
            g.setColour (p.dim);
            g.setFont (serif (20.0f));
            g.drawFittedText ("Describe your song on the SONG page and click FIND MY SOUNDS first.\nThe map then lays your parts out across the song.",
                              emptyArea.toNearestInt(), juce::Justification::centred, 3);
            return;
        }

        // where the playhead is: the bar, the section, the time
        {
            auto box = transportInfo;
            g.setColour (p.panelHi.withAlpha (0.6f));
            g.fillRoundedRectangle (box, box.getHeight() * 0.5f);
            g.setColour (p.gold.withAlpha (0.5f));
            g.drawRoundedRectangle (box.reduced (0.5f), box.getHeight() * 0.5f, 1.0f);
            auto in = box.reduced (18.0f, 0.0f);
            const auto bits = juce::StringArray::fromTokens (shownPosition, "|", {});
            const juce::Colour colours[] = { p.gold, p.text, p.muted };
            for (int i = 0; i < bits.size() && i < 3; ++i)
            {
                const auto bit = bits[i].trim();
                const auto font = sans (i == 0 ? 15.0f : 14.0f, i < 2);
                const float w = juce::GlyphArrangement::getStringWidth (font, bit) + 2.0f;
                g.setColour (colours[i]);
                g.setFont (font);
                g.drawText (bit, in.removeFromLeft (juce::jmin (w, in.getWidth())), juce::Justification::centredLeft, false);
                if (i + 1 < bits.size() && i < 2)
                {
                    g.setColour (p.dim);
                    g.fillEllipse (in.getX() + 9.0f, in.getCentreY() - 2.0f, 4.0f, 4.0f);
                    in.removeFromLeft (22.0f);
                }
            }
            // what moves it
            const auto dawName = proc.dawName().isNotEmpty() ? proc.dawName() : juce::String ("your DAW");
            g.setColour (p.dim);
            g.setFont (sans (12.5f));
            const auto hint = proc.songFollowsDaw() ? "Playing along with " + dawName + ": move it with " + dawName + "'s own buttons"
                                                    : juce::String ("Click the bar ruler to move the playhead");
            if (note.isNotEmpty() && ! proc.songFollowsDaw())
            {
                // what just happened (a box copied, or why not)
                g.setColour (p.gold);
                g.drawFittedText (note, transportHint.toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
            }
            else if (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), hint) <= transportHint.getWidth() || proc.songFollowsDaw())
                g.drawText (hint, transportHint, juce::Justification::centredLeft, true);
        }

        // how songs in this style are built
        drawPanel (g, tipsArea, 14.0f);
        auto in = tipsArea.reduced (18.0f, 12.0f);
        g.setColour (p.gold);
        g.setFont (sans (12.0f, true));
        if (proc.song.arrangement.shape == SongShape::blank)
        {
            g.drawText ("YOUR BLANK SONG: YOUR SECTIONS, YOUR CHORDS, YOUR NOTES", in.removeFromTop (20.0f), juce::Justification::centredLeft, true);
            drawParagraph (g, "1. Add sections with + ADD SECTION, or right-click a section (Add a section before / after); drag a section's name "
                              "to move it, and right-click for Add bars, Remove bars or Type the number of bars.   2. Double-click a box to write that part there in the piano roll: "
                              "click the chords along its top to pick your own for each bar (notes there move with them), then STAMP CHORDS (THIS BAR) or draw your notes. A part "
                              "comes in where you write it.   3. Nothing plays that you didn't write. Your full song is kept: pick it in the box above "
                              "to go back.", in, sans (13.0f), p.text);
            return;
        }
        g.drawText (("How " + plan.guide.name + " songs are built").toUpperCase(), in.removeFromTop (20.0f), juce::Justification::centredLeft, true);
        juce::String tips;
        for (auto& line : plan.guide.arrangement) tips << line << ".   ";
        tips << "The drums box steps through light, groove, build and full; drag WHOLE SONG into Cubase for a track per part and a marker per section.";
        drawParagraph (g, tips, in, sans (13.0f), p.text);
    }

    void ArrangePage::resized()
    {
        auto r = getLocalBounds().toFloat().reduced (24.0f, 0.0f).withTrimmedBottom (16.0f);
        topPanel = r.removeFromTop (84.0f);
        {
            auto in = topPanel.reduced (20.0f, 14.0f);
            wholeSong.setBounds (in.removeFromRight (280.0f).withSizeKeepingCentre (280.0f, 52.0f).toNearestInt());
            in.removeFromRight (10.0f);
            const bool narrow = in.getWidth() < 900.0f;           // (a small window: room left for the words)
            const float btnW = narrow ? 116.0f : 130.0f, boxW = narrow ? 168.0f : 200.0f;
            resetBtn.setBounds (in.removeFromRight (btnW).withSizeKeepingCentre (btnW, 38.0f).toNearestInt());
            in.removeFromRight (8.0f);
            blankBtn.setBounds (in.removeFromRight (btnW).withSizeKeepingCentre (btnW, 38.0f).toNearestInt());
            in.removeFromRight (8.0f);
            shapeBox.setBounds (in.removeFromRight (boxW).withSizeKeepingCentre (boxW, 36.0f).toNearestInt());
            titleArea = in;
        }
        r.removeFromTop (12.0f);

        // the transport: to the start, rewind, play / stop, pause, fast forward, to the end; then where the playhead is
        {
            auto row = r.removeFromTop (50.0f);
            for (auto* b : { &toStartBtn, &rewindBtn, &playBtn, &pauseBtn, &forwardBtn, &toEndBtn })
            {
                const float size = b == &playBtn ? 50.0f : 42.0f;
                b->setBounds (row.removeFromLeft (size).withSizeKeepingCentre (size, size).toNearestInt());
                row.removeFromLeft (8.0f);
            }
            redoBtn.setBounds (row.removeFromRight (84.0f).withSizeKeepingCentre (84.0f, 36.0f).toNearestInt());
            row.removeFromRight (8.0f);
            undoBtn.setBounds (row.removeFromRight (84.0f).withSizeKeepingCentre (84.0f, 36.0f).toNearestInt());
            row.removeFromRight (12.0f);
            metronomeBtn.setBounds (row.removeFromRight (120.0f).withSizeKeepingCentre (120.0f, 34.0f).toNearestInt());
            row.removeFromRight (8.0f);
            loopBtn.setBounds (row.removeFromRight (80.0f).withSizeKeepingCentre (80.0f, 34.0f).toNearestInt());
            row.removeFromRight (12.0f);
            row.removeFromLeft (10.0f);
            const float infoW = juce::jmin (380.0f, row.getWidth());
            transportInfo = row.removeFromLeft (infoW).withSizeKeepingCentre (infoW, 40.0f);
            row.removeFromLeft (16.0f);
            transportHint = row;
        }
        r.removeFromTop (8.0f);
        emptyArea = r;
        tipsArea = r.removeFromBottom (juce::jmin (130.0f, r.getHeight() * 0.25f));
        r.removeFromBottom (12.0f);
        view.setBounds (r.toNearestInt());
        grid.layout (view.getWidth(), view.getHeight() - (grid.getWidth() > view.getWidth() ? view.getScrollBarThickness() : 0));
    }
}
