#include "Widgets.h"
#include <cmath>

namespace ss::ui
{
    //==============================================================================
    PillButton::PillButton (const juce::String& buttonText, Style s) : juce::Button (buttonText), style (s)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void PillButton::mouseDown (const juce::MouseEvent& e)
    {
        if (onRightClick && e.mods.isPopupMenu()) { onRightClick(); return; }
        juce::Button::mouseDown (e);
    }

    void PillButton::mouseUp (const juce::MouseEvent& e)
    {
        if (onRightClick && e.mods.isPopupMenu()) return;
        juce::Button::mouseUp (e);
    }

    void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const float radius = r.getHeight() * 0.5f;
        const bool on = getToggleState();
        const float alpha = isEnabled() ? 1.0f : 0.38f;
        juce::Path path;
        path.addRoundedRectangle (r, radius);

        if (style == Style::gold)
        {
            if (isEnabled())
                juce::DropShadow (p.gold.withAlpha (over ? 0.55f : 0.35f), over ? 18 : 12, {}).drawForPath (g, path);
            juce::ColourGradient grad (p.gold.brighter (over ? 0.15f : 0.0f), r.getX(), r.getY(), p.goldDeep, r.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.setOpacity (alpha);
            g.fillPath (path);
            g.setColour (juce::Colours::white.withAlpha (0.35f * alpha));
            g.strokePath (path, juce::PathStrokeType (1.0f));
            g.setColour (p.goldText.withAlpha (alpha));
        }
        else if (style == Style::outline)
        {
            g.setColour (p.panelHi.withAlpha ((over ? 0.95f : 0.6f) * alpha));
            g.fillPath (path);
            juce::ColourGradient edge (p.gold.withAlpha (alpha), r.getX(), r.getY(), p.purple.withAlpha (alpha), r.getRight(), r.getBottom(), false);
            g.setGradientFill (edge);
            g.strokePath (path, juce::PathStrokeType (1.4f));
            g.setColour (p.text.withAlpha (alpha));
        }
        else
        {
            const auto onColour = getComponentID() == "bad" ? p.bad : getComponentID() == "tab" ? p.gold : p.good;
            const auto fill = on ? onColour.withAlpha (0.22f) : p.panelHi.withAlpha (over ? 0.9f : 0.55f);
            g.setColour (fill.withMultipliedAlpha (alpha));
            g.fillPath (path);
            g.setColour ((on ? onColour : p.dim).withAlpha (alpha));
            g.strokePath (path, juce::PathStrokeType (1.0f));
            g.setColour ((on ? p.text : p.muted).withAlpha (alpha));
        }

        if (down) r = r.translated (0.0f, 1.0f);
        g.setFont (sans (textHeight > 0.0f ? textHeight : juce::jmin (15.0f, r.getHeight() * 0.42f), true));
        g.drawText (getButtonText(), r, juce::Justification::centred);
    }

    //==============================================================================
    DragChip::DragChip (const juce::String& t, Kind k) : title (t), kind (k) {}

    void DragChip::setFile (const juce::File& f, const juce::String& l, const juce::String& why)
    {
        file = f;
        label = l;
        reason = why;
        setMouseCursor (hasFile() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        setTooltip (hasFile() ? "Drag this into Cubase: " + file.getFileName() : reason);
        repaint();
    }

    void DragChip::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const bool live = hasFile();
        const bool over = live && isMouseOver();

        juce::Path box;
        box.addRoundedRectangle (r, 12.0f);
        g.setColour (p.panelHi.withAlpha (over ? 0.95f : 0.65f));
        g.fillPath (box);
        g.setColour ((live ? (over ? p.gold : p.blue.withAlpha (0.7f)) : p.dim.withAlpha (0.5f)));
        const float dashes[] = { 5.0f, 4.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, box, dashes, 2);
        g.fillPath (dashed);

        // icon
        auto icon = r.removeFromLeft (r.getHeight()).reduced (12.0f);
        g.setGradientFill (juce::ColourGradient (live ? p.blue : p.dim, icon.getX(), icon.getY(), live ? p.purple : p.dim.darker(), icon.getRight(), icon.getBottom(), false));
        g.fillEllipse (icon);
        g.setColour (live ? p.text : p.muted);
        auto in = icon.reduced (icon.getWidth() * 0.27f);
        if (kind == Kind::midi)
        {
            // three little note bars
            const float w = in.getWidth() / 5.0f;
            for (int i = 0; i < 3; ++i)
                g.fillRoundedRectangle (in.getX() + (float) i * w * 2.0f, in.getY() + in.getHeight() * (0.15f * (float) i), w, in.getHeight() * (1.0f - 0.15f * (float) i), 1.5f);
        }
        else
        {
            // a sliders glyph
            for (int i = 0; i < 3; ++i)
            {
                const float x = in.getX() + in.getWidth() * (0.15f + 0.35f * (float) i);
                g.drawLine (x, in.getY(), x, in.getBottom(), 1.6f);
                const float y = in.getY() + in.getHeight() * (i == 1 ? 0.25f : 0.65f);
                g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
            }
        }

        // text
        auto right = r.removeFromRight (78.0f);
        r.removeFromLeft (4.0f);
        auto top = r.removeFromTop (r.getHeight() * 0.5f);
        g.setColour (live ? p.text : p.muted);
        g.setFont (sans (16.0f, true));
        g.drawText (title, top.withTrimmedTop (4.0f), juce::Justification::bottomLeft, true);
        g.setColour (live ? p.muted : p.dim);
        g.setFont (sans (13.0f));
        g.drawFittedText (live ? label : reason, r.toNearestInt().withTrimmedBottom (2), juce::Justification::topLeft, 2, 0.85f);

        // drag handle
        if (live)
        {
            g.setColour (over ? p.gold : p.muted);
            g.setFont (sans (12.0f, true));
            g.drawText ("DRAG", right.removeFromBottom (right.getHeight() * 0.45f), juce::Justification::centredTop);
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 2; ++col)
                    g.fillEllipse (right.getCentreX() - 5.0f + (float) col * 8.0f, right.getBottom() - 10.0f - (float) row * 7.0f, 3.5f, 3.5f);
        }
    }

    //==============================================================================
    namespace dragout
    {
        struct Out { juce::String path; juce::uint32 started = 0, ended = 0; bool done = false; };

        static std::vector<Out>& list()
        {
            static std::vector<Out> outs;          // (plain data: nothing in here needs JUCE when it goes)
            return outs;
        }

        static bool stillOn (const Out& o, juce::uint32 now)
        {
            if (o.done) return now - o.ended < 5000;
            return now - o.started < 10 * 60 * 1000;     // (a drag whose end never came: not for ever)
        }

        void starting (const juce::File& f)
        {
            auto& l = list();
            const auto now = juce::Time::getMillisecondCounter();
            l.erase (std::remove_if (l.begin(), l.end(), [&] (const Out& o) { return ! stillOn (o, now) || o.path == f.getFullPathName(); }),
                     l.end());
            l.push_back ({ f.getFullPathName(), now, 0, false });
        }

        void ended (const juce::File& f, juce::uint32 atMs)
        {
            for (auto& o : list())
                if (o.path == f.getFullPathName() && ! o.done) { o.done = true; o.ended = atMs; }
        }

        bool isOurs (const juce::String& path)
        {
            const auto now = juce::Time::getMillisecondCounter();
            const auto full = juce::File (path).getFullPathName();
            for (auto& o : list())
                if (o.path == full && stillOn (o, now)) return true;
            return false;
        }

        juce::StringArray othersOnly (const juce::StringArray& files)
        {
            juce::StringArray rest;
            for (auto& f : files) if (! isOurs (f)) rest.add (f);
            return rest;
        }
    }

    void dragFileOut (const juce::File& file, juce::Component* from, std::function<void()> whenDone)
    {
        dragout::starting (file);
        if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, from,
                                                                          [file, whenDone] { dragout::ended (file); if (whenDone) whenDone(); }))
        {
            dragout::ended (file);
            if (whenDone) whenDone();
        }
    }

    //==============================================================================
    void DragChip::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() && onRightClick) onRightClick();
    }

    void DragChip::mouseDrag (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() || dragging || ! hasFile() || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        dragFileOut (file, this, [safe = juce::Component::SafePointer<DragChip> (this)] { if (safe != nullptr) safe->dragging = false; });
    }

    //==============================================================================
    void SummaryList::setItems (std::vector<SummaryItem> i)   { items = std::move (i); repaint(); }

    // dot + gap (32) | title | gap (12) | detail, plus 20 px of padding
    float SummaryList::rowHeight (const SummaryItem& it, float width)
    {
        const float detailW = juce::jmax (80.0f, width - 32.0f - titleWidth - 12.0f - 20.0f);
        return juce::jmax (22.0f, paragraphHeight (it.title, titleWidth, sans (14.5f, true)),
                           paragraphHeight (it.detail, detailW, sans (14.0f))) + 12.0f;
    }

    int SummaryList::heightFor (int width) const
    {
        if (items.empty()) return 60;
        float h = 0;
        for (auto& it : items) h += rowHeight (it, (float) width);
        return (int) std::ceil (h);
    }

    void SummaryList::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat();
        if (items.empty())
        {
            g.setColour (p.dim);
            g.setFont (sans (15.0f));
            g.drawFittedText (placeholder, r.toNearestInt(), juce::Justification::centred, 3);
            return;
        }
        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& it = items[i];
            auto row = r.removeFromTop (rowHeight (it, r.getWidth()));
            if (i % 2 == 0)
            {
                g.setColour (p.panelHi.withAlpha (0.35f));
                g.fillRoundedRectangle (row, 8.0f);
            }
            auto content = row.reduced (10.0f, 6.0f);
            auto dot = content.removeFromLeft (14.0f).withSizeKeepingCentre (10.0f, 10.0f).withY (content.getY() + 6.0f);
            const auto col = it.status > 0 ? p.good : it.status < 0 ? p.warn : p.dim;
            juce::Path d;
            d.addEllipse (dot);
            juce::DropShadow (col.withAlpha (0.6f), 8, {}).drawForPath (g, d);
            g.setColour (col);
            g.fillPath (d);

            content.removeFromLeft (8.0f);
            auto titleArea = content.removeFromLeft (titleWidth);
            drawParagraph (g, it.title, titleArea, sans (14.5f, true), p.text);
            content.removeFromLeft (12.0f);
            drawParagraph (g, it.detail, content, sans (14.0f), it.status == 0 ? p.dim : p.muted);
        }
    }

    //==============================================================================
    void ProgressStrip::set (float f, const juce::String& text, bool active)
    {
        if (std::abs (f - value) < 0.0005f && text == stage && active == running) return;
        value = f;
        stage = text;
        running = active;
        repaint();
    }

    void ProgressStrip::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat();
        auto bar = r.removeFromTop (8.0f);
        g.setColour (p.panelHi.withAlpha (0.8f));
        g.fillRoundedRectangle (bar, 4.0f);
        if (value > 0.0f)
        {
            auto fill = bar.withWidth (juce::jmax (8.0f, bar.getWidth() * juce::jlimit (0.0f, 1.0f, value)));
            g.setGradientFill (juce::ColourGradient (p.blue, fill.getX(), 0, p.purple, fill.getRight(), 0, false));
            g.fillRoundedRectangle (fill, 4.0f);
            if (running)
            {
                juce::Path glowPath;
                glowPath.addRoundedRectangle (fill, 4.0f);
                juce::DropShadow (p.purple.withAlpha (0.5f), 10, {}).drawForPath (g, glowPath);
            }
        }
        g.setColour (p.muted);
        g.setFont (sans (13.5f));
        g.drawText (stage, r.withTrimmedTop (4.0f), juce::Justification::centredLeft, true);
    }

    //==============================================================================
    void ThemeButton::paintButton (juce::Graphics& g, bool over, bool)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (p.panelHi.withAlpha (over ? 1.0f : 0.7f));
        g.fillEllipse (r);
        g.setColour (p.gold.withAlpha (over ? 1.0f : 0.8f));
        g.drawEllipse (r, 1.2f);
        auto c = r.reduced (r.getWidth() * 0.28f);
        if (isLightTheme())
        {
            // a moon: you're in the light theme, click for dark
            g.fillEllipse (c);
            g.setColour (p.panelHi);
            g.fillEllipse (c.translated (c.getWidth() * 0.36f, -c.getHeight() * 0.24f));
        }
        else
        {
            // a sun: click for light
            auto core = c.reduced (c.getWidth() * 0.22f);
            g.fillEllipse (core);
            for (int i = 0; i < 8; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                const auto ctr = c.getCentre();
                const float r1 = c.getWidth() * 0.42f, r2 = c.getWidth() * 0.58f;
                g.drawLine (ctr.x + std::cos (a) * r1, ctr.y + std::sin (a) * r1, ctr.x + std::cos (a) * r2, ctr.y + std::sin (a) * r2, 1.6f);
            }
        }
    }

    void SetupButton::paintButton (juce::Graphics& g, bool over, bool)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        // (open: a soft gold wash, so the gold picture on it still shows)
        g.setColour (on ? p.gold.withAlpha (over ? 0.32f : 0.25f) : p.panelHi.withAlpha (over ? 1.0f : 0.7f));
        g.fillEllipse (r);
        g.setColour (p.gold.withAlpha (over || on ? 1.0f : 0.8f));
        g.drawEllipse (r, on ? 1.8f : 1.2f);
        // a clipboard with a tick
        auto c = r.reduced (r.getWidth() * 0.3f, r.getHeight() * 0.26f);
        g.drawRoundedRectangle (c, 2.0f, 1.4f);
        g.fillRoundedRectangle (c.withSizeKeepingCentre (c.getWidth() * 0.5f, 3.0f).withY (c.getY() - 1.5f), 1.0f);
        juce::Path tick;
        tick.startNewSubPath (c.getX() + c.getWidth() * 0.22f, c.getCentreY() + 0.5f);
        tick.lineTo (c.getX() + c.getWidth() * 0.44f, c.getBottom() - c.getHeight() * 0.24f);
        tick.lineTo (c.getRight() - c.getWidth() * 0.18f, c.getY() + c.getHeight() * 0.3f);
        g.strokePath (tick, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void HelpButton::paintButton (juce::Graphics& g, bool over, bool)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        // (open: a soft gold wash, so the gold picture on it still shows)
        g.setColour (on ? p.gold.withAlpha (over ? 0.32f : 0.25f) : p.panelHi.withAlpha (over ? 1.0f : 0.7f));
        g.fillEllipse (r);
        g.setColour (p.gold.withAlpha (over || on ? 1.0f : 0.8f));
        g.drawEllipse (r, on ? 1.8f : 1.2f);
        g.setFont (serif (r.getHeight() * 0.58f, true));
        g.drawText ("?", r.translated (0.0f, 0.5f), juce::Justification::centred, false);
    }

    //==============================================================================
    TransportButton::TransportButton (Icon i) : juce::Button ("transport"), icon (i)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void TransportButton::drawIcon (juce::Graphics& g, Icon icon, bool stop, juce::Rectangle<float> a)
    {
        // a: the square the icon sits in
        const float s = a.getWidth(), x = a.getX(), y = a.getY(), cy = a.getCentreY();
        juce::Path p;
        auto triangle = [&p, cy, s] (float tipX, bool right)
        {
            const float w = s * 0.42f, h = s * 0.5f;
            const float baseX = right ? tipX - w : tipX + w;
            p.addTriangle (baseX, cy - h, baseX, cy + h, tipX, cy);
        };
        switch (icon)
        {
            case Icon::play:
                if (stop) p.addRoundedRectangle (a.reduced (s * 0.12f), s * 0.08f);
                else      p.addTriangle (x + s * 0.18f, y, x + s * 0.18f, y + s, x + s * 0.98f, cy);
                break;
            case Icon::pause:
                p.addRoundedRectangle (x + s * 0.12f, y + s * 0.02f, s * 0.26f, s * 0.96f, s * 0.06f);
                p.addRoundedRectangle (x + s * 0.62f, y + s * 0.02f, s * 0.26f, s * 0.96f, s * 0.06f);
                break;
            case Icon::rewind:  triangle (x,                  false); triangle (x + s * 0.5f, false); break;
            case Icon::forward: triangle (x + s * 0.5f,       true);  triangle (x + s,        true);  break;
            case Icon::toStart:
                p.addRectangle (x + s * 0.08f, y, s * 0.16f, s);
                triangle (x + s * 0.26f, false);
                triangle (x + s * 0.6f, false);
                break;
            case Icon::toEnd:
                triangle (x + s * 0.4f, true);
                triangle (x + s * 0.74f, true);
                p.addRectangle (x + s * 0.76f, y, s * 0.16f, s);
                break;
            case Icon::record:
                p.addEllipse (a.reduced (s * 0.08f));
                g.setColour (stop ? juce::Colours::white : pal().bad);       // red, white while it records
                break;
        }
        g.fillPath (p);
    }

    //==============================================================================
    KeyboardLight::KeyboardLight()
    {
        setTooltip ("Lights up when your MIDI keyboard plays. In the app, click here (or Options > Audio/MIDI Settings) and tick "
                    "your keyboard. In your DAW, select or record-arm Song Savant's track.");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (30);
    }

    void KeyboardLight::timerCallback()
    {
        const int now = notesPlayed != nullptr ? notesPlayed() : 0;
        if (now != seen) { seen = now; glow = 1.0f; repaint(); }
        else if (glow > 0.0f) { glow = juce::jmax (0.0f, glow - 0.12f); repaint(); }
    }

    void KeyboardLight::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        // a little keyboard: three white keys and two black ones
        auto icon = r.removeFromLeft (r.getHeight() * 1.3f).reduced (1.0f, 3.0f);
        const auto on = p.gold.interpolatedWith (juce::Colours::white, 0.2f * glow);
        const auto colour = (seen > 0 ? p.muted : p.dim).interpolatedWith (on, glow);
        if (glow > 0.0f)
        {
            g.setColour (p.gold.withAlpha (0.25f * glow));
            g.fillRoundedRectangle (icon.expanded (3.0f), 4.0f);
        }
        g.setColour (colour);
        g.drawRoundedRectangle (icon, 2.0f, 1.2f);
        const float kw = icon.getWidth() / 3.0f;
        for (int i = 1; i < 3; ++i) g.fillRect (icon.getX() + kw * (float) i - 0.5f, icon.getY(), 1.0f, icon.getHeight());
        for (int i = 1; i < 3; ++i) g.fillRect (icon.getX() + kw * (float) i - kw * 0.22f, icon.getY(), kw * 0.44f, icon.getHeight() * 0.58f);
        r.removeFromLeft (5.0f);
        g.setFont (sans (11.5f, true));
        g.drawText ("MIDI", r, juce::Justification::centredLeft, false);
    }

    void TransportButton::paintButton (juce::Graphics& g, bool over, bool down)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        r = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
        const float alpha = isEnabled() ? 1.0f : 0.35f;
        const bool gold = icon == Icon::play;
        if (gold)
        {
            if (isEnabled())
                juce::DropShadow (p.gold.withAlpha (over ? 0.55f : 0.35f), over ? 16 : 10, {}).drawForPath (g, [&] { juce::Path e; e.addEllipse (r); return e; }());
            g.setGradientFill (juce::ColourGradient (p.gold.brighter (over ? 0.15f : 0.0f), r.getX(), r.getY(), p.goldDeep, r.getX(), r.getBottom(), false));
            g.setOpacity (alpha);
            g.fillEllipse (r);
            g.setColour (juce::Colours::white.withAlpha (0.35f * alpha));
            g.drawEllipse (r, 1.0f);
            g.setColour (p.goldText.withAlpha (alpha));
        }
        else if (icon == Icon::record && getToggleState())
        {
            // recording: a red button with a white dot
            juce::DropShadow (p.bad.withAlpha (0.6f), 14, {}).drawForPath (g, [&] { juce::Path e; e.addEllipse (r); return e; }());
            g.setColour (p.bad.withAlpha (alpha));
            g.fillEllipse (r);
        }
        else
        {
            g.setColour (p.panelHi.withAlpha ((over && isEnabled() ? 1.0f : 0.7f) * alpha));
            g.fillEllipse (r);
            g.setColour (p.gold.withAlpha ((over ? 1.0f : 0.75f) * alpha));
            g.drawEllipse (r, over ? 1.6f : 1.2f);
            g.setColour (p.gold.withAlpha (alpha));
        }
        const float is = r.getWidth() * (gold ? 0.36f : 0.34f);
        auto iconArea = juce::Rectangle<float> (is, is).withCentre (r.getCentre());
        if (icon == Icon::play && ! getToggleState()) iconArea = iconArea.translated (is * 0.06f, 0.0f);   // a triangle looks centred a little right
        if (down) iconArea = iconArea.translated (0.0f, 1.0f);
        drawIcon (g, icon, getToggleState(), iconArea);
    }

    //==============================================================================
    TypeChordsPanel::TypeChordsPanel()
    {
        box.setFont (sans (20.0f, true));
        box.setIndents (8, 6);
        box.setTextToShowWhenEmpty ("Fm9 Bb13 Ebmaj9 Cm9", pal().muted);
        box.onReturnKey = [this] { finish (true); };
        box.onEscapeKey = [this] { finish (false); };
        box.onTextChange = [this] { if (problem.isNotEmpty()) { problem.clear(); repaint(); } };
        addAndMakeVisible (box);
        repeatBtn.setComponentID ("tab");
        repeatBtn.onClick = [this] { repeatBtn.setToggleState (! repeatBtn.getToggleState(), juce::dontSendNotification); box.grabKeyboardFocus(); };
        putBtn.onClick = [this] { finish (true); };
        cancelBtn.onClick = [this] { finish (false); };
        for (auto* b : { &repeatBtn, &putBtn, &cancelBtn }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (b); }
    }

    void TypeChordsPanel::start (const juce::String& t, const juce::String& repeatLabel)
    {
        title = t;
        problem.clear();
        repeatBtn.setButtonText (repeatLabel);
        open = true;
        setVisible (true);
        toFront (false);
        resized();
        repaint();
        box.grabKeyboardFocus();
        box.selectAll();
    }

    void TypeChordsPanel::finish (bool keep)
    {
        if (! open) return;
        if (keep && onDone && box.getText().trim().isNotEmpty())
        {
            problem = onDone (box.getText(), repeatBtn.getToggleState());
            if (problem.isNotEmpty()) { repaint(); box.grabKeyboardFocus(); return; }      // (stays open: fix it)
        }
        open = false;
        setVisible (false);
    }

    void TypeChordsPanel::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (p.panelHi);
        g.fillRoundedRectangle (r, 14.0f);
        g.setColour (p.gold.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 14.0f, 1.5f);
        auto in = r.reduced (16.0f, 8.0f);
        g.setFont (sans (12.5f, true));
        g.drawText (title, in.removeFromTop (26.0f), juce::Justification::centredLeft, true);
        in.removeFromTop (44.0f);                                     // (the box)
        auto hint = in.removeFromTop (54.0f);
        if (problem.isNotEmpty())
        {
            g.setColour (p.bad);
            g.setFont (sans (12.0f, true));
            g.drawFittedText (problem, hint.toNearestInt(), juce::Justification::centredLeft, 3);
        }
        else
        {
            g.setColour (p.muted);
            g.setFont (sans (11.5f));
            g.drawFittedText ("One chord, or a few with spaces between them: one bar each (Am F#m7 Bbmaj7 G/B). Two or more in a "
                              "bar: put how long in brackets, in beats, Cm9 (1) Dm7b5 (1) Bb7 (2), or as a note, C (1/8) G (1/4), "
                              "or bar lines between bars, Fm9 | Bb13 | Cm9 Dm7b5 Bb7.", hint.toNearestInt(), juce::Justification::centredLeft, 3);
        }
    }

    void TypeChordsPanel::resized()
    {
        auto r = getLocalBounds().reduced (16, 8);
        r.removeFromTop (28);
        box.setBounds (r.removeFromTop (40));
        r.removeFromTop (58);
        auto bottom = r.removeFromTop (36);
        putBtn.setBounds (bottom.removeFromRight (96));
        bottom.removeFromRight (8);
        cancelBtn.setBounds (bottom.removeFromRight (100));
        bottom.removeFromRight (8);
        repeatBtn.setBounds (bottom);
    }

    PickSectionsPanel::PickSectionsPanel()
    {
        setWantsKeyboardFocus (true);
        allBtn.onClick = [this]
        {
            const bool every = picked().size() < ticks.size();
            for (auto* t : ticks) t->setToggleState (every, juce::dontSendNotification);
            updateCopy();
        };
        copyBtn.onClick = [this] { finish (true); };
        cancelBtn.onClick = [this] { finish (false); };
        for (auto* b : { &allBtn, &copyBtn, &cancelBtn }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (b); }
    }

    void PickSectionsPanel::start (const juce::String& t, const juce::StringArray& names)
    {
        title = t;
        ticks.clear();
        for (auto& n : names)
        {
            auto* b = ticks.add (new PillButton (n.toUpperCase(), PillButton::Style::subtle));
            b->setComponentID ("tab");
            b->setName (n);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, b] { b->setToggleState (! b->getToggleState(), juce::dontSendNotification); updateCopy(); };
            addAndMakeVisible (b);
        }
        open = true;
        updateCopy();
        setSize (getWidth() > 0 ? getWidth() : 380, idealHeight());
        resized();
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        repaint();
    }

    void PickSectionsPanel::tick (const juce::String& name, bool on)
    {
        for (auto* t : ticks) if (t->getName() == name) t->setToggleState (on, juce::dontSendNotification);
        updateCopy();
    }

    juce::StringArray PickSectionsPanel::picked() const
    {
        juce::StringArray out;
        for (auto* t : ticks) if (t->getToggleState()) out.add (t->getName());
        return out;
    }

    void PickSectionsPanel::updateCopy()
    {
        copyBtn.setEnabled (! picked().isEmpty());
        allBtn.setButtonText (picked().size() == ticks.size() && ! ticks.isEmpty() ? "NONE" : "ALL");
    }

    void PickSectionsPanel::finish (bool keep)
    {
        if (! open) return;
        open = false;
        setVisible (false);
        const auto chosen = picked();
        if (keep && ! chosen.isEmpty() && onDone) onDone (chosen);
    }

    int PickSectionsPanel::idealHeight() const
    {
        const int rows = juce::jmax (1, (ticks.size() + 2) / 3);
        return 46 + rows * 40 + 54;
    }

    void PickSectionsPanel::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (p.panelHi);
        g.fillRoundedRectangle (r, 14.0f);
        g.setColour (p.gold.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 14.0f, 1.5f);
        g.setFont (sans (12.5f, true));
        g.drawText (title, r.reduced (16.0f, 0.0f).withHeight (40.0f).withY (r.getY() + 4.0f), juce::Justification::centredLeft, true);
    }

    void PickSectionsPanel::resized()
    {
        auto r = getLocalBounds().reduced (14, 0);
        r.removeFromTop (44);
        auto bottom = r.removeFromBottom (50);
        const int w = r.getWidth() / 3;
        for (int i = 0; i < ticks.size(); ++i)
            ticks[i]->setBounds (r.getX() + (i % 3) * w, r.getY() + (i / 3) * 40, w - 6, 34);
        bottom = bottom.withSizeKeepingCentre (bottom.getWidth(), 36);
        copyBtn.setBounds (bottom.removeFromRight (96));
        bottom.removeFromRight (8);
        cancelBtn.setBounds (bottom.removeFromRight (100));
        allBtn.setBounds (bottom.removeFromLeft (80));
    }

    bool PickSectionsPanel::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::escapeKey) { finish (false); return true; }
        if (k == juce::KeyPress::returnKey) { if (! picked().isEmpty()) finish (true); return true; }
        return false;
    }
}
