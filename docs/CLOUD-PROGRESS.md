# Grabber Audio Cloud: step 2 (Song Savant) progress

The plan is `docs/CLOUD-PLAN.md` (Part 2, "Song Savant"). Step 1 (the cloud and the shared module) is finished and
lives in https://github.com/DK7602/Grabber-Audio-Cloud. Each piece here is committed and pushed as soon as it works,
and ticked, so a session that stops (a usage limit, a container reset) carries on from the first unticked item.
Release: Song Savant 1.24.0 (version bump, Manual, ROADMAP, README, CI green, the Windows artifact link to the owner).

- [x] 1. The module in the build: a copy of `grabber_cloud` in `ThirdParty/grabber_cloud` (from Grabber-Audio-Cloud
        `client/grabber_cloud`), linked into SSShared; curl on Linux (CMake + build.yml); the tests use a made-up
        shared folder so they never touch the real `Grabber Audio` folder
- [x] 2. "Only what you have": `ga::markInstalled` when the app or plug-in starts
- [x] 3. The drive rule: the folders you add on SETUP CHECK ("also look in") are kept by their drive (`toPortable`)
- [x] 4. `Source/core/CloudLink.*` (no UI): the home library up (`ss.library`, a gzipped blob), away palettes from it
        (sounds marked "at home" / "on this computer too"), songs up and down (`ss.song`, mirrored into My Songs with a
        backup first), clashes, and the `device` item
- [x] 5. The CLOUD panel (header button): turn on (home / laptop), the code, I HAVE A CODE, status, SYNC NOW, clashes
        (KEEP THIS ONE / KEEP THE OTHER / KEEP BOTH), TURN OFF HERE; the cards' "at home" mark
- [x] 6. For Koolaid Man (only when Koolaid Man is installed): song.wav, drums.wav, map.json in
        Documents/Song Savant/For Koolaid Man/<song id>/ (`Source/core/ForKoolaidMan.*`: on SAVE SONG, and for a song
        the cloud brings; renamed and removed with the song; `testKoolaidMan`)
- [x] 7. Tests (`testCloud`): home library -> away palettes, a song saved away opens at home, the drive rule on the
        extra folders, nothing offered for apps that aren't installed, offline then catching up, clashes keep both
- [ ] 8. Release 1.24.0: Manual "Working away from home", ROADMAP, README, screenshots looked at, CI green

## Notes for whoever carries on
- Items 1-7 are done: 597 checks pass (824+ with the screenshots), and the cloud-off, cloud-laptop and cloud-on
  screenshots were looked at. Item 8 (the release) is what's left: the Manual, ROADMAP and README are written; the
  version is 1.24.0; then push, watch CI, and give the owner the Windows artifact link.
- The cloud's own tests and the module's source of truth are in Grabber-Audio-Cloud; if the module changes there,
  copy it here again (and the other way round: fix it there first).
- The live cloud: https://grabber-audio-cloud.dking7602.workers.dev (`defaultServerUrl()`).
