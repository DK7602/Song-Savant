# Grabber Audio Cloud: the plan

*Written December 2026 with the owner. Nothing here is built yet. It covers five apps: Song Savant, Groove Grabber,
Sample Snagger, Key Compass and Koolaid Man. Each app's own Claude session builds its part from this plan, so they
all fit the same cloud.*

---

## Part 1: in plain words (for the owner)

### What it's for
Build a whole song on the laptop while away (sections, chords, parts, drum kits, grooves, drops, transitions, samples
you snag), then at home open it on the PC and drag the parts into Cubase with your real sounds.

### The big idea: home base
- **Your home PC is home base.** It has your sounds and instruments. It scans them as usual and puts **the list** of
  what you own in the cloud: names, what each sound is, and what Groove Grabber measured about each sample (pitch,
  ring time, brightness). Never the sounds themselves.
- **The laptop is "away".** It suggests sounds from the home PC's list, not from what's on the laptop.
- **Your work lives in the cloud.** Songs, kits, grooves, drops and snags go up as you save and come down on the other
  computer.
- **Back home**, everything you did is there, pointing at your real sounds.

### One cloud, one code
It's your own cloud, on the Cloudflare account you already have, built the way Key Compass's sync already works.
- **Turn it on once** on the home PC: it shows a **sync code**.
- **Type that code** on the laptop. That's the only setup.
- **The code is like a password.** Anyone with it can see your songs, so keep it to yourself.
- **Key Compass's songs move into the same cloud**, so it ends up as one code for all five apps.
- **Cost:** Cloudflare's free amounts should cover it (10 GB of audio storage, plenty for songs and lists).
- **No internet on the trip?** Every app keeps working from the last copy it has and catches up when you're back
  online.
- **Saved on both computers?** If you changed the same song on both before they caught up, the app asks: keep this
  one, keep the other, or keep both.

### Only what you have
An app shows sync options only for apps that are installed on that computer.
- Koolaid Man shows **Sync to Song Savant** only if Song Savant is there.
- Song Savant offers Groove Grabber only if Groove Grabber is there.
- An app you don't have never appears in any menu.
- Nothing about the cloud shows at all until you turn it on.

### Your SanDisk drive
All your samples are on your SanDisk Extreme portable drive. If you take it with you, the laptop uses the real samples
on it, so you hear your real drums and sounds, not stand-ins.
- **Today the apps remember each sound by its full address, drive letter included** (like `E:\Samples\Kick 01.wav`).
  Windows often gives the same drive a different letter on another computer (E: at home, D: on the laptop). So the apps
  will learn to recognise **the drive itself** (every drive has its own ID number) and remember each sound as
  "on the SanDisk, in Samples\Kick 01.wav". Whatever letter Windows gives it, everything is found.
- **Belt and braces (a 1-minute job you can do yourself):** in Windows' Disk Management, give the SanDisk the same
  letter on both computers.
- **Samples you add to the drive on the trip** are measured on the laptop and are on the drive itself, so the home PC
  finds them on its next scan.
- **Instruments** (Analog Lab, Groove Agent and other plug-ins) are installed and licensed per computer, not on the
  drive. If you install some of them on the laptop too, Song Savant marks those sounds "on this computer too" and lets
  you preview them. The rest show as "at home".
- **Without the drive**, everything still works: you get the stand-ins and the kits you packed (below).

### App by app

**Song Savant** (works almost fully away)
- Describe the song, get the palette (from the home list), arrange, chords, piano roll, parts, SAVE SONG.
- Its play button already uses its own simple practice sounds, so you hear the whole song on the laptop.
- At home: open the song; the cards point at your real presets; drag into Cubase as always.

**Groove Grabber** (both ways of hearing drums, as you chose)
- On the laptop it picks kits **from the home list, with the same rules it uses at home**, tuned to your key. It
  chooses the very same samples it would at home.
- **With the SanDisk plugged in:** each pad plays the real sample.
- **Without it:** each pad plays a generic stand-in shaped like the real one (a kick at the real kick's pitch, a snare
  that rings about as long, an 808 tuned to the song).
- **Pack for the trip:** on MY KITS at home, mark kits to take. Their real sounds go up to the cloud (a few megabytes
  per kit), and on the laptop those kits play your real samples even without the drive.
- Saving a kit puts it on Song Savant's drum card on the laptop, the same as today. SAUCE grooves and My Grooves sync
  too.
- **At home**, Groove Grabber sees the kits you saved away and builds them from your real samples: same picks, same
  tuning. The drum card points at the real kit, and your drum parts play on it as they are.

**Koolaid Man** (your idea: Sync to Song Savant)
- On the laptop, **Sync to Song Savant** brings in:
  - the song played with Song Savant's simple sounds
  - a drums-only track, so the drum moves land on the right hits
  - the section map, with a transition offered at every section change, already set the right way (into a chorus:
    UP; out of it: DOWN; verse to hook: SWITCH)
- Build your drops and transitions as usual. Their plan (which moves, where, with what settings) goes up to the cloud,
  tied to the song. No audio goes up.
- **At home:**
  1. Drag your Song Savant parts into Cubase at bar 1.
  2. Put Koolaid Man on the master, before your mastering plug-ins, with FOLLOW MY MIX on.
  3. Pick **Load my Song Savant drops**.
  4. Play the song once: it hears your real mix and rebuilds every transition with your real sounds.
  5. Play it once more: everything turns green.
- Transitions stick to **their section change**, not a bar number, so if you add a verse at home they move with it.
- Expect a quick listen-and-tweak pass at home. Moves sound different on real sounds. The structure is done.
- Your own impact and boom samples: on the laptop it uses its built-in ones (or yours, if they're on the SanDisk). At
  home, yours.

**Sample Snagger** (works fully away: it grabs from the internet)
- **SEND HOME** on a snag: it goes up to the cloud and waits in Sample Snagger's library on the PC.
- With the SanDisk plugged in, you can save snags straight onto the drive instead; nothing needs to travel.
- Once the home PC has a snag, the cloud copy can be cleared to save space.

**Key Compass** (already syncs)
- Its sync moves into the shared cloud, with the same kind of code.
- Its songs keep feeding Song Savant the way they do today.

### What you'll need to do (once)
1. Make one new GitHub repository for the cloud (I'd suggest the name **Grabber-Audio-Cloud**) and add the same two
   Cloudflare secrets Key Compass's sync uses. I'll walk you through it when we get there.
2. Turn the cloud on in one app on the home PC, then type the code on the laptop.
3. Optional: give the SanDisk the same drive letter on both computers.

### The order we'd build it
1. **The cloud itself**, plus the shared piece every app uses to talk to it, the "only what you have" rule and the
   SanDisk drive handling (everything else depends on these).
2. **Song Savant**: home list, away mode, songs in the cloud.
3. **Groove Grabber**: home list, kits picked away, stand-ins, real samples off the SanDisk, pack for the trip, real
   kits built at home.
4. **Koolaid Man**: Sync to Song Savant, drops in the cloud, Load my Song Savant drops.
5. **Sample Snagger**: SEND HOME.
6. **Key Compass**: moved into the shared cloud.

Each step is its own release, tested, with its manual updated, the way every version is done now.

---

## Part 2: for the apps' builders (technical)

### Shared rules
- Maker label stays "Grabber Audio". Apps keep their own manufacturer and plug-in codes.
- Offline first: every app keeps a local copy (its normal files) and syncs in the background when it opens, after a
  save, and every few minutes while open. The cloud is never required to work.
- Never log or upload anything the user didn't save. File names do go up (in the sound lists), into the user's own
  account only. Nothing from the user's computer goes into any repository.
- Each app's manual gets a "Working away from home" section.

### The server: `grabber-audio-cloud`
A Cloudflare Worker with a D1 database and an R2 bucket. It lives in its own repository (Grabber-Audio-Cloud), deployed
by GitHub Actions with `CLOUDFLARE_API_TOKEN` and `CLOUDFLARE_ACCOUNT_ID`. It grows out of Key Compass's
`cloud/` (same design, same tests: `local-server.mjs` with Node's SQLite standing in for D1, `smoke.mjs`).

- **Accounts:** a 20-character sync code (Key Compass's alphabet), sent as `Authorization: Bearer <code>`; the server
  keeps only its SHA-256. `/v1/create`, `/v1/join`, `/v1/forget` (deletes the account, its items and its R2 objects),
  `GET /v1/health`.
- **Items** (D1, Key Compass's `items` table plus an `app` column): `/v1/changes { since }` and
  `/v1/put { id, app, kind, baseRev, name, modified, device, deleted, data }`. `rev` per item with `conflict`
  answers (no lost edits); `seq` per account; deletes kept as tombstones. Data up to about 1.5 MB per item.
- **Blobs** (R2, new): `/v1/blob/put` (upload, the body's SHA-256 is its key, so the same file never uploads twice),
  `/v1/blob/get`, `/v1/blob/delete`. Keys are under the account id. A size cap per blob (100 MB) and per account
  (8 GB, under R2's free 10 GB), with a clear "cloud full" answer. Items refer to blobs by hash; a blob nothing refers
  to is removed after 30 days.
- **Big lists** (a sound library can be thousands of entries): gzip it into a blob, with a small item pointing at it
  (`{ blob, count, made }`).

**Kinds** (`app.kind`):

| Kind | What | Written by | Size |
|---|---|---|---|
| `device` | A computer: name, role (`home` / `away`), apps installed + versions, drives it knows, last seen | every app | small |
| `ss.library` | Song Savant's catalog of the home PC's instruments and presets (kinds, tags, favourites, hidden) | home base only | blob |
| `ss.song` | A saved song (the SAVE SONG format) | either | item |
| `gg.library` | Groove Grabber's measured sounds (the `SoundInfo` fields `KitGenerator` reads, plus user marks) and the FX catalog | home base only | blob |
| `gg.kit` | A saved kit: its `SlotState`s (sound ids, tuning, length, fit...), name, size, the Song FX bank | either | item |
| `gg.packed` | A packed kit's rendered pads | home base | blobs |
| `gg.groove` | A My Groove (`.gggroove`) and SAUCE edits | either | item |
| `km.drops` | Koolaid Man's plan for a Song Savant song (below) | either | item |
| `snag.sample` | A snag sent home: name, tempo, key, tags | away | item + blob |
| `kc.song`, `kc.favourites` | Key Compass (today's kinds) | either | item |

### Home base and away
- Each computer has a role, picked once when the cloud is turned on ("This is my home computer, with my sounds" /
  "This is my laptop"), changeable in settings. There is one home base per account.
- Only home base writes `ss.library` and `gg.library`, after each scan or refresh. Away computers read them and never
  scan to replace them.
- An away computer that also has some instruments installed marks those suggestions "on this computer too" (Song
  Savant's own scan of the laptop, used only for that mark and for previews).

### Only what you have
- Every app (standalone and plug-in) writes `%APPDATA%\Grabber Audio\Installed\<App>.json` on start:
  `{ app, version, standalone path, plug-in path, lastRun }`. Apps read the folder to decide what to offer. Song
  Savant's plug-in scan is a second source (it already finds VST3s).
- The `device` item carries the same list, so the laptop can say "built at home with Groove Grabber" without offering
  Groove Grabber features it doesn't have.
- No cloud UI until the cloud is turned on; no cross-app option unless that app is installed on this computer.

### Drives: the SanDisk rule
- Every stored sound location becomes `{ volumeId, relativePath }` for removable and external drives (Windows volume
  serial number + label; on macOS the volume UUID), and stays as a path for fixed folders inside the user's profile
  (`{ knownFolder: "Documents", relativePath }`).
- At run time each computer maps `volumeId` to its current mount (drive letter). A volume that isn't connected makes its
  sounds "not connected", never "missing": no rescans, no lost marks, no deleting cache entries.
- Applies at home too, so a drive letter that changes at home no longer breaks anything.
- Old caches move over on first run: each absolute path is split into its drive's id plus the rest.
- Away with the drive connected: Groove Grabber plays real files that match the home list by `{ volumeId,
  relativePath }`. New files on the drive are measured locally and kept in an "away additions" list, uploaded as part
  of the device item. The home PC's next scan finds them for real.

### Song Savant
- **Home:** after a scan or REFRESH LIBRARY, upload `ss.library`.
- **Away:** palettes come from `ss.library`; cards mark sounds "at home" (no preview) or "on this computer too".
- **Songs:** SAVE SONG also puts `ss.song`; OPEN lists local and cloud songs. Open a song made away, at home: every card
  resolves against the home catalog.
- **For Koolaid Man** (only when it's installed on this computer): writes into `Documents\Song Savant\For Koolaid Man\<song id>\`:
  - `song.wav`: the whole song from the sketch player, at the song's tempo, from bar 1
  - `drums.wav`: the drums alone
  - `map.json`: the song id, tempo, time signature, bars, the sections (name, start bar, bars, energy), and every
    kick / snare / hat / 808 hit (bar, beat, drum)
  - Built in 1.24.0 (`Source/core/ForKoolaidMan.*`). WAVs: stereo, 24-bit, 44.1 kHz, the song's length plus one
    second, both the same length and level (drums.wav is song.wav with every other part muted). map.json:
    `{ "format": 1, "app": "Song Savant", "songId", "name", "bpm", "key": "A Minor", "timeSignature": "4/4", "bars",
    "sections": [{ "name", "startBar" (from 1), "bars", "energy" (1-5), "drums": "off" | "light" | "groove" | "build" |
    "full" }], "hits": [{ "bar" (from 1), "beat" (1.0 to 4.999), "drum": "kick" | "snare" | "hat" | "808", "velocity" }] }`.
    A rim or clap counts as "snare"; an 808 bass part's notes count as "808". Written on every SAVE SONG and for every
    song the cloud brings down; renamed (the "name") and removed with the song.
- **Groove Grabber away:** SEND TO GROOVE GRABBER works the same; the saved kit arrives through `gg.kit` or the
  Kits folder, the same as at home.

### Groove Grabber
- **Home:** upload `gg.library` after each scan (the measured fields and the FX catalog; no audio).
- **Away:**
  - The library is `gg.library`. `KitGenerator`, `KitNames` and the Coach run on it unchanged.
  - Rendering a pad: the real file when its drive is connected; else a packed kit's pad; else a **stand-in**.
  - Stand-ins come from a synthesiser per category, built from `TestSounds` (which already makes every drum and FX
    kind), shaped by the sound's measured pitch, settled 808 pitch, ring time, brightness and length.
  - Kits made with stand-ins say so ("sketch kit: built from your home library") on MY KITS and in Kit Info.
- **Saved kits** go up as `gg.kit` and are written to `Documents\Groove Grabber\Kits` as today (Song Savant's drum card
  reads them), with a flag for "picked away".
- **At home:** a `gg.kit` picked away is built from the real files on the next run (same `SlotState`s, same tuning, same
  fit). A sound that's gone since gets the next-best pick, and the kit says which.
- **Pack for the trip:** MY KITS gets a TAKE ON TRIP toggle. Home base uploads those kits' rendered pads as `gg.packed`
  blobs; away computers download them once.
- My Grooves (`.gggroove`), SAUCE edits and the coach's ON PURPOSE marks sync as `gg.groove`. The backup rules stay:
  a cloud change never overwrites a groove without the usual backup copy first.

### Koolaid Man
- **Sync to Song Savant** (only when Song Savant is installed): pick a song from `For Koolaid Man`. It loads `song.wav`
  as AUDIO 1 and `drums.wav` as AUDIO 2, sets the tempo, and offers a transition at every section change from
  `map.json`:
  - into a chorus, hook or drop: UP
  - out of one: DOWN
  - same energy: SWITCH
  The drum moves use `map.json`'s hits directly, not detection.
- **Saving** puts `km.drops` for that song id: the transitions, each **anchored to its seam** (`{ from section name,
  to section name, occurrence }`) with the bar as a fallback, plus their moves, order, timeline lanes and settings
  (the preset format), and the song's tempo and length to check against.
- **At home:** **Load my Song Savant drops** (in the TRANSITIONS tab, only when the cloud or `For Koolaid Man` has
  any) lists the songs. It places each transition by its anchor (from Song Savant's current map of that song, so an
  added verse doesn't throw them off), asks for CAPTURE with FOLLOW MY MIX on, and says "play the song once to hear your
  real sounds, then once more". The sketch audio is a placeholder until FOLLOW MY MIX has taken in the real mix.
- Warn plainly when Cubase's tempo isn't the song's, or the song doesn't start at bar 1.
- Your own samples for Impact / Sub Boom follow the drive rule; missing ones fall back to built-ins.

### Sample Snagger
- **SEND HOME** on a snag (and on a chop or stem): uploads the audio blob (FLAC to save space) and a `snag.sample`
  item.
- The home PC's Sample Snagger downloads new ones into its library folder, under "Sent from the laptop", and marks them
  received. The away computer then offers to clear the cloud copy.
- With the SanDisk connected, a setting saves snags straight to a folder on it instead.

### Key Compass
- Point the apps at `grabber-audio-cloud` with `app = "kc"`. On first run with the new version, each device moves its
  songs across with the same code (the server accepts Key Compass's 20-character codes as they are).
- Keep `keycompass-sync` running read-only for a few months for older installs, then retire it.
- The Android app joins with the same code.

### Testing
- The server: the Key Compass approach (a local server on Node's SQLite plus an in-memory R2), with smoke tests for
  every endpoint, conflicts, the size caps, `forget` and blob cleanup.
- Each app: a fake cloud in its test runner (an in-process server). Tests cover:
  - home uploads its list; away reads it
  - a song or kit saved away opens at home
  - the drive mapped to another letter finds every sound
  - an app that isn't installed is never offered
  - working offline, and catching up after
  - conflicts ask, and lose nothing

### Decisions so far
- One cloud for all five apps, on the owner's Cloudflare, one sync code.
- The home PC is home base; the laptop suggests from its list.
- Sync options only for apps installed on that computer.
- Groove Grabber away: stand-ins by default, real samples from the SanDisk when it's connected, and TAKE ON TRIP for
  packed kits.
- Koolaid Man: Sync to Song Savant (sketch audio + drums + section map), drops anchored to section changes, rebuilt at
  home through FOLLOW MY MIX.
- Sounds are found by their drive, not the drive letter.
