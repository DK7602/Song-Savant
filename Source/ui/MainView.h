// Song Savant - the window's frame: background, logo, the page tabs, and the current page.
#pragma once

#include "SongPage.h"
#include "LibraryPage.h"
#include "SetupCheckPage.h"
#include "DrumMapsPage.h"
#include "MasterclassPage.h"
#include "ArrangePage.h"
#include "FavoritesPage.h"
#include "PianoRollPage.h"
#include "HelpPanel.h"
#include "WelcomePanel.h"
#include "CloudPanel.h"

class SongSavantProcessor;

namespace ss::ui
{
    class MainView : public juce::Component, public juce::SettableTooltipClient, private juce::KeyListener, private juce::Timer
    {
    public:
        enum Page { song = 0, library = 1, setupCheck = 2, drumMaps = 3, masterclass = 4, arrange = 5, favorites = 6 };

        explicit MainView (SongSavantProcessor&);
        ~MainView() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        void showPage (int);
        SongPage& getSong()              { return songPage; }
        LibraryPage& getLibrary()        { return libraryPage; }
        SetupCheckPage& getSetupCheck()  { return setupPage; }
        DrumMapsPage& getDrumMaps()      { return drumMapsPage; }
        MasterclassPage& getMasterclass() { return masterclassPage; }
        ArrangePage& getArrange()        { return arrangePage; }
        FavoritesPage& getFavorites()    { return favoritesPage; }
        // SAVE SONG / Ctrl+S: the song saved in FAVORITES (over the one it came from), with a note in the header
        juce::String saveSong();
        const juce::String& getNote() const   { return note; }
        PianoRollPage& getPianoRoll()    { return pianoRoll; }
        // The piano roll for a part (a card's role) in a section of the arrangement (-1: its first chorus). DONE goes
        // back to the page it was opened from. False when there's nothing to edit there.
        bool showPianoRoll (const juce::String& role, int section);
        HelpPanel& getHelp()             { return help; }
        WelcomePanel& getWelcome()       { return welcome; }
        CloudPanel& getCloud()           { return cloudPanel; }
        void showCloud();                // the cloud button: working away from home
        void showHelp();                 // the manual (the ? button, F1)
        void toggleTheme();              // light / dark (the sun / moon button, or a click on the logo)
        juce::Rectangle<float> getLogoArea() const   { return logoArea; }
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void parentHierarchyChanged() override;

    private:
        SongSavantProcessor& proc;
        SavantLookAndFeel lookAndFeel;
        juce::Image owl, wordmark;
        ThemeButton themeBtn;
        SetupButton setupBtn;
        HelpButton helpBtn;
        CloudButton cloudBtn;
        KeyboardLight midiLight;
        void updateCloudButton();
        using juce::Component::keyPressed;
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        juce::Component::SafePointer<juce::Component> listeningTo;
        void applyTheme();
        void timerCallback() override;
        void showNote (const juce::String&);           // a line in the header for a few seconds ("Saved ...")
        juce::String note;
        PillButton songTab { "SONG", PillButton::Style::subtle },
                   arrangeTab { "ARRANGE", PillButton::Style::subtle },
                   libraryTab { "LIBRARY", PillButton::Style::subtle },
                   masterclassTab { "MASTERCLASS", PillButton::Style::subtle },
                   favoritesTab { "FAVS", PillButton::Style::subtle };
        SongPage songPage;
        LibraryPage libraryPage;
        SetupCheckPage setupPage;
        DrumMapsPage drumMapsPage;
        MasterclassPage masterclassPage;
        ArrangePage arrangePage;
        FavoritesPage favoritesPage;
        PianoRollPage pianoRoll;
        HelpPanel help;
        WelcomePanel welcome;
        CloudPanel cloudPanel;
        juce::TimedCallback cloudWatch { [this] { updateCloudButton(); } };
        juce::TooltipWindow tooltips { this, 500 };
        juce::Rectangle<float> headerArea, subtitleArea, logoArea;   // logoArea: where the owl and the name are drawn
        int page = song;
        int drumMapsFrom = song;                       // DRUM MAPS' BACK: the page MAKE A DRUM MAP was clicked on
    };
}
