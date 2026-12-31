// Song Savant - buttons, drag chips and small pieces used on the screens.
#pragma once

#include "Theme.h"
#include "core/Report.h"

namespace ss::ui
{
    // A pill-shaped button: gold (main action), outline (secondary) or subtle
    class PillButton : public juce::Button
    {
    public:
        enum class Style { gold, outline, subtle };
        PillButton (const juce::String& buttonText, Style);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        Style style;
        float textHeight = 0.0f;     // 0: from the button's height (a small button can ask for bigger words)
        std::function<void()> onRightClick;    // set: a right-click does this instead of clicking the button
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
    };

    // The sun / moon button that switches between the light and dark themes
    class ThemeButton : public juce::Button
    {
    public:
        ThemeButton() : juce::Button ("theme")   { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    // The setup check's button in the header: a clipboard with a tick (gold when its page is showing)
    class SetupButton : public juce::Button
    {
    public:
        SetupButton() : juce::Button ("setup")  { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    // The manual's button in the header: a question mark in a gold circle
    class HelpButton : public juce::Button
    {
    public:
        HelpButton() : juce::Button ("manual")   { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    // A round transport button: to the start, rewind, play (a stop square while it plays: the toggle state), pause,
    // fast forward, to the end. Play is the gold one.
    class TransportButton : public juce::Button
    {
    public:
        enum class Icon { toStart, rewind, play, pause, forward, toEnd, record };
        explicit TransportButton (Icon);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        static void drawIcon (juce::Graphics&, Icon, bool stop, juce::Rectangle<float> area);   // (the cards use it too)
        Icon icon;
    };

    // The MIDI light (in the header): it glows when a MIDI keyboard plays a note
    class KeyboardLight : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        KeyboardLight();
        void setSource (std::function<int()> notesPlayed)   { this->notesPlayed = std::move (notesPlayed); }
        void paint (juce::Graphics&) override;
        bool hasSeenNotes() const   { return seen > 0; }
        std::function<void()> onClick;
        void mouseUp (const juce::MouseEvent& e) override   { if (e.mouseWasClicked() && onClick) onClick(); }
    private:
        void timerCallback() override;
        std::function<int()> notesPlayed;
        int seen = 0;
        float glow = 0.0f;
    };

    // Every drag out of Song Savant into the DAW goes through dragFileOut. Let go over Song Savant's own window and the
    // file would drop straight back in (a Kick-only drag over the drum piano roll would paste just the kick over its
    // other drums), so it remembers the file, and the drop targets (the piano roll, ARRANGE's map, the song page's
    // cards) ignore it while it's dragged and for 5 seconds after: some systems end the drag before the drop lands.
    // Other MIDI files drop as before. (Groove Grabber 1.0.47 does the same.)
    void dragFileOut (const juce::File&, juce::Component* from, std::function<void()> whenDone = {});
    namespace dragout
    {
        void starting (const juce::File&);
        void ended (const juce::File&, juce::uint32 atMs = juce::Time::getMillisecondCounter());
        bool isOurs (const juce::String& path);           // dragged out now, or ended under 5 seconds ago
        juce::StringArray othersOnly (const juce::StringArray& files);   // the files that aren't
    }

    // Something the user drags out of Song Savant into their DAW (a preset file, a MIDI clip)
    class DragChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        enum class Kind { preset, midi };
        DragChip (const juce::String& title, Kind);

        void setFile (const juce::File&, const juce::String& label, const juce::String& unavailableReason);
        void setTitle (const juce::String& t)    { title = t; repaint(); }
        bool hasFile() const   { return file.existsAsFile(); }

        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override   { repaint(); }
        void mouseExit (const juce::MouseEvent&) override    { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override      { dragging = false; }
        std::function<void()> onRightClick;                  // set: a right-click does this (a menu of what to drag)

    private:
        juce::String title, label, reason;
        Kind kind;
        juce::File file;
        bool dragging = false;
    };

    // The scan summary: one row per thing we looked for
    class SummaryList : public juce::Component
    {
    public:
        void setItems (std::vector<SummaryItem>);
        void setPlaceholder (const juce::String& s)   { placeholder = s; repaint(); }
        int heightFor (int width) const;
        void paint (juce::Graphics&) override;

    private:
        static constexpr float titleWidth = 190.0f;
        static float rowHeight (const SummaryItem&, float width);
        std::vector<SummaryItem> items;
        juce::String placeholder;
    };

    // "Copy these chords to...": tick the sections that get them, then COPY (Esc or CANCEL: nothing)
    class PickSectionsPanel : public juce::Component
    {
    public:
        PickSectionsPanel();
        std::function<void (const juce::StringArray&)> onDone;     // the sections ticked
        void start (const juce::String& title, const juce::StringArray& names);
        bool isOpen() const                                          { return open; }
        void tick (const juce::String& name, bool on);               // (also the tests)
        juce::StringArray picked() const;
        void finish (bool keep);
        int idealHeight() const;
        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        juce::OwnedArray<PillButton> ticks;
        PillButton allBtn { "ALL", PillButton::Style::subtle }, copyBtn { "COPY", PillButton::Style::gold },
                   cancelBtn { "CANCEL", PillButton::Style::outline };
        juce::String title;
        bool open = false;
        void updateCopy();
    };

    // "Type a chord...": one chord or a few ("Fm9 Bb13 Ebmaj9 Cm9", one bar each; "Cm9 (1) Dm7b5 (1) Bb7 (2)", note
    // lengths "C (1/8) G (1/4)" or "Fm9 | Cm9 Dm7b5 Bb7" for a few in a bar: chordsWithBeats), then Enter or PUT IN. A chord Song
    // Savant doesn't know is said in red and the box stays; Esc or CANCEL: nothing.
    class TypeChordsPanel : public juce::Component
    {
    public:
        TypeChordsPanel();
        // what was typed, and whether to repeat it to the section's end: the answer is empty when it went in, or what's wrong
        std::function<juce::String (const juce::String& typed, bool repeat)> onDone;
        void start (const juce::String& title, const juce::String& repeatLabel);
        bool isOpen() const                                          { return open; }
        void finish (bool keep);
        void setRepeat (bool on)                                     { repeatBtn.setToggleState (on, juce::dontSendNotification); }
        const juce::String& getProblem() const                       { return problem; }
        juce::TextEditor box;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        PillButton repeatBtn { "REPEAT", PillButton::Style::subtle }, putBtn { "PUT IN", PillButton::Style::gold },
                   cancelBtn { "CANCEL", PillButton::Style::outline };
        juce::String title, problem;
        bool open = false;
    };

    // A thin progress bar with the current step written under it
    class ProgressStrip : public juce::Component
    {
    public:
        void set (float fraction, const juce::String& text, bool active);
        void paint (juce::Graphics&) override;

    private:
        float value = 0.0f;
        juce::String stage;
        bool running = false;
    };
}
