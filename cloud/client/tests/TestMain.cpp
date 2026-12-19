// The Grabber Audio Cloud client's tests. GACloudTests [server url]: without a url, everything that needs no cloud
// (settings, the installed list, the drive rule, the offline copy); with one, also talking to that cloud and two
// computers syncing through it. Each test works in its own made-up folders: nothing on this computer is touched.
#include <grabber_cloud/grabber_cloud.h>
#include <iostream>

namespace
{
    int checks = 0, failures = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
        {
            ++failures;
            std::cout << "  FAILED: " << what << std::endl;
        }
    }

    // A made-up computer: its own app data folder, with the cloud's settings in it
    struct Computer
    {
        juce::File folder;
        explicit Computer (const juce::File& f) : folder (f) { folder.createDirectory(); }
        void use() const { ga::setSharedFolderForTests (folder); }
    };

    juce::File makeFile (const juce::File& f, const juce::String& text)
    {
        f.getParentDirectory().createDirectory();
        f.replaceWithText (text);
        return f;
    }

    //==============================================================================
    void testSettings (const juce::File& tmp)
    {
        std::cout << "settings" << std::endl;
        Computer pc (tmp.getChildFile ("settings-pc"));
        pc.use();
        auto s = ga::loadSettings();
        check (s.deviceId.isNotEmpty(), "a deviceId is made the first time");
        check (s.deviceName.isNotEmpty(), "the computer has a name");
        check (! s.isOn(), "the cloud starts off");
        check (ga::loadSettings().deviceId == s.deviceId, "the deviceId stays the same");
        check (s.server() == ga::defaultServerUrl(), "the default server");

        const auto code = ga::newSyncCode();
        check (code.length() == 20, "a code has 20 characters");
        check (code.containsOnly ("23456789ABCDEFGHJKLMNPQRSTUVWXYZ"), "a code has no 0, O, 1 or I");
        check (ga::newSyncCode() != code, "codes differ");
        const auto shown = ga::showCode (code);
        check (shown.length() == 24 && shown[4] == '-', "shown in groups of 4: " + shown);
        check (ga::normaliseCode (shown.toLowerCase()) == code, "typed in small letters with dashes still works");
        check (ga::normaliseCode (" " + shown.replace ("-", " ") + " ") == code, "typed with spaces still works");
        check (ga::normaliseCode ("ABC") == "", "too short is not a code");
        check (ga::normaliseCode ("ABCDEFGHJKLMNPQRSTU0") == "", "a 0 is not in codes");

        s.code = code;
        s.role = ga::Role::home;
        s.deviceName = "Home PC";
        check (ga::saveSettings (s), "settings save");
        const auto back = ga::loadSettings();
        check (back.code == code && back.role == ga::Role::home && back.deviceName == "Home PC" && back.deviceId == s.deviceId,
               "settings come back as saved");
        check (pc.folder.getChildFile ("Cloud/settings.json").existsAsFile(), "they live in Cloud/settings.json");
        check (ga::roleFromName (ga::roleName (ga::Role::away)) == ga::Role::away, "role names round trip");
    }

    //==============================================================================
    void testInstalled (const juce::File& tmp)
    {
        std::cout << "installed apps" << std::endl;
        Computer pc (tmp.getChildFile ("installed-pc"));
        pc.use();
        check (! ga::isInstalled (ga::apps::grooveGrabber), "nothing is installed at first");
        check (ga::installedApps().isEmpty(), "an empty list");

        const auto gg = makeFile (tmp.getChildFile ("Program Files/Groove Grabber.vst3/x"), "plug-in").getParentDirectory();
        const auto ss = makeFile (tmp.getChildFile ("Program Files/Song Savant.exe"), "app");
        ga::markInstalled (ga::apps::grooveGrabber, "1.0.34", ga::Format::vst3, gg);
        ga::markInstalled (ga::apps::songSavant, "1.23.0", ga::Format::standalone, ss);
        check (ga::isInstalled (ga::apps::grooveGrabber) && ga::isInstalled (ga::apps::songSavant), "both are installed");
        check (! ga::isInstalled (ga::apps::koolaidMan), "Koolaid Man isn't");
        check (ga::installedApps() == juce::StringArray ({ "ss", "gg" }), "in the apps' order: " + ga::installedApps().joinIntoString (","));
        check (ga::appName ("km") == "Koolaid Man", "app names");

        ga::markInstalled (ga::apps::songSavant, "1.23.0", ga::Format::vst3, makeFile (gg.getSiblingFile ("Song Savant.vst3"), "plug-in"));
        auto info = ga::findInstalled (ga::apps::songSavant);
        check (info && info->version == "1.23.0", "its version");
        check (info && info->copies.size() == 2, "the standalone and the plug-in are two copies");

        ga::markInstalled (ga::apps::songSavant, "1.24.0", ga::Format::standalone, ss);
        info = ga::findInstalled (ga::apps::songSavant);
        check (info && info->version == "1.24.0", "an update changes the version");

        gg.deleteRecursively();
        check (! ga::isInstalled (ga::apps::grooveGrabber), "an uninstalled app isn't offered");
        check (ga::installedApps() == juce::StringArray ({ "ss" }), "so the list has Song Savant only");
    }

    //==============================================================================
    void testDrives (const juce::File& tmp)
    {
        std::cout << "drives" << std::endl;
        const auto home = tmp.getChildFile ("Users/Owner");
        const auto cDrive = tmp.getChildFile ("C");
        const auto eDrive = tmp.getChildFile ("E");
        const auto dDrive = tmp.getChildFile ("D");
        home.createDirectory();
        ga::setHomeForTests (home);

        const juce::String sandiskId = "1A2B-3C4D";
        const auto kick = makeFile (eDrive.getChildFile ("Samples/Drums/Kick 01.wav"), "kick");

        // at home: the SanDisk is E:
        ga::setVolumesForTests ([=] { return std::vector<ga::Volume> { { "9F00-0001", "Windows", cDrive, true, false },
                                                                       { sandiskId, "SanDisk Extreme", eDrive, false, true } }; });
        const auto stored = ga::toPortable (kick);
        check (stored == "vol|1A2B-3C4D|SanDisk Extreme|Samples/Drums/Kick 01.wav", "kept by the drive's id: " + stored);
        check (ga::isPortable (stored) && ga::volumeIdOf (stored) == sandiskId, "it is portable, on the SanDisk");
        check (ga::fromPortable (stored).file == kick, "found at home");
        check (ga::upgradePath (kick.getFullPathName()) == stored, "an old full path moves over");
        check (ga::upgradePath (stored) == stored, "a portable one stays");

        const auto doc = makeFile (home.getChildFile ("Documents/Groove Grabber/Kits/Dusty.ggkit"), "kit");
        check (ga::toPortable (doc) == "home|Documents/Groove Grabber/Kits/Dusty.ggkit", "your own folders: " + ga::toPortable (doc));
        check (ga::fromPortable ("home|Documents/Groove Grabber/Kits/Dusty.ggkit").file == doc, "found in your folders");
        const auto onC = cDrive.getChildFile ("Sounds/Snare.wav");
        check (ga::toPortable (onC) == onC.getFullPathName(), "the Windows drive keeps the full path");

        // on the laptop: the same SanDisk is D:
        eDrive.moveFileTo (dDrive);
        ga::setVolumesForTests ([=] { return std::vector<ga::Volume> { { "7777-0002", "Windows", cDrive, true, false },
                                                                       { sandiskId, "SanDisk Extreme", dDrive, false, true } }; });
        const auto onLaptop = ga::fromPortable (stored);
        check (onLaptop.connected && onLaptop.file == dDrive.getChildFile ("Samples/Drums/Kick 01.wav") && onLaptop.file.existsAsFile(),
               "found on the laptop as D: " + onLaptop.file.getFullPathName());

        // the laptop without it plugged in
        ga::setVolumesForTests ([=] { return std::vector<ga::Volume> { { "7777-0002", "Windows", cDrive, true, false } }; });
        const auto unplugged = ga::fromPortable (stored);
        check (! unplugged.connected && unplugged.file == juce::File() && unplugged.volumeLabel == "SanDisk Extreme",
               "not connected (never missing), and says which drive to plug in");

        // a copy of the drive (another id, the same name) that has the sound
        ga::setVolumesForTests ([=] { return std::vector<ga::Volume> { { "5555-0003", "SanDisk Extreme", dDrive, false, true } }; });
        const auto copy = ga::fromPortable (stored);
        check (copy.connected && copy.file.existsAsFile(), "a drive with the same name that has the file is used");
        check (! ga::fromPortable ("vol|1A2B-3C4D|SanDisk Extreme|Samples/Nope.wav").connected, "but not for a file it doesn't have");

        ga::setVolumesForTests (nullptr);
        ga::setHomeForTests ({});
    }

    //==============================================================================
    void testOffline (const juce::File& tmp)
    {
        std::cout << "the copy on this computer (offline)" << std::endl;
        Computer pc (tmp.getChildFile ("offline-pc"));
        pc.use();
        auto s = ga::loadSettings();
        s.code = ga::newSyncCode();
        s.serverUrl = "http://127.0.0.1:9";                     // nothing there: offline
        ga::saveSettings (s);

        ga::Sync sync ("ss", { "ss" });
        sync.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":92}");
        sync.save ("ss.song", "night-drive", "Night Drive", "{\"bpm\":120}");
        check (sync.items ("ss.song").size() == 2, "saved at once, cloud or not");
        check (sync.item ("ss.song", "back-roads") && sync.item ("ss.song", "back-roads")->data == "{\"bpm\":92}", "read back");
        check (sync.waiting() == 2, "both wait to be sent");
        sync.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":94}");
        check (sync.waiting() == 2 && sync.item ("ss.song", "back-roads")->data == "{\"bpm\":94}", "a second change replaces the first");
        sync.remove ("ss.song", "night-drive");
        check (sync.items ("ss.song").size() == 1 && sync.waiting() == 1, "removing one never sent: just gone");
        check (! sync.syncNow() && sync.lastError() == "offline", "offline: " + sync.lastError());
        check (sync.waiting() == 1, "still waiting after a failed try");

        ga::Sync again ("ss", { "ss" });                          // the app opened again (or a second copy)
        check (again.items ("ss.song").size() == 1 && again.waiting() == 1, "kept on disk");
        check (sync.folder() == pc.folder.getChildFile ("Cloud/ss"), "in Cloud/<app>");
    }

    //==============================================================================
    void testConnection (const juce::File& tmp, const juce::String& server)
    {
        std::cout << "talking to the cloud (" << server << ")" << std::endl;
        juce::ignoreUnused (tmp);
        ga::Connection none (server, {});
        check (none.health().ok, "the cloud is there");
        const auto code = ga::newSyncCode();
        ga::Connection c (server, code);
        check (c.join().error == "unknown-code", "a code nobody made isn't known");
        check (c.create().ok, "create");
        check (c.join().ok, "join");

        ga::Item song;
        song.kind = "ss.song";
        song.id = "back-roads";
        song.name = "Back Roads";
        song.data = "{\"bpm\":92}";
        auto r = c.put (song);
        check (r.ok && (int) r.json["rev"] == 1, "put a song");
        r = c.put (song);
        check (r.error == "conflict" && (int) r.json["item"]["rev"] == 1, "putting over a newer one is a conflict");

        juce::MemoryBlock audio;
        for (int i = 0; i < 50000; ++i) audio.append ("kick", 4);
        const auto hash = ga::Connection::hashOf (audio);
        check (hash.length() == 64, "a SHA-256");
        check (c.hasBlobs ({ hash }).json["have"].size() == 0, "the cloud hasn't the file yet");
        r = c.putBlob (audio);
        check (r.ok && (int) r.json["size"] == (int) audio.getSize(), "upload a file: " + r.error);
        check (c.hasBlobs ({ hash }).json["have"].size() == 1, "now it has");
        const auto down = tmp.getChildFile ("down/kick.wav");
        r = c.getBlob (hash, down);
        juce::MemoryBlock back;
        down.loadFileAsData (back);
        check (r.ok && back == audio, "download it, the same bytes: " + r.error);
        check (! c.getBlob (juce::String::repeatedString ("0", 64), tmp.getChildFile ("down/none.wav")).ok, "a file it hasn't");

        song.rev = 1;
        r = c.put (song, { hash });
        check (r.ok, "a song that uses the file");
        check (c.deleteBlob (hash).error == "in-use", "a file a song uses stays");
        auto ch = c.changes (0, { "ss" });
        check (ch.ok && ch.json["items"].size() == 1 && ch.json["items"][0]["name"] == "Back Roads", "changes");
        check (c.usage().ok, "usage");
        check (c.forget().ok, "forget");
        check (c.join().error == "unknown-code", "forgotten");
        check (ga::Connection (juce::String ("http://127.0.0.1:9"), code).health().offline(), "nothing there: offline");
    }

    //==============================================================================
    void testTwoComputers (const juce::File& tmp, const juce::String& server)
    {
        std::cout << "two computers" << std::endl;
        Computer home (tmp.getChildFile ("home-pc")), laptop (tmp.getChildFile ("laptop"));

        // turned on at home, the code typed on the laptop
        home.use();
        { auto s = ga::loadSettings(); s.serverUrl = server; s.deviceName = "Home PC"; ga::saveSettings (s); }
        juce::String code;
        check (ga::startCloud (ga::Role::home, code).ok && code.length() == 20, "turned on at home");
        check (ga::loadSettings().isOn() && ga::loadSettings().role == ga::Role::home, "home is home");
        const auto homeId = ga::loadSettings().deviceId;
        laptop.use();
        { auto s = ga::loadSettings(); s.serverUrl = server; s.deviceName = "Laptop"; ga::saveSettings (s); }
        check (ga::joinCloud ("nope", ga::Role::away).error == "bad-code", "a wrong code");
        check (ga::joinCloud (ga::showCode (code).toLowerCase(), ga::Role::away).ok, "the laptop joins with the code");
        check (ga::loadSettings().code == code && ga::loadSettings().deviceId != homeId, "the same cloud, another computer");

        ga::Sync atHome ("ss", { "ss" }), onLaptop ("ss", { "ss" });

        // home: a song with a file
        home.use();
        const auto guide = makeFile (tmp.getChildFile ("home-files/guide.wav"), "a guide vocal");
        const auto guideHash = ga::Connection::hashOf (guide);
        atHome.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":92,\"guide\":\"" + guideHash + "\"}", { guide });
        atHome.describeThisComputer();
        check (atHome.syncNow() && atHome.waiting() == 0, "home sends: " + atHome.lastError());
        check (atHome.lastSynced() > 0, "when it last synced");

        // the laptop gets it, and the file
        laptop.use();
        int changed = 0;
        onLaptop.onChanged = [&] { ++changed; };
        check (onLaptop.syncNow(), "the laptop fetches: " + onLaptop.lastError());
        check (changed > 0, "the app hears something came");
        auto got = onLaptop.item ("ss.song", "back-roads");
        check (got && got->name == "Back Roads" && got->rev == 1 && got->device == homeId, "the song is on the laptop");
        const auto devices = onLaptop.items ("device");
        check (devices.size() == 1 && devices[0].name == "Home PC", "it sees the home computer");
        const auto there = tmp.getChildFile ("laptop-files/guide.wav");
        check (onLaptop.fetchFile (guideHash, there) && there.loadFileAsString() == "a guide vocal", "and its file");

        // changed on the laptop, seen at home
        onLaptop.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":96}");
        check (onLaptop.syncNow() && onLaptop.waiting() == 0, "the laptop sends its change");
        home.use();
        check (atHome.syncNow(), "home fetches");
        got = atHome.item ("ss.song", "back-roads");
        check (got && got->data == "{\"bpm\":96}" && got->rev == 2, "home has the laptop's change");

        // changed on both before either synced: a clash, the owner chooses
        atHome.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":100}");
        laptop.use();
        onLaptop.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":88}");
        check (onLaptop.syncNow(), "the laptop sends first");
        home.use();
        check (atHome.syncNow(), "home tries (no error: it's a clash, not a failure)");
        auto clashes = atHome.clashes();
        check (clashes.size() == 1 && clashes[0].mine.data == "{\"bpm\":100}" && clashes[0].theirs.data == "{\"bpm\":88}",
               "a clash: mine and theirs");
        check (atHome.item ("ss.song", "back-roads")->data == "{\"bpm\":88}", "meanwhile the cloud's is shown");
        atHome.resolve ("ss.song", "back-roads", ga::Sync::Keep::both, "back-roads-home");
        check (atHome.syncNow() && atHome.clashes().empty() && atHome.waiting() == 0, "keep both");
        check (atHome.items ("ss.song").size() == 2, "two songs now");

        atHome.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":101}");
        laptop.use();
        onLaptop.save ("ss.song", "back-roads", "Back Roads", "{\"bpm\":87}");
        onLaptop.syncNow();
        home.use();
        atHome.syncNow();
        atHome.resolve ("ss.song", "back-roads", ga::Sync::Keep::mine);
        check (atHome.syncNow() && atHome.item ("ss.song", "back-roads")->data == "{\"bpm\":101}", "keep mine");
        laptop.use();
        onLaptop.syncNow();
        check (onLaptop.item ("ss.song", "back-roads")->data == "{\"bpm\":101}", "the laptop gets the one kept");

        // removed on one, gone on the other
        onLaptop.remove ("ss.song", "back-roads-home");
        check (onLaptop.syncNow() && onLaptop.items ("ss.song").size() == 1, "removed on the laptop");
        home.use();
        atHome.syncNow();
        check (atHome.items ("ss.song").size() == 1, "and gone at home");

        // only the apps asked for come down (and the computers always)
        atHome.save ("ss.song", "x", "X", "{}");
        ga::Sync ggAtHome ("gg", { "gg" });
        ggAtHome.save ("gg.kit", "dusty", "Dusty", "{}");
        check (ggAtHome.syncNow() && atHome.syncNow(), "two apps at home");
        laptop.use();
        ga::Sync ggOnLaptop ("gg", { "gg" });
        check (ggOnLaptop.syncNow(), "Groove Grabber on the laptop");
        check (ggOnLaptop.items ("gg.kit").size() == 1 && ggOnLaptop.items ("ss.song").empty() && ggOnLaptop.items ("device").size() == 1,
               "it has its kits and the computers, not Song Savant's songs");

        // offline on the laptop: kept, sent later
        { auto s = ga::loadSettings(); s.serverUrl = "http://127.0.0.1:9"; ga::saveSettings (s); }
        onLaptop.save ("ss.song", "beach", "Beach", "{}");
        check (! onLaptop.syncNow() && onLaptop.waiting() == 1, "no internet: it waits");
        { auto s = ga::loadSettings(); s.serverUrl = server; ga::saveSettings (s); }
        check (onLaptop.syncNow() && onLaptop.waiting() == 0, "back online: sent");

        // in the background, soon after a save
        onLaptop.startBackground (60000);
        onLaptop.save ("ss.song", "lake", "Lake", "{}");
        for (int i = 0; i < 100 && onLaptop.waiting() > 0; ++i) juce::Thread::sleep (100);
        check (onLaptop.waiting() == 0, "the background sends it");
        onLaptop.stopBackground();

        // turned off on the laptop: the cloud keeps it all
        ga::leaveCloud();
        check (! ga::loadSettings().isOn(), "off on the laptop");
        check (! onLaptop.syncNow() && onLaptop.lastError() == "off", "nothing sent when off");
        home.use();
        check (atHome.syncNow() && atHome.item ("ss.song", "lake"), "home carries on");
        check (ga::Connection (server, code).forget().ok, "(tidy: forget the test cloud)");
    }
}

int main (int argc, char* argv[])
{
    const juce::String server = argc > 1 ? juce::String (argv[1]) : juce::String();
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("ga-cloud-tests", {});
    tmp.createDirectory();

    testSettings (tmp);
    testInstalled (tmp);
    testDrives (tmp);
    testOffline (tmp);
    if (server.isNotEmpty())
    {
        testConnection (tmp, server);
        testTwoComputers (tmp, server);
    }
    else
        std::cout << "(no server url: the cloud tests were skipped)" << std::endl;

    ga::setSharedFolderForTests ({});
    tmp.deleteRecursively();
    std::cout << checks - failures << " of " << checks << " checks passed" << std::endl;
    return failures == 0 ? 0 : 1;
}
