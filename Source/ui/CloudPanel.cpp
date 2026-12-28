#include "CloudPanel.h"
#include "core/Favorites.h"

namespace ss::ui
{
    namespace
    {
        juce::String ago (juce::int64 ms)
        {
            if (ms <= 0) return "not yet";
            const auto mins = (juce::Time::currentTimeMillis() - ms) / 60000;
            if (mins < 1) return "just now";
            if (mins < 60) return juce::String (mins) + (mins == 1 ? " minute ago" : " minutes ago");
            if (mins < 60 * 24) return juce::String (mins / 60) + (mins / 60 == 1 ? " hour ago" : " hours ago");
            return juce::Time (ms).formatted ("%b %d");
        }

        juce::String withCommas (int n)
        {
            auto s = juce::String (n);
            for (int i = s.length() - 3; i > 0; i -= 3) s = s.substring (0, i) + "," + s.substring (i);
            return s;
        }
    }

    //==============================================================================
    void CloudButton::paintButton (juce::Graphics& g, bool over, bool)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool open = getToggleState();
        g.setColour (open ? p.gold.withAlpha (over ? 0.32f : 0.25f) : p.panelHi.withAlpha (over ? 1.0f : 0.7f));
        g.fillEllipse (r);
        g.setColour (p.gold.withAlpha (over || open ? 1.0f : 0.8f));
        g.drawEllipse (r, open ? 1.8f : 1.2f);
        // a cloud: three bumps on a flat bottom
        auto c = r.reduced (r.getWidth() * 0.24f, r.getHeight() * 0.32f).translated (0.0f, 1.0f);
        juce::Path cloud;
        const float bh = c.getHeight();
        cloud.addEllipse (c.getX(), c.getBottom() - bh * 0.62f, bh * 0.62f, bh * 0.62f);
        cloud.addEllipse (c.getX() + c.getWidth() * 0.22f, c.getY(), bh * 0.95f, bh * 0.95f);
        cloud.addEllipse (c.getRight() - bh * 0.7f, c.getBottom() - bh * 0.7f, bh * 0.7f, bh * 0.7f);
        cloud.addRectangle (c.getX() + bh * 0.31f, c.getBottom() - bh * 0.31f, c.getWidth() - bh * 0.66f, bh * 0.31f);
        if (on) g.fillPath (cloud);
        else g.strokePath (cloud, juce::PathStrokeType (1.3f));
        if (needsYou)
        {
            g.setColour (p.bad);
            g.fillEllipse (r.getRight() - 11.0f, r.getY() + 1.0f, 9.0f, 9.0f);
        }
    }

    //==============================================================================
    CloudPanel::CloudPanel (ss::cloud::Link& l) : link (l)
    {
        setWantsKeyboardFocus (true);
        homeBtn.onClick = [this] { startHome(); };
        laptopBtn.onClick = [this] { typingCode = true; message.clear(); refresh(); codeBox.grabKeyboardFocus(); };
        joinBtn.onClick = [this] { startJoin(); };
        codeBtn.onClick = [this] { codeShown = ! codeShown; refresh(); };
        syncBtn.onClick = [this]
        {
            syncAskedAt = juce::Time::currentTimeMillis();
            link.syncNow();
            message = "Syncing...";
            refresh();
        };
        roleBtn.onClick = [this]
        {
            link.setRole (ss::cloud::Link::isHome() ? ga::Role::away : ga::Role::home);
            message = ss::cloud::Link::isHome() ? "This is your home computer now: it sends its list of sounds."
                                                : "This is your laptop now: it suggests sounds from your home computer's list.";
            if (onChanged) onChanged();
            refresh();
        };
        offBtn.onClick = [this]
        {
            if (! offArmed) { offArmed = true; message = "Click TURN OFF HERE again to stop syncing on this computer (the cloud keeps everything)."; refresh(); return; }
            offArmed = false;
            link.turnOff();
            codeShown = typingCode = false;
            message = "The cloud is off on this computer. Your songs here and in the cloud are kept.";
            if (onChanged) onChanged();
            refresh();
        };
        closeBtn.onClick = [this] { close(); };
        auto keep = [this] (ss::cloud::Link::Keep k)
        {
            if (clashList.empty()) return;
            const auto c = clashList.front();
            link.keep (c.id, k);
            message = k == ss::cloud::Link::Keep::mine ? "Kept this computer's \"" + c.name + "\"."
                    : k == ss::cloud::Link::Keep::theirs ? "Kept the other computer's \"" + c.name + "\" (yours is in BACKUPS)."
                    : "Kept both: yours is now \"" + c.name + " (" + ga::loadSettings().deviceName + ")\".";
            if (onChanged) onChanged();
            refresh();
        };
        keepMineBtn.onClick = [keep] { keep (ss::cloud::Link::Keep::mine); };
        keepTheirsBtn.onClick = [keep] { keep (ss::cloud::Link::Keep::theirs); };
        keepBothBtn.onClick = [keep] { keep (ss::cloud::Link::Keep::both); };
        for (auto* b : { &homeBtn, &laptopBtn, &joinBtn, &codeBtn, &syncBtn, &roleBtn, &offBtn, &closeBtn, &keepMineBtn, &keepTheirsBtn, &keepBothBtn })
            addChildComponent (b);
        codeBox.setFont (sans (20.0f, true));
        codeBox.setJustification (juce::Justification::centred);
        codeBox.setTextToShowWhenEmpty ("ABCD-EFGH-JKLM-NPQR-STUV", pal().dim);
        codeBox.setInputRestrictions (40);
        codeBox.onReturnKey = [this] { startJoin(); };
        addChildComponent (codeBox);
        link.addListener (this);
    }

    CloudPanel::~CloudPanel()
    {
        link.removeListener (this);
    }

    void CloudPanel::show()
    {
        message.clear();
        syncAskedAt = 0;
        typingCode = false;
        offArmed = false;
        setVisible (true);
        toFront (true);
        refresh();
        grabKeyboardFocus();
        startTimer (1000);
    }

    void CloudPanel::close()
    {
        stopTimer();
        typingCode = codeShown = offArmed = false;
        setVisible (false);
        if (onClose) onClose();
    }

    bool CloudPanel::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::escapeKey) { close(); return true; }
        return false;
    }

    void CloudPanel::startHome()
    {
        if (busy) return;
        busy = true;
        message = "Turning it on...";
        refresh();
        juce::Component::SafePointer<CloudPanel> safe (this);
        auto* l = &link;
        juce::Thread::launch ([safe, l]
        {
            juce::String code;
            const auto problem = l->turnOn (ga::Role::home, code);
            juce::MessageManager::callAsync ([safe, problem]
            {
                if (safe == nullptr) return;
                safe->busy = false;
                safe->codeShown = problem.isEmpty();
                safe->message = problem.isEmpty() ? juce::String ("It's on. Your songs and your list of sounds are going up now.") : problem;
                if (safe->onChanged) safe->onChanged();
                safe->refresh();
            });
        });
    }

    void CloudPanel::startJoin()
    {
        if (busy) return;
        if (ga::normaliseCode (codeBox.getText()).isEmpty())
        {
            message = "The code is 20 letters and numbers (dashes and spaces don't matter). It's on your home computer: CLOUD > SHOW MY CODE.";
            refresh();
            return;
        }
        busy = true;
        message = "Joining...";
        refresh();
        juce::Component::SafePointer<CloudPanel> safe (this);
        auto* l = &link;
        const auto typed = codeBox.getText();
        juce::Thread::launch ([safe, l, typed]
        {
            const auto problem = l->join (typed, ga::Role::away);
            juce::MessageManager::callAsync ([safe, problem]
            {
                if (safe == nullptr) return;
                safe->busy = false;
                if (problem.isEmpty()) { safe->typingCode = false; safe->codeBox.clear(); }
                safe->message = problem.isEmpty() ? juce::String ("Joined. Your songs and your home computer's list of sounds are coming down now.") : problem;
                if (safe->onChanged) safe->onChanged();
                safe->refresh();
            });
        });
    }

    namespace
    {
        // What a sync problem means, in plain words
        juce::String problemText (const juce::String& err)
        {
            if (err == "offline" || err == "server-error") return "Couldn't reach the cloud (no internet?). It keeps trying by itself.";
            if (err == "unknown-code")
                return "The cloud doesn't know this computer's code. Compare it with your home computer's (SHOW MY CODE on both): "
                       "if they differ, TURN OFF HERE and join again with the home computer's code.";
            if (err == "bad-code") return "This computer's code isn't a whole code. TURN OFF HERE and join again with your home computer's code.";
            if (err == "busy") return "Another Grabber Audio app on this computer is syncing: Song Savant tries again in a moment.";
            if (err == "cloud-full") return "Your cloud is full (8 GB). Nothing new goes up until there's room.";
            if (err.startsWith ("The cloud refused")) return err;
            return "The cloud's answer wasn't what Song Savant expected (" + err + "). It tries again every few minutes.";
        }
    }

    juce::String CloudPanel::statusLine() const
    {
        if (! ss::cloud::Link::isOn()) return "Off";
        auto err = link.lastError();
        if (err == "off") err.clear();
        const int waiting = link.waiting();
        const bool neverSynced = link.lastSynced() <= 0;
        if (err == "offline" || err == "server-error")
            return waiting > 0 ? "No internet right now: " + juce::String (waiting) + (waiting == 1 ? " change waits" : " changes wait") + " to go up (it catches up by itself)"
                               : "No internet right now: it catches up by itself";
        if (err.startsWith ("The cloud refused") || err == "cloud-full" || (err.isNotEmpty() && neverSynced)) return problemText (err);
        if (waiting > 0) return juce::String (waiting) + (waiting == 1 ? " change" : " changes") + " going up...";
        if (neverSynced) return "Syncing for the first time...";
        return "Up to date (synced " + ago (link.lastSynced()) + ")";
    }

    juce::String CloudPanel::songsLine() const
    {
        int inCloud = 0;
        for (auto& item : link.sync.items ("ss.song")) if (! item.deleted) ++inCloud;
        const int here = (int) ss::mysongs::list().size();
        return "Songs: " + juce::String (inCloud) + " in the cloud, " + juce::String (here) + " in My Songs on this computer";
    }

    void CloudPanel::timerCallback()
    {
        if (! isVisible()) return;
        if (syncAskedAt > 0)
        {
            const auto now = juce::Time::currentTimeMillis();
            const auto err = link.lastError();
            if (link.lastSynced() >= syncAskedAt)
            {
                message = "Synced just now. " + songsLine() + ".";
                syncAskedAt = 0;
            }
            else if (now - syncAskedAt > 6000 && err.isNotEmpty() && err != "off")
            {
                message = "Couldn't sync: " + problemText (err);
                syncAskedAt = 0;
            }
            else if (now - syncAskedAt > 90000)
            {
                message = "No answer from the cloud yet. It keeps trying by itself; check the internet connection.";
                syncAskedAt = 0;
            }
        }
        refresh();
    }

    juce::String CloudPanel::offText() const
    {
        if (typingCode)
            return "Type the code your home computer shows (CLOUD > SHOW MY CODE). This laptop then gets your songs, and Song Savant "
                   "suggests sounds from your home computer's list, so the song you make here uses your real sounds at home.";
        return "Keep your songs in your own cloud (on your Cloudflare account), so you can work on them on your laptop and carry on "
               "at home.\n\nStart on your home computer, the one with your sounds: it sends the list of sounds you have (names only, "
               "never the sounds) and shows a code. Type that code on your laptop. Then SAVE SONG on either computer and the song is "
               "on the other one too. No internet? It keeps working and catches up later.";
    }

    juce::StringArray CloudPanel::infoLines() const
    {
        juce::StringArray lines;
        const auto s = ga::loadSettings();
        lines.add ("This computer: " + s.deviceName + (s.role == ga::Role::home ? ", your home computer (with your sounds)"
                                                                                  : ", your laptop (away from home)"));
        lines.add (statusLine());
        lines.add (songsLine());
        if (s.role == ga::Role::home)
        {
            if (auto item = link.sync.item ("ss.library", "home"))
                lines.add ("Your list of sounds is in the cloud (" + withCommas ((int) juce::JSON::parse (item->data).getProperty ("count", 0)) + " sounds)");
            else
                lines.add ("Your list of sounds goes up once Song Savant has read your libraries");
        }
        else if (auto home = const_cast<ss::cloud::Link&> (link).homeLibrary())
        {
            lines.add ("Suggesting sounds from " + (home->computer.isNotEmpty() ? home->computer : juce::String ("your home computer")) + "'s list ("
                       + withCommas ((int) home->sounds.size()) + " sounds, sent " + home->made.formatted ("%b %d") + ")");
        }
        else
            lines.add ("Waiting for your home computer's list of sounds: open Song Savant there once with the cloud on");
        juce::StringArray others;
        for (auto& d : link.computers())
            if (d.id != s.deviceId)
            {
                const auto role = juce::JSON::parse (d.data).getProperty ("role", {}).toString();
                others.add (d.name + (role == "home" ? " (home)" : role == "away" ? " (laptop)" : "") + ", seen " + ago (d.modified));
            }
        lines.add (others.isEmpty() ? juce::String ("Your other computers: none yet (type the code on your laptop)")
                                    : "Your other computers: " + others.joinIntoString ("; "));
        return lines;
    }

    void CloudPanel::refresh()
    {
        const bool on = ss::cloud::Link::isOn();
        clashList = on ? link.clashes() : std::vector<ss::cloud::Link::SongClash> {};
        homeBtn.setVisible (! on && ! typingCode);
        laptopBtn.setVisible (! on && ! typingCode);
        codeBox.setVisible (! on && typingCode);
        joinBtn.setVisible (! on && typingCode);
        joinBtn.setEnabled (! busy);
        homeBtn.setEnabled (! busy);
        for (auto* b : { &codeBtn, &syncBtn, &roleBtn, &offBtn }) b->setVisible (on);
        codeBtn.setButtonText (codeShown ? "HIDE MY CODE" : "SHOW MY CODE");
        roleBtn.setButtonText (ss::cloud::Link::isHome() ? "MAKE THIS MY LAPTOP" : "MAKE THIS MY HOME COMPUTER");
        offBtn.setButtonText (offArmed ? "YES, TURN IT OFF" : "TURN OFF HERE");
        for (auto* b : { &keepMineBtn, &keepTheirsBtn, &keepBothBtn }) b->setVisible (on && ! clashList.empty());
        resized();
        repaint();
    }

    juce::Rectangle<int> CloudPanel::tutorialArea (const juce::String& what) const
    {
        if (what == "code") return codeArea.toNearestInt();
        if (what == "clash") return clashArea.toNearestInt();
        if (what == "home") return homeBtn.getBounds();
        if (what == "laptop") return laptopBtn.getBounds();
        return card.toNearestInt();
    }

    void CloudPanel::resized()
    {
        card = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin (900.0f, (float) getWidth() - 60.0f),
                                                                   juce::jmin (640.0f, (float) getHeight() - 60.0f));
        auto r = card.reduced (40.0f, 30.0f);
        r.removeFromTop (92.0f);                              // the title
        auto bottom = r.removeFromBottom (46.0f);
        closeBtn.setVisible (true);
        closeBtn.setBounds (bottom.removeFromRight (120.0f).toNearestInt());
        if (ss::cloud::Link::isOn())
        {
            bottom.removeFromRight (12.0f);
            offBtn.setBounds (bottom.removeFromRight (170.0f).toNearestInt());
            bottom.removeFromRight (12.0f);
            roleBtn.setBounds (bottom.removeFromRight (250.0f).toNearestInt());
            syncBtn.setBounds (bottom.removeFromLeft (150.0f).toNearestInt());
            r.removeFromBottom (14.0f);
            clashArea = clashList.empty() ? juce::Rectangle<float>() : r.removeFromBottom (110.0f);
            if (! clashList.empty())
            {
                auto row = clashArea.reduced (18.0f, 12.0f).removeFromBottom (40.0f);
                keepMineBtn.setBounds (row.removeFromLeft (230.0f).toNearestInt());
                row.removeFromLeft (10.0f);
                keepTheirsBtn.setBounds (row.removeFromLeft (210.0f).toNearestInt());
                row.removeFromLeft (10.0f);
                keepBothBtn.setBounds (row.removeFromLeft (140.0f).toNearestInt());
                r.removeFromBottom (12.0f);
            }
            codeArea = r.removeFromBottom (codeShown ? 96.0f : 52.0f);
            codeBtn.setBounds (codeArea.withTrimmedLeft (codeArea.getWidth() - 190.0f).removeFromTop (40.0f).toNearestInt());
            r.removeFromBottom (8.0f);
            textArea = r;
        }
        else
        {
            textArea = r.removeFromTop (paragraphHeight (offText(), r.getWidth(), sans (15.5f)) + 54.0f);   // (+ a line for the message)
            auto buttons = r.removeFromTop (110.0f);
            if (typingCode)
            {
                auto row = buttons.removeFromTop (50.0f);
                joinBtn.setBounds (row.removeFromRight (120.0f).toNearestInt());
                row.removeFromRight (12.0f);
                codeBox.setBounds (row.toNearestInt());
            }
            else
            {
                homeBtn.setBounds (buttons.removeFromTop (48.0f).withWidth (420.0f).toNearestInt());
                buttons.removeFromTop (12.0f);
                laptopBtn.setBounds (buttons.removeFromTop (48.0f).withWidth (420.0f).toNearestInt());
            }
            codeArea = clashArea = {};
        }
    }

    void CloudPanel::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        g.fillAll (juce::Colours::black.withAlpha (isLightTheme() ? 0.35f : 0.6f));
        drawBackground (g, card);
        drawPanel (g, card, 20.0f);

        auto top = card.reduced (40.0f, 30.0f).removeFromTop (92.0f);
        g.setColour (p.text);
        g.setFont (serif (32.0f));
        g.drawText ("Work away from home", top.removeFromTop (46.0f), juce::Justification::bottomLeft, true);
        g.setColour (p.gold);
        g.setFont (sans (16.0f, true));
        g.drawText ("Your songs on your laptop, with the sounds you have at home", top.removeFromTop (28.0f), juce::Justification::centredLeft, true);

        auto t = textArea;
        if (! ss::cloud::Link::isOn())
        {
            const float used = drawParagraph (g, offText(), t, sans (15.5f), p.muted);
            t.removeFromTop (used + 16.0f);
        }
        else
        {
            g.setFont (sans (15.5f));
            for (auto& line : infoLines())
            {
                auto row = t.removeFromTop (30.0f);
                g.setColour (p.gold);
                g.fillEllipse (row.getX(), row.getCentreY() - 3.0f, 6.0f, 6.0f);
                g.setColour (p.text);
                g.drawText (line, row.withTrimmedLeft (18.0f), juce::Justification::centredLeft, true);
            }
            // the code
            auto c = codeArea;
            g.setColour (p.panelHi.withAlpha (0.6f));
            g.fillRoundedRectangle (c, 12.0f);
            auto in = c.reduced (18.0f, 10.0f);
            auto first = in.removeFromTop (30.0f);
            g.setColour (p.muted);
            g.setFont (sans (14.5f));
            g.drawText ("Your sync code", first, juce::Justification::centredLeft, true);
            if (codeShown)
            {
                g.setColour (p.gold);
                g.setFont (sans (24.0f, true));
                g.drawText (ga::showCode (ga::loadSettings().code), in.removeFromTop (32.0f), juce::Justification::centredLeft, true);
                g.setColour (p.muted);
                g.setFont (sans (13.5f));
                g.drawText ("Type it on your other computer. Keep it to yourself: it works like a password.", in, juce::Justification::centredLeft, true);
            }
            // a song changed on both computers
            if (! clashList.empty())
            {
                const auto& cl = clashList.front();
                g.setColour (p.warn.withAlpha (0.14f));
                g.fillRoundedRectangle (clashArea, 12.0f);
                g.setColour (p.warn);
                g.drawRoundedRectangle (clashArea, 12.0f, 1.2f);
                auto in2 = clashArea.reduced (18.0f, 10.0f);
                g.setFont (sans (15.5f, true));
                g.drawText ("\"" + cl.name + "\" was changed on both computers"
                                + (cl.otherComputer.isNotEmpty() ? " (here and on " + cl.otherComputer + ")" : juce::String())
                                + (clashList.size() > 1 ? "   (+" + juce::String ((int) clashList.size() - 1) + " more)" : juce::String()),
                            in2.removeFromTop (24.0f), juce::Justification::centredLeft, true);
                g.setColour (p.muted);
                g.setFont (sans (13.5f));
                g.drawText ("Which one do you want? Nothing is lost: the one you don't keep goes to BACKUPS.", in2.removeFromTop (22.0f),
                            juce::Justification::centredLeft, true);
            }
        }
        if (message.isNotEmpty())
        {
            g.setColour (p.gold);
            g.setFont (sans (14.5f, true));
            auto line = ss::cloud::Link::isOn() ? textArea.withTop (textArea.getBottom() - 26.0f)
                                                : textArea.withTop (textArea.getBottom() - 26.0f);
            g.drawText (message, line, juce::Justification::centredLeft, true);
        }
    }
}
