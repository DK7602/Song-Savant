# Grabber Audio Cloud: step 1 progress

The plan is `docs/CLOUD-PLAN.md`. Step 1 = the cloud itself, the shared piece every app uses to talk to it, the
"only what you have" rule and the SanDisk drive rule. Each piece is committed and pushed as soon as it works, and
ticked here, so a session that stops (a usage limit, a container reset) carries on from the first unticked item.

This folder (`cloud/` in Song Savant) is a staging place: it moves to its own repository, **Grabber-Audio-Cloud**,
once the owner has made it. Nothing here is part of the Song Savant app's build.

- [x] 1. The server: accounts, items (with apps and kinds), blobs (R2), size caps, cleanup, `forget` (`server/`)
- [x] 2. The server's tests: a local server (Node's SQLite for D1, memory for R2) and smoke tests for every endpoint
- [x] 3. The shared C++ piece (`client/`, a JUCE module): settings shared by every app on a computer (code, device, role)
- [x] 4. ... the "only what you have" registry (`%APPDATA%\Grabber Audio\Installed`)
- [x] 5. ... the drive rule (sounds found by their drive's id, not its letter; old paths moved over)
- [x] 6. ... the sync client: create / join, changes, put with conflicts, blobs, an offline outbox, the device item
- [x] 7. The client's tests (a console runner against the local server; the drive rule with a pretend E: and D:)
- [x] 8. GitHub Actions for the new repository: test everything, then deploy (D1 database, R2 bucket, schema)
- [ ] 9. Setup steps for the owner (the repository, the Cloudflare token and secrets) and the move to the new repository
  - [x] 9a. The steps, in plain words: `README.md`
  - [ ] 9b. The owner makes the repository Grabber-Audio-Cloud (offered to them); then copy this folder's contents
        to its root (`.github/` included), push to `main`, and remove `cloud/` from Song Savant (a short note stays)
  - [ ] 9c. The owner adds the two secrets and runs the workflow; check it went green and the address matches
        `defaultServerUrl()`

## Notes for whoever carries on
- Server tests: `cd cloud/server && node --no-warnings test/unit.mjs`, then `QUOTA_BYTES=200000 node --no-warnings
  test/local-server.mjs 8791 &` and `node test/smoke.mjs http://127.0.0.1:8791` (Node 22 or newer, nothing to install).
- The account id is SHA-256 of "grabber-audio-cloud:" + the code, so Key Compass's codes work as they are, but its
  songs move across app-side (step 6).
- Client tests: `cmake -S cloud/client/tests -B /tmp/gact -G Ninja -DFETCHCONTENT_SOURCE_DIR_JUCE=build/_deps/juce-src`
  (or leave the last part off to download JUCE 8.0.10), `cmake --build /tmp/gact`, then
  `/tmp/gact/GACloudTests_artefacts/Release/GACloudTests` (49 checks, no cloud) or with a local server's url as the
  argument (103 checks: talking to the cloud and two pretend computers syncing). Linux needs `libcurl4-openssl-dev`.
- Using the module in an app (steps 2-6): `juce_add_module (.../grabber_cloud)`, link `grabber_cloud`, and on Linux
  the app needs `NEEDS_CURL TRUE` (Song Savant builds with JUCE_USE_CURL=0 today; Windows and Mac don't need curl).
  Call `ga::markInstalled` at start-up, keep one `ga::Sync` per app, and run `ga::upgradePath` over saved sound paths.
- The drive rule's Windows part (`GetVolumeInformationW`) is only built and checked on Windows: item 8's workflow
  builds and runs the client tests on Windows too.
- The workflow (`.github/workflows/cloud.yml`) expects this folder to be the repository's root. It hasn't run yet: it
  first runs when this moves to Grabber-Audio-Cloud, so watch that run's Windows and Mac client builds.
