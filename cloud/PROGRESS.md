# Grabber Audio Cloud: step 1 progress

The plan is `docs/CLOUD-PLAN.md`. Step 1 = the cloud itself, the shared piece every app uses to talk to it, the
"only what you have" rule and the SanDisk drive rule. Each piece is committed and pushed as soon as it works, and
ticked here, so a session that stops (a usage limit, a container reset) carries on from the first unticked item.

This folder (`cloud/` in Song Savant) is a staging place: it moves to its own repository, **Grabber-Audio-Cloud**,
once the owner has made it. Nothing here is part of the Song Savant app's build.

- [ ] 1. The server: accounts, items (with apps and kinds), blobs (R2), size caps, cleanup, `forget` (`server/`)
- [ ] 2. The server's tests: a local server (Node's SQLite for D1, memory for R2) and smoke tests for every endpoint
- [ ] 3. The shared C++ piece (`client/`, a JUCE module): settings shared by every app on a computer (code, device, role)
- [ ] 4. ... the "only what you have" registry (`%APPDATA%\Grabber Audio\Installed`)
- [ ] 5. ... the drive rule (sounds found by their drive's id, not its letter; old paths moved over)
- [ ] 6. ... the sync client: create / join, changes, put with conflicts, blobs, an offline outbox, the device item
- [ ] 7. The client's tests (a console runner against the local server; the drive rule with a pretend E: and D:)
- [ ] 8. GitHub Actions for the new repository: test everything, then deploy (D1 database, R2 bucket, schema)
- [ ] 9. Setup steps for the owner (the repository, the Cloudflare token and secrets) and the move to the new repository
