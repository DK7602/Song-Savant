// Song Savant - builds the catalog on a background thread (it takes a second or two) so the window never waits.
// Then it finds out what any unlabelled plug-ins are (with the Song Savant Scanner, one plug-in at a time) and, if
// that taught it anything, reads the libraries again so those instruments can be suggested too.
#pragma once

#include "Catalog.h"
#include "PluginProfiles.h"
#include "PluginTypes.h"
#include <functional>
#include <memory>

namespace ss
{
    class CatalogJob : private juce::Thread
    {
    public:
        CatalogJob() : juce::Thread ("Song Savant catalog") {}
        ~CatalogJob() override       { cancelFlag = true; stopThread (10000); }

        void start (const SystemLocations& l)
        {
            if (isThreadRunning()) return;
            {
                const juce::ScopedLock sl (lock);
                loc = l;
            }
            cancelFlag = false;
            startThread (juce::Thread::Priority::normal);
        }

        bool isBuilding() const                              { return isThreadRunning() && ! checking.load(); }
        bool isCheckingPlugins() const                       { return isThreadRunning() && checking.load(); }
        std::pair<int, int> pluginCheckProgress() const      { return { checkDone.load(), checkTotal.load() }; }
        int generation() const                               { return gen.load(); }
        std::shared_ptr<const Catalog> catalog() const       { const juce::ScopedLock sl (lock); return latest; }
        // what this computer has itself (catalog() is the home computer's list instead when you're away: `finish`)
        std::shared_ptr<const Catalog> ownCatalog() const    { const juce::ScopedLock sl (lock); return own; }

        // Set by the processor: turns this computer's catalog into the one Song Savant uses (the cloud's home list,
        // away), and hears each new one (the home computer sends it to the cloud). Both run on the calling thread.
        std::function<Catalog (const Catalog&)> finish;
        std::function<void (std::shared_ptr<const Catalog>)> onBuilt;

        void setCatalog (Catalog c)                          // tests and screenshots
        {
            auto mine = std::make_shared<const Catalog> (std::move (c));
            auto used = finish ? std::make_shared<const Catalog> (finish (*mine)) : mine;
            {
                const juce::ScopedLock sl (lock);
                own = mine;
                latest = used;
                ++gen;
            }
            if (onBuilt) onBuilt (mine);
        }

        // The home list changed (or away / home did): the same catalog, finished again (no reading of the libraries)
        void refinish()
        {
            std::shared_ptr<const Catalog> mine;
            {
                const juce::ScopedLock sl (lock);
                mine = own;
            }
            if (mine == nullptr) return;
            auto used = finish ? std::make_shared<const Catalog> (finish (*mine)) : mine;
            const juce::ScopedLock sl (lock);
            latest = used;
            ++gen;
        }

    private:
        void run() override
        {
            SystemLocations l;
            {
                const juce::ScopedLock sl (lock);
                l = loc;
            }
            auto c = buildCatalog (l, cancelFlag);
            if (cancelFlag.load()) return;
            setCatalog (std::move (c));

            // plug-ins that don't say what they are (and that Song Savant doesn't know by name): ask them
            std::vector<PluginInfo> unknown;
            for (auto& p : pluginsToCheck (installedPlugins (l, &cancelFlag)))
                if (profileFor (p) == nullptr) unknown.push_back (p);
            if (unknown.empty() || ! scannerProgram().existsAsFile() || cancelFlag.load()) return;

            checkDone = 0;
            checkTotal = (int) unknown.size();
            checking = true;
            const int checked = checkPlugins (unknown, cancelFlag, 300, [this] (int done, int total)
            {
                checkDone = done;
                checkTotal = total;
            });
            checking = false;
            if (checked == 0 || cancelFlag.load()) return;

            auto again = buildCatalog (l, cancelFlag);
            if (! cancelFlag.load()) setCatalog (std::move (again));
        }

        mutable juce::CriticalSection lock;
        SystemLocations loc;
        std::shared_ptr<const Catalog> latest, own;
        std::atomic<bool> cancelFlag { false };
        std::atomic<int> gen { 0 };
        std::atomic<bool> checking { false };
        std::atomic<int> checkDone { 0 }, checkTotal { 0 };
    };
}
