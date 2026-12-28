// Song Savant - the CLOUD panel (the cloud button in the header): working on your songs from another computer.
// Off: turn it on here (this is my home computer, with my sounds) or type the code from it (this is my laptop).
// On: this computer, how the syncing is going, the home list, your other computers, the code, songs changed on both
// computers (keep this one / the other / both), SYNC NOW, switching home / laptop, TURN OFF HERE.
#pragma once

#include "Widgets.h"
#include "core/CloudLink.h"

namespace ss::ui
{
    // The header's cloud button: an outline when the cloud is off, filled when it's on, a dot when something needs you
    class CloudButton : public juce::Button
    {
    public:
        CloudButton() : juce::Button ("cloud")  { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        bool on = false, needsYou = false;
    };

    class CloudPanel : public juce::Component, private ss::cloud::Link::Listener, private juce::Timer
    {
    public:
        explicit CloudPanel (ss::cloud::Link&);
        ~CloudPanel() override;
        void show();
        std::function<void()> onClose, onChanged;   // onChanged: songs came down, the home list changed, it was turned on/off

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        // (the tests and the screenshots)
        void showCodeForTests (bool b)            { codeShown = b; refresh(); }
        void typeCodeForTests()                   { typingCode = true; refresh(); }
        juce::String statusLine() const;
        juce::Rectangle<int> tutorialArea (const juce::String& what) const;

    private:
        ss::cloud::Link& link;
        PillButton homeBtn { "THIS IS MY HOME COMPUTER: TURN IT ON", PillButton::Style::gold },
                   laptopBtn { "THIS IS MY LAPTOP: I HAVE A CODE", PillButton::Style::outline },
                   joinBtn { "JOIN", PillButton::Style::gold },
                   codeBtn { "SHOW MY CODE", PillButton::Style::outline },
                   syncBtn { "SYNC NOW", PillButton::Style::gold },
                   roleBtn { "SWITCH", PillButton::Style::outline },
                   offBtn { "TURN OFF HERE", PillButton::Style::outline },
                   closeBtn { "CLOSE", PillButton::Style::outline },
                   keepMineBtn { "KEEP THIS COMPUTER'S", PillButton::Style::gold },
                   keepTheirsBtn { "KEEP THE OTHER ONE", PillButton::Style::outline },
                   keepBothBtn { "KEEP BOTH", PillButton::Style::outline };
        juce::TextEditor codeBox;
        juce::Rectangle<float> card, textArea, codeArea, clashArea;
        bool typingCode = false, codeShown = false, busy = false, offArmed = false;
        juce::String message;                       // what just happened ("Couldn't reach the cloud...")
        juce::int64 syncAskedAt = 0;                // SYNC NOW was clicked then (ms): the message says how it went
        std::vector<ss::cloud::Link::SongClash> clashList;

        void refresh();
        void close();
        void startHome();
        void startJoin();
        void cloudChanged() override               { refresh(); if (onChanged) onChanged(); }
        void homeLibraryChanged() override         { refresh(); if (onChanged) onChanged(); }
        void timerCallback() override;
        juce::String songsLine() const;
        juce::StringArray infoLines() const;
        juce::String offText() const;
    };
}
