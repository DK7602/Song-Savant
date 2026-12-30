#include "MainView.h"
#include "StandaloneBridge.h"
#include "PluginProcessor.h"

namespace ss::ui
{
    MainView::MainView (SongSavantProcessor& p) : proc (p), songPage (p), libraryPage (p), setupPage (p), drumMapsPage (p), masterclassPage (p), arrangePage (p), favoritesPage (p), pianoRoll (p), cloudPanel (*p.cloud)
    {
        setLookAndFeel (&lookAndFeel);
        owl = owlImage();
        wordmark = wordmarkImage();
        for (auto* t : { &songTab, &arrangeTab, &masterclassTab, &favoritesTab, &libraryTab })
        {
            t->setRadioGroupId (1);
            t->setComponentID ("tab");
            addAndMakeVisible (t);
        }
        themeBtn.setTooltip ("Light or dark");
        themeBtn.onClick = [this] { toggleTheme(); };
        addAndMakeVisible (themeBtn);
        songTab.onClick = [this] { showPage (song); };
        libraryTab.onClick = [this] { showPage (library); };
        setupBtn.setTooltip ("Setup check: what Song Savant found on this computer");
        setupBtn.onClick = [this] { showPage (setupCheck); };
        addAndMakeVisible (setupBtn);
        helpBtn.setTooltip ("The manual (F1)");
        helpBtn.onClick = [this] { showHelp(); };
        addAndMakeVisible (helpBtn);
        cloudBtn.setTooltip ("Work away from home: your songs on your laptop (the Grabber Audio Cloud)");
        cloudBtn.onClick = [this] { showCloud(); };
        addAndMakeVisible (cloudBtn);
        arrangeTab.onClick = [this] { showPage (arrange); };
        // DRUM MAPS: from MAKE A DRUM MAP (the drum card, the LIBRARY), and BACK to where it came from
        auto makeDrumMap = [this] (const juce::String& kitName, const juce::String& instrument)
        {
            drumMapsFrom = page;
            drumMapsPage.setKit (kitName, instrument);
            showPage (drumMaps);
        };
        songPage.onMakeDrumMap = makeDrumMap;
        libraryPage.onMakeDrumMap = makeDrumMap;
        drumMapsPage.onBack = [this] { showPage (drumMapsFrom == drumMaps ? (int) song : drumMapsFrom); };
        masterclassTab.onClick = [this] { showPage (masterclass); };
        favoritesTab.setTooltip ("Your favorites: your saved songs and the sounds you hearted");
        favoritesTab.onClick = [this] { showPage (favorites); };
        // another song opened from FAVORITES: every page shows it (ARRANGE's steps back belonged to the old one)
        favoritesPage.onOpened = [this]
        {
            songPage.showForm();
            arrangePage.forgetUndo();
            showPage (song);
            showNote ("Opened \"" + proc.song.savedAs + "\"");
        };
        favoritesPage.onUsedSound = [this] (const juce::String& role)
        {
            showPage (song);
            songPage.selectRole (role);
        };
        songPage.onSaveSong = [this] { saveSong(); };
        masterclassPage.onUseForSong = [this] { songPage.showForm(); showPage (song); };
        // a MIDI keyboard: the light in the header, and METRONOME as you left it
        midiLight.setSource ([this] { return proc.keyboardActivity(); });
        midiLight.onClick = [this]
        {
            // the app: tick your keyboard in its settings; a DAW sends it when the track is selected or record-armed
            if (standalone::isStandalone()) standalone::showAudioSettings();
            else showNote ("Your keyboard reaches Song Savant when its track is selected or record-armed in your DAW");
        };
        addAndMakeVisible (midiLight);
        proc.setMetronome (readFlag ("metronome", false));
        // COACH MY SONG: SHOW ME opens the place on ARRANGE or in the piano roll (DONE comes back); a FIX IT changed the song
        masterclassPage.onShowSection = [this] (int section)
        {
            showPage (arrange);
            arrangePage.showSection (section);
        };
        masterclassPage.onShowPart = [this] (const juce::String& role, int section) { showPianoRoll (role, section); };
        masterclassPage.onSongChanged = [this]
        {
            songPage.showForm();
            arrangePage.forgetUndo();          // (its steps back would undo the fix out of order)
        };
        addChildComponent (songPage);
        addChildComponent (libraryPage);
        addChildComponent (setupPage);
        addChildComponent (drumMapsPage);
        addChildComponent (masterclassPage);
        addChildComponent (arrangePage);
        addChildComponent (favoritesPage);
        addChildComponent (pianoRoll);
        pianoRoll.onDone = [this] { showPage (page); };
        songPage.onEditPart = [this] (const juce::String& role) { showPianoRoll (role, -1); };
        songPage.onSongChanged = [this] { arrangePage.forgetUndo(); };    // Key or BPM changed at once
        songPage.onBlankSong = [this]
        {
            // the same sounds, an empty map: ARRANGE, to add your own sections (the full song stays, in the shape box)
            arrangePage.setShape (SongShape::blank);
            showPage (arrange);
        };
        arrangePage.onEditPattern = [this] (const juce::String& role, int section) { showPianoRoll (role, section); };
        arrangePage.onDrumsOneByOne = [this] (const juce::String& role)
        {
            // the drum roll, its DRAG tag (and so its drum names) taking the whole song
            if (showPianoRoll (role, -1)) pianoRoll.dragEverySection (true);
        };
        // a MIDI pattern dropped on a card or a box: that part (and section) in the piano roll, with the pattern in it
        songPage.onDropPart = [this] (const juce::String& role, const juce::File& f) { if (showPianoRoll (role, -1)) pianoRoll.dropFile (f); };
        arrangePage.onDropPattern = [this] (const juce::String& role, int section, const juce::File& f)
        {
            if (showPianoRoll (role, section)) pianoRoll.dropFile (f);
        };
        addChildComponent (help);              // over everything, when it's open
        welcome.onManual = [this] { showHelp(); };
        addChildComponent (welcome);
        // songs that came down from the cloud show in FAVS; the cloud button says when something needs you
        cloudPanel.onChanged = [this] { favoritesPage.refreshLists(); updateCloudButton(); };
        cloudPanel.onClose = [this] { cloudBtn.setToggleState (false, juce::dontSendNotification); updateCloudButton(); };
        addChildComponent (cloudPanel);
        updateCloudButton();
        cloudWatch.startTimer (3000);
        showPage (proc.page);
        // the very first time Song Savant opens: what it does, in three steps
        if (! readFlag (WelcomePanel::seenKey))
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainView> (this)]
            {
                if (safe != nullptr) { safe->welcome.setBounds (safe->getLocalBounds()); safe->welcome.show(); }
            });
    }

    void MainView::showCloud()
    {
        cloudBtn.setToggleState (true, juce::dontSendNotification);
        updateCloudButton();
        cloudPanel.setBounds (getLocalBounds());
        cloudPanel.show();
    }

    void MainView::updateCloudButton()
    {
        const bool on = ss::cloud::Link::isOn();
        const bool needsYou = on && ! proc.cloud->clashes().empty();
        if (on != cloudBtn.on || needsYou != cloudBtn.needsYou)
        {
            cloudBtn.on = on;
            cloudBtn.needsYou = needsYou;
            cloudBtn.repaint();
        }
    }

    MainView::~MainView()
    {
        if (listeningTo != nullptr) listeningTo->removeKeyListener (this);
        setLookAndFeel (nullptr);
    }

    void MainView::toggleTheme()
    {
        setLightTheme (! isLightTheme());
        applyTheme();
    }

    // like Groove Grabber and the other apps: a click on the logo switches light / dark
    void MainView::mouseMove (const juce::MouseEvent& e)
    {
        const bool over = logoArea.contains (e.position);
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        setTooltip (over ? "Light or dark" : juce::String());
    }

    void MainView::mouseExit (const juce::MouseEvent&)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setTooltip ({});
    }

    void MainView::mouseUp (const juce::MouseEvent& e)
    {
        if (logoArea.contains (e.position) && logoArea.contains (e.mouseDownPosition)) toggleTheme();
    }

    void MainView::showHelp()
    {
        help.setBounds (getLocalBounds());
        help.show();
    }

    void MainView::parentHierarchyChanged()
    {
        // F1 opens the manual wherever the keyboard focus is: listen at the window's top
        auto* top = getTopLevelComponent();
        if (top == listeningTo.getComponent()) return;
        if (listeningTo != nullptr) listeningTo->removeKeyListener (this);
        listeningTo = top;
        if (top != nullptr) top->addKeyListener (this);
    }

    bool MainView::keyPressed (const juce::KeyPress& k, juce::Component*)
    {
        if (k.getKeyCode() == juce::KeyPress::F1Key)
        {
            if (help.isVisible()) help.setVisible (false);
            else showHelp();
            return true;
        }
        // Ctrl+S on any page: the song saved in FAVORITES
        if (k.getModifiers().isCommandDown() && ! k.getModifiers().isShiftDown()
            && (k.getKeyCode() == 'S' || k.getKeyCode() == 's' || juce::CharacterFunctions::toLowerCase (k.getTextCharacter()) == 's'))
        {
            saveSong();
            return true;
        }
        return false;
    }

    juce::String MainView::saveSong()
    {
        bool over = false;
        const auto name = favoritesPage.saveSong (false, &over);
        if (name.isEmpty()) showNote ("Couldn't save the song");
        else showNote (over ? "Saved your changes to \"" + name + "\"" : "Saved \"" + name + "\" in FAVS");
        return name;
    }

    void MainView::showNote (const juce::String& text)
    {
        note = text;
        startTimer (3500);
        repaint();
    }

    void MainView::timerCallback()
    {
        stopTimer();
        note.clear();
        repaint();
    }

    void MainView::applyTheme()
    {
        lookAndFeel.applyColours();
        owl = owlImage();
        wordmark = wordmarkImage();
        sendLookAndFeelChange();
        songPage.themeChanged();
        pianoRoll.themeChanged();
        libraryPage.themeChanged();
        drumMapsPage.themeChanged();
        masterclassPage.themeChanged();
        arrangePage.themeChanged();
        favoritesPage.themeChanged();
        help.themeChanged();
        repaint();
    }

    bool MainView::showPianoRoll (const juce::String& role, int section)
    {
        if (! pianoRoll.open (role, section)) return false;
        // the page it came from stays lit in the header; DONE goes back to it
        for (auto* p : std::initializer_list<juce::Component*> { &songPage, &libraryPage, &setupPage, &drumMapsPage, &masterclassPage, &arrangePage })
            p->setVisible (false);
        pianoRoll.setVisible (true);
        pianoRoll.grabKeyboardFocus();
        return true;
    }

    void MainView::showPage (int which)
    {
        page = juce::jlimit ((int) song, (int) favorites, which);
        proc.page = page;
        songPage.setVisible (page == song);
        libraryPage.setVisible (page == library);
        setupPage.setVisible (page == setupCheck);
        drumMapsPage.setVisible (page == drumMaps);
        masterclassPage.setVisible (page == masterclass);
        arrangePage.setVisible (page == arrange);
        favoritesPage.setVisible (page == favorites);
        pianoRoll.setVisible (false);
        songTab.setToggleState (page == song, juce::dontSendNotification);
        libraryTab.setToggleState (page == library, juce::dontSendNotification);
        setupBtn.setToggleState (page == setupCheck, juce::dontSendNotification);
        arrangeTab.setToggleState (page == arrange, juce::dontSendNotification);
        masterclassTab.setToggleState (page == masterclass, juce::dontSendNotification);
        favoritesTab.setToggleState (page == favorites, juce::dontSendNotification);
        repaint();
    }

    void MainView::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        drawBackground (g, getLocalBounds().toFloat());

        // the owl and the name, the same size in both themes (the two sets of pictures are drawn differently, so they're
        // sized by their solid parts: the owl's body, the title's letters), smaller when the window is narrow
        const auto h = headerArea;
        if (owl.isValid() && wordmark.isValid())
        {
            const auto oc = owlContent(), wc = wordmarkContent();
            const float H = h.getHeight();
            // the dark design's proportions: the owl's body 0.9 of the header's height, the letters about 0.61 x 2.66 of it
            // (the light title's letters are taller and narrower: they get the same area)
            float so = 0.9f * H / oc.getHeight();
            float sw = std::sqrt (0.607f * H * 2.656f * H / (wc.getWidth() * wc.getHeight()));
            const float gap = 12.0f;
            const float natural = oc.getWidth() * so + gap + wc.getWidth() * sw;
            const float fit = juce::jmin (1.0f, h.getWidth() / natural);
            so *= fit;
            sw *= fit;
            const float cy = h.getCentreY();
            const float ox = h.getX();
            const juce::Rectangle<float> owlRect { ox - oc.getX() * so, cy - (float) owl.getHeight() * so * 0.5f,
                                                   (float) owl.getWidth() * so, (float) owl.getHeight() * so };
            g.drawImage (owl, owlRect, juce::RectanglePlacement::stretchToFit);
            const float wx = ox + oc.getWidth() * so + gap * fit;
            const juce::Rectangle<float> wordRect { wx - wc.getX() * sw, cy - (float) wordmark.getHeight() * sw * 0.5f,
                                                    (float) wordmark.getWidth() * sw, (float) wordmark.getHeight() * sw };
            g.drawImage (wordmark, wordRect, juce::RectanglePlacement::stretchToFit);
            logoArea = owlRect.getUnion (wordRect).getIntersection (h.expanded (0.0f, 8.0f));
        }
        g.setColour (note.isNotEmpty() ? p.good : p.muted);
        g.setFont (sans (13.0f, note.isNotEmpty()));
        g.drawText (note.isNotEmpty() ? note : juce::String ("version " SS_VERSION), subtitleArea.withLeft (subtitleArea.getRight() - 560.0f),
                    juce::Justification::centredRight, true);
    }

    void MainView::resized()
    {
        auto r = getLocalBounds();
        auto header = r.removeFromTop (106).reduced (24, 7);
        // each tab as wide as its name, right to left
        const bool narrow = getWidth() < 1320;           // (the logo keeps its room on a small window)
        const auto font = sans (narrow ? 13.0f : 14.0f, true);
        const int pad = narrow ? 26 : 40;
        auto tabWidth = [&font, pad] (PillButton& b) { return (int) juce::GlyphArrangement::getStringWidth (font, b.getButtonText()) + pad; };
        const int gapW = narrow ? 6 : 8;
        const int iconGap = narrow ? 4 : 8;
        int total = 40 + iconGap + 40 + iconGap + 40 + iconGap + 40 + 12;
        for (auto* t : { &songTab, &arrangeTab, &masterclassTab, &favoritesTab, &libraryTab }) total += tabWidth (*t) + gapW;
        auto tabs = header.removeFromRight (total).withSizeKeepingCentre (total, 40).translated (0, -8);
        for (auto* t : { &libraryTab, &favoritesTab, &masterclassTab, &arrangeTab, &songTab })
        {
            t->setBounds (tabs.removeFromRight (tabWidth (*t)));
            tabs.removeFromRight (gapW);
        }
        tabs.removeFromRight (4);
        setupBtn.setBounds (tabs.removeFromRight (40));
        tabs.removeFromRight (iconGap);
        themeBtn.setBounds (tabs.removeFromRight (40));
        tabs.removeFromRight (iconGap);
        helpBtn.setBounds (tabs.removeFromRight (40));
        tabs.removeFromRight (iconGap);
        cloudBtn.setBounds (tabs.removeFromRight (40));
        midiLight.setBounds (cloudBtn.getX() - (narrow ? 66 : 72), cloudBtn.getY() + 9, 62, 22);
        headerArea = header.withTrimmedRight (16).toFloat();
        subtitleArea = juce::Rectangle<float> ((float) libraryTab.getRight() - 300.0f, (float) libraryTab.getBottom() + 4.0f, 300.0f, 18.0f);
        songPage.setBounds (r);
        libraryPage.setBounds (r);
        setupPage.setBounds (r);
        drumMapsPage.setBounds (r);
        masterclassPage.setBounds (r);
        arrangePage.setBounds (r);
        favoritesPage.setBounds (r);
        pianoRoll.setBounds (r);
        help.setBounds (getLocalBounds());
        welcome.setBounds (getLocalBounds());
        cloudPanel.setBounds (getLocalBounds());
    }
}
