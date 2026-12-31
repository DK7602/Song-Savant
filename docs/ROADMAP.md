# Song Savant: Roadmap and Decisions

This file records every decision made while planning Song Savant, so nothing is lost between work sessions.
**Read this first before working on the project.** When a decision changes, update this file in the same commit.

---

## What Song Savant is

A songwriting and sound coach. You describe the song you're making (genre, style, mood, energy, BPM, key, and
optionally a reference artist or song). Song Savant looks through **the instruments and presets you already own**
and suggests a complete sound palette, one sound per part (rhythm, bass, leads, pads, drums, and so on), with
alternatives for every part. Then it helps you build the song: starter MIDI parts, which parts play in each
section, and getting the sounds into your DAW.

Owner: DK7602. Sibling apps by the same owner: **Groove Grabber** (drum kits from your own samples,
https://github.com/DK7602/Groove-Grabber), **Key Compass** (songs with key, tempo, sections and chords) and
**Sample Snagger** (samples and stem splitting).

---

## Decisions

### 1. Same foundation as Groove Grabber: one codebase, app and plugin
- C++ with **JUCE 8**, built with CMake, the same as Groove Grabber.
- One codebase produces the **standalone app** and the **plugin** (VST3 on Windows/Mac/Linux, AU on Mac, LV2 on Linux).
- The standalone app is the main place to browse and build palettes early on. The plugin becomes really
  useful in **Phase 2** (it follows the DAW's tempo, can play the starter parts in sync, and saves the palette
  inside the DAW project).
- The UI is drawn with JUCE (like Groove Grabber), not a web view. Gold ornaments and the owl and logo are image files.
- GitHub Actions builds Windows, macOS and Linux on every push, runs the tests and makes installers.
- Windows is the main platform (the owner uses Windows and Cubase Artist 14). Mac comes along with the same code.

### 2. Works in every popular DAW
- **VST3** covers Cubase, Cakewalk (Sonar / by BandLab), FL Studio, Ableton Live, Studio One, Reaper, Bitwig.
- **AU** covers Logic Pro and GarageBand on Mac.
- **Pro Tools** needs AAX (an Avid developer account and PACE signing). Later, only if customers ask.
- **Dragging MIDI** into the DAW works everywhere.
- **Loading a sound** (confirmed by the Phase 0 drag tests, Cubase 14 Artist): dragging a `.vstpreset` file from
  outside Cubase into the project **does not work**, so Song Savant doesn't rely on it. The flow is: Song Savant
  shows the exact preset (name, instrument, library) with a **"copy name" button**, and you paste the name into
  Cubase's preset search. **Confirmed working:** in MediaBay (F5), select **All Media** at the top of the File
  Browser (MediaBay only searches the selected folder), paste the name, then drag the result into the project:
  Cubase creates the instrument track with the sound loaded. The instrument's own preset browser works too.
  **MediaBay only lists Steinberg presets**: Analog Lab sounds are found in Analog Lab's own search, Cymatics sounds
  in each plug-in's preset list, so Song Savant says where to paste for each source. The
  same idea works in every DAW. **MIDI drag works both ways**: Song Savant's MIDI clips drop into Cubase, and MIDI
  parts dragged from Cubase onto Song Savant arrive as `.mid` files (so Song Savant can read a song's chords and
  parts later).

### 3. Built-in music knowledge, not cloud AI, for version 1
- No internet needed, no per-use cost, no accounts or billing. This is the same approach as Groove Grabber, which
  already understands genres, styles, decades, artists and songs offline.
- Reuse Groove Grabber's genres, styles, decades and artist knowledge (it already knows Luke Combs,
  Morgan Wallen, Chris Stapleton, Elevation Worship, Maverick City, Hillsong and hundreds more). Song Savant adds
  **instrumentation**: for each style, which parts a song uses and what each part should sound like
  (instrument types plus character words such as warm, bright, wide, gritty).
- The genre and style list should be **the same in both apps**. Long term, the style and artist code is a
  shared module used by both.
- An **optional online AI mode** (free-typed requests, richer explanations) can come later (Phase 4).

### 4. Three levels of instrument support
No program can write a custom reader for every plugin, so:
1. **Full:** every preset is read with its tags. Steinberg first (`.vstpreset` files with MediaBay tags, factory
   content in `.vstsound` containers), then **Analog Lab Pro** (Arturia's preset database) if the Phase 0
   test shows it can be read. Other formats join this level over time (e.g. Vital's JSON presets, NI's NKS).
2. **Plugin-level:** Song Savant knows what a plugin is good at and suggests the plugin itself
   ("try Cymatics Plinko for Lead 2"), and you choose the preset in the plugin. This covers the long tail (the
   owner's Cymatics plugins and most plugins on the market). The list of known plugins grows over time.
3. **Unknown:** listed, and you can tag it yourself.

**What the first real scan (setup check 0.1.0, October 2026) proved:**
- **Steinberg: read MediaBay's own database**, not the `.vstsound` files. `%LOCALAPPDATA%\Steinberg\Steinberg MediaBay
  Server\mediabay3.db` (SQLite, read-only from a copy) has one row per file and preset (~44,500 on the owner's PC) in
  the table `media`, with `url` (`vstsound://<library GUID>/path` or a file path), `MediaType`, `FileName`,
  `PlugInName`, `MediaLibraryName` and the MediaBay tags as columns (`MusicalCategory`, `MusicalInstrument`,
  `MusicalStyle`, `MusicalSubStyle`, `MusicalCharacter`, `MusicalMoods`, `MusicalProperties`, `MediaRating`,
  `MediaComment`...); `volumes` maps libraries. That covers HALion, HALion Sonic, Retrologue, Padshop, Groove
  Agent and the free libraries.
- `.vstsound` containers ("Steinberg Resource File" header) hold readable preset names but no plain VST3 presets
  (except Cubase's own effect presets), so copying a factory instrument preset out of one needs more work.
  Loose `.vstpreset` files (the owner's own) read fine but carry no tags.
- **Arturia: fully readable.** `C:\ProgramData\Arturia\Presets\db.db3`: `Preset_Id` (~12,000 presets: name, type_v2,
  subtype_v2, instrument_key, sound_designer, comment, file_path, favorite...), `Instruments`, `Types_V2`,
  `Subtypes_V2`, `Characteristics` (+ `Characteristics_Types`: characteristics, genres, styles) linked through
  `Preset_Characteristics`, `Genres`, `SubGenres`. **Ignore `Purchasable_Packs*`**: those are presets for sale, not
  owned.
- **Cymatics:** presets are files (`C:\ProgramData\Cymatics\<plug-in>\Presets\...\*.cymatics`, Daydream `*.json`,
  Pandora `*.preset`): names and folders only, so plugin-level plus preset names.
- Plug-in types: newer VST3 plug-ins keep `moduleinfo.json` in `Contents/Resources/` (read since 0.2.0: 66 of the
  owner's 128). The rest (all the Steinberg instruments, Analog Lab V, FM8, SSD Sampler 5, MT-PowerDrumKit, older
  Cymatics) don't say. Cubase's own plug-in list (`VstPlugInfoV4.xml`) has names, bus counts and flags but **no
  categories**. So Phase 1 **asks each plug-in directly, the way DAWs do, in a separate helper process** (a
  crashing plug-in can't take Song Savant down), caches the answers, and adds built-in profiles for well-known
  plug-ins.
- MediaBay coverage (0.2.0): 12,783 presets, 11,466 with a category, 9,460 with character tags, 5,954 with a
  style (Pop, Electronica/Dance, Urban, Ambient, Rock, Classical, Jazz, Country...); moods are almost never set.
  Presets made for "HALion Sonic SE" (5,807) load in HALion Sonic. Also in MediaBay: Groove Agent kits
  (`GAInstrument`), MIDI loops, track presets, chord pads.
- Arturia: 12,166 presets in the database, of which 2,914 are flagged as Analog Lab factory presets.
  **Settled:** some presets show "buy" in the owner's Analog Lab, so Song Savant only suggests presets flagged
  `analoglab_factory = 1` plus the owner's own (presets in non-factory packs). The others stay visible in the
  browser, marked "not owned". (Later: a setting to say which extra Arturia instruments you own.)
- **Settled (0.6.1):** Arturia's database also keeps factory presets for instruments that Analog Lab Pro no longer
  has. The owner tried "75 Lead Soft" (Prophet V3): not in Analog Lab, and Analog Lab's instrument list has
  Prophet-5 and Prophet-VS but no Prophet. So presets for **retired instruments** (`retiredArturiaInstruments()`:
  Prophet V3 so far) are left out, including layered presets that use one (`Preset_Metadata` InstrumentPart1/2),
  and so are presets whose file is missing (only when most files can be found, so odd paths never empty the list).
  The Library shows how many were left out. The setup report now lists, per instrument, how many Analog Lab preset
  files are on disk or missing, the `ALVersionFirst` / `ALVersionLast` tags and the instruments inside layered
  presets, to find any other retired instruments.
- Privacy: the scan never lists or opens files or folders named like keys, passwords, licences or credentials,
  and replaces the user's home folder with `~` in every form (including `file://` links).

**The app never suggests a preset you don't own.** Suggestions always come from the scanned catalog.
Tags guessed from a preset's name or category are shown as guesses.

### 5. Drums and the sibling apps
- **Drums are a part in every palette.**
- **The drum card wants a full kit you play yourself** (settled November 2026, from the owner's 0.6.2 test: no
  Groove Agent kits came up for trap; HALion Sonic "Beats" loops such as "Backstreet Girls" and Analog Lab's
  "808 Kick" did, and a loop has no usable drum map in Cubase). `drumForm()`: Groove Agent and Drum Machine presets
  and "Drumset" kits score +4; ready-made loops ("Beats") and single drums (kick, snare...) -8, so they only show up
  further down the choices. Equal scores are now shuffled fairly (by song and seed) instead of alphabetically, and
  names like "Casette808" also count as "808".
- **The 808 goes with the drums** (the owner's way of working, settled November 2026). In trap and country rap the
  drum card says "808 in the kit", and the **Bass** card suggests a bass from Analog Lab or HALion that **sits above
  the 808** (plucked, synth or punchy basses; deep subs and 808-style basses count against it) so the two don't turn
  the low end to mud. Two deep subs always stay among the alternatives, with a note to play the same notes as the
  808 or use one instead of it. (`PartSpec::note`, `alsoOffer`, `alsoOfferNote`.) Phase 2's starter parts should
  write the 808 and bass lines on the same notes, and Groove Grabber's kit should get the song's key to tune the 808.
- **The Groove Grabber hand-off** *(built in 0.10.0 with Groove Grabber 1.0.12; the owner approved changing Groove
  Grabber for it)*. Selecting the drum card shows **SEND TO GROOVE GRABBER** next to COPY NAME (just "TO GROOVE
  GRABBER" when the window is narrow). It writes the song to `Documents/Song Savant/Songs/<name>.sssong` (JSON:
  `app` "Song Savant", `format` 1, `name`, `description`, `genre` and `style` ids (the shared ones), `era`, `key`
  0..23 and `bpm` (the ones the starter parts use, so the 808 matches them even when Song Savant picked the key),
  `sections` (the arrangement's names and bars), `drums`, `sent`). The name is the Key Compass song's, or the first
  words of the description. Groove Grabber offers a song sent in the last day under its description ("Song Savant
  sent ...": USE IT AND BUILD, with an X to hide it) and lists the newest eight in its IMPORT SONG menu (Groove
  Grabber 1.0.34 replaced its KEY COMPASS button with IMPORT SONG: bounces, MIDI files, Song Savant and Key Compass
  songs); using one sets the
  description, genre, style, era, key and tempo and builds four kits, tuned to the key. Groove Grabber doesn't use
  the sections yet (it builds kits, not songs).
- **Saved Groove Grabber kits are drum choices** (`Documents/Groove Grabber/Kits/<genre>/*.ggkit`): a kit, tagged
  with its genre, style and decade, its character from Groove Grabber's sliders (punchy, warm, dry, live,
  electronic...) and "808" when it has one. Your kit made for the song's style scores +4 more than another kit
  (+1, and +3 for the style), and one made for another genre -3. The Groove Grabber plug-in itself stays among the
  choices (to build new kits). How to load it: Groove Grabber's MY KITS, LOAD (it plays the kit itself), or EXPORT
  for Groove Agent. **A kit you save comes back by itself** *(0.10.1: the owner found the round trip too complicated,
  November 2026)*: the Song page looks at Groove Grabber's Kits folder every 3 seconds, reads new kits into the
  library without REFRESH LIBRARY, and puts the one built for this song (Groove Grabber keeps the song's description
  with the kit; or one saved after SEND TO GROOVE GRABBER) on the drum card of every palette, locked, so ARRANGE uses
  it. So the whole trip is: SEND TO GROOVE GRABBER, USE IT, SAVE KIT on the one you like.
  With a Groove Grabber kit (or the plug-in) on the drum card, the starter drum parts play its pads
  (General MIDI drums on 36..51, toms on 43/47/50, the 808 on 52, percussion on 53..55), and in styles built on the
  808 the kit's 808 plays with the kick. Code: `Source/core/GrooveGrabberLink.*`.
  Groove Agent kits, SSD Sampler 5, MT-PowerDrumKit and other drum instruments appear as alternatives.
- Song Savant reads **Key Compass** songs the same way Groove Grabber does
  (`%APPDATA%/KeyCompass/Songs/*.kcsong`, XML: `KeyCompassSong` > `SongMap` with `bpm`, `keyOverride` /
  `lastSetKey` and `Section` elements with `name` and `chords`). Key, tempo, sections and **chords** fill in
  automatically.
- All the apps share one idea of "the song". Integration is through files in known folders, the same way
  Groove Grabber already reads Key Compass.

### 6. Starter MIDI parts are in version 1
- **Version 1.0 includes starter MIDI parts.** Don't drop this feature: the owner explicitly asked for it to be kept.
- Parts in the song's key and tempo: chords, bass line, rhythm parts and a hook or melody idea. They follow
  the real chord progression when a Key Compass song is used. Drums come from Groove Grabber's grooves.
- Drag each part (or all of them) into the DAW as MIDI.
- Plus an **arrangement map**: which parts play in the intro, verse, chorus, bridge and so on.

### 7. Name and label
- Product name: **Song Savant**. Maker label: **Grabber Audio** (same as Groove Grabber, for now; the owner may
  rename both before selling). Plugin manufacturer code `Grbr` (same as Groove Grabber), plugin code `SgSv`.
- Changing the label text later is safe; **never change the manufacturer or plugin codes**, or DAWs will treat
  it as a different plugin and saved projects won't find it.
- The plan is to **sell it** one day: keep it polished, cross-platform and careful about third-party formats.

### 8. Design
- Mockups, logo and icons are in `docs/design/` (light and dark versions). These are compressed copies; the
  owner may supply full-size originals.
- Colors: deep navy and black, **gold**, royal blue and purple, with soft glows. Light theme: warm ivory and
  marble with the same accents.
- **The logo matches in both themes** (the owner, November 2026). The light theme keeps its own look (the filled-in
  owl; the title's deep navy letters with blue and purple shine and gold swirls) but at exactly the dark theme's size
  and place, and its title gets the dark title's underline with the little sound wave. `tools/make_light_logo.py` makes
  `Resources/owl-light.png` and `wordmark-light.png` on the dark pictures' canvases from the light artwork cut-outs
  (`docs/design/owl-light-cutout.png`, `wordmark-light-cutout.png`): the owls' gold outlines cover the same area, the
  titles' letters too (the light title 6% wider so it spans nearly the same width). Clicking the logo switches light /
  dark, like the owner's other apps.
- Changes agreed for the design:
  - Add a **drum** slot.
  - **Flexible parts**: the style decides which parts a song needs (worship leans on pads and ambient guitar
    swells, country on steel guitar or fiddle). You can add, remove and rename slots.
  - Add a **Key** field next to BPM.
  - The palette's **play button plays all the parts together** in a short loop (Phase 3).
  - The home screen's 8 feature tiles become a **sidebar**, not a ring around the big logo.
  - "Why it works" reasons must be specific ("fills the low end without clashing with your piano"), not filler.
  - The mockup's instrument list was invented by ChatGPT (it showed Vital and Kontakt, which the owner doesn't
    have). Show the real scanned instruments.
  - The icon needs a simplified version for 16 px.

---

## The owner's setup (October 2026)

Windows, **Cubase Artist 14** (also has Artist 12/13, Elements 12/13 licences).

- **Steinberg:** HALion 7, HALion Sonic, Groove Agent SE, Retrologue, Padshop, plus free HALion libraries:
  Alto Glockenspiel, Bouncy Vibrations, Colors Free, Guitar Harmonics Essential, LoFi Piano, Navia Harp Free,
  Taped Vibes, X-Stream.
- **Arturia:** Analog Lab **Pro** (shows as "Analog Lab V" in Cubase), version 5.12.6.
- **Cymatics:** DrumPod, Ocean Pluck, Quake, Galaxy, RWND, Daydream, GAMEOVER, Invader Lite, Monarch,
  Night Drive, Pandora, Paradigm Lite, Plinko, Ripple, Sketch, MIDI Printer.
- **Drums:** Groove Agent SE, Groove Grabber, SSD Sampler 5, MT-PowerDrumKit, Cymatics DrumPod.
- **Other:** Scaler Detector, VoxaVersa Singer, Sample Snagger, Native Instruments FM8 (seen as a standalone app;
  not in Cubase's instrument list).

---

## Phases

### Phase 0: Setup and reality check *(done)*
- [x] Project set up like Groove Grabber: JUCE app + plugin, tests, GitHub Actions, Windows installer.
- [x] This roadmap.
- [x] **Setup scanner**: a test build the owner runs on their PC. It reports:
  installed plugins; `.vstpreset` files and their tags; Steinberg `.vstsound` containers (can preset names and
  tags be read from them?); preset databases (Steinberg MediaBay, Arturia, others: tables, counts, sample
  rows); each instrument maker's folders (what file types their presets use); Key Compass songs, Groove
  Grabber kits and Sample Snagger.
- [x] **Drag test**: drag a real `.vstpreset` and a MIDI clip into Cubase and record whether it worked.
- [x] Windows installer builds on GitHub (download from the Actions run's *Artifacts*: `Song-Savant-Windows`).
- [x] Owner ran the scan (0.1.0) and sent the report: findings are under decision 4.
- [x] 0.2.0: plug-in types (moduleinfo in `Contents/Resources`, Cubase's plug-in list), a closer look at the
  MediaBay and Arturia databases, things dragged from Cubase onto Song Savant are noted, clearer drag directions.
- [x] Owner ran 0.2.0: MediaBay and Arturia fully readable; MIDI drag works both ways; preset files don't drop
  into Cubase (so "copy name" it is); Cubase's plug-in list has no categories.
- [x] 0.3.0: privacy fixes (user name in `file://` links; private-looking names skipped), Arturia ownership counts.
- [x] Settled which Arturia presets are playable, and confirmed the MediaBay search-and-drag flow. **Phase 0 done.**

### Phase 1: Sounds *(done)*
Built in steps, each one a build the owner can try:
- **1a Library:** the catalog (below) and a sound browser: search, filter by kind of sound and instrument,
  details, copy name, how to load it. *(Built in 0.4.0: owner to try it on the real libraries.)*
- **1b Music knowledge:** genres, styles, decades and reference artists (same list and IDs as Groove Grabber),
  plus which parts each style uses and what they should sound like. *(Done: `Source/core/Music.*` reads
  descriptions like "modern country like Morgan Wallen, warm, 120 BPM in A minor"; the styles and the 400+ artists
  and songs are copied from Groove Grabber by `tools/sync_from_groove_grabber.py` into `MusicData.inc` (re-run it
  when Groove Grabber's tables change); `Source/core/Parts.*` has each genre's band, style tweaks (country rap 808,
  Americana banjo, gospel organ, ambient worship pads...), decade words, and your words first.)*
- **1c Palettes:** the song form and palette suggestions (every part, drums included), alternatives, lock and
  regenerate, "why it works", save and recall. *(Built in 0.5.0: SONG tab. `Source/core/Palette.*` scores each
  owned sound per part: right kind (first choice 10, then -3 each), your words +4, the part's words +2.5/+1.5,
  avoided words -4, tagged with the genre +3, rating, your own presets +0.5, guessed kinds -1.5. Three palettes,
  each a different take; 6 alternatives per part; locked parts survive NEW PALETTES (a new seed).
  `Source/core/SongSession.*` saves the form, seed, locks and choices with the project and rebuilds them the same
  way. Owner to try it on the real library.)*
- **1d Polish:** plug-in scan in a helper process, light theme, the mockup's look throughout. *(In 0.6.0:
  light theme with a sun / moon switch in the header, remembered. **Plug-in suggestions:** instruments whose
  presets Song Savant can't read are suggested as the plug-in itself ("SSD Sampler 5: pick a kit in the plug-in"),
  from built-in profiles of well-known instruments (`Source/core/PluginProfiles.*`: what each is good for and
  describing words) or, for others, the kinds the plug-in declares (Instrument|Drum, Piano, Synth...). Plug-ins
  whose presets are already listed (HALion, Analog Lab, Cymatics with presets) aren't suggested twice, effects never
  are. A plug-in suggestion scores 3 points less than a preset that matches as well (a preset is more specific), and
  each part always offers up to two of them among its alternatives (so SSD Sampler 5 still shows up next to dozens of
  Groove Agent kits). COPY NAME copies the name the DAW lists the plug-in under. **Song Savant Scanner** (`Source/scanner/`):
  a small helper program, installed next to the app, that loads one plug-in the way a DAW does and says what it
  is. After reading the libraries, Song Savant runs it (in the background, one plug-in at a time, 20 seconds
  each, 5 minutes at most per run) on VST3 plug-ins that don't say what they are and that it doesn't know by
  name, and remembers each answer in `plugin-types.json` (in Song Savant's settings folder) until that plug-in is
  updated. A plug-in that crashes or hangs only takes the helper down. The plug-in version finds the helper through
  the installer's registry entry. Song page details now show the sound's tags as chips and "why it works" as a
  ticked list, like the mockup. If the library is read again, the palettes find their sounds in the new list.)*

- Library catalog from what Phase 0 proved: **MediaBay's database** (Steinberg), **Arturia's database**, Cymatics
  preset files (names and folders), the owner's own `.vstpreset` files. Cached; rebuilt when those change.
- Plug-in scan in a helper process (instrument or effect, maker, categories), cached, plus built-in profiles
  for well-known plug-ins (plugin-level suggestions). *(Done in 0.6.0, see 1d.)*
- Song form: genre, style, mood, energy, BPM, **key**, reference artist or song; or pick a Key Compass song.
- Palettes (several per song) with every part **including drums**. Flexible slots; lock or regenerate any
  part; alternatives for each slot; "why it works".
- Preset browser with filters, favourites.
- Send to DAW: **copy preset name** (paste into Cubase's preset search), show where it is (instrument, library),
  drag MIDI.
- Save and recall palettes.
- Light and dark themes.

### Phase 2: Coach, then **version 1.0** *(1.0.0 released November 2026)*
- **Style knowledge** (`Resources/StyleGuide.json`, `Source/core/StyleGuide.*`): for each of the 10 genres and the
  40 styles, what it is, tempo and feel, keys, typical sounds and instruments, drums, bass, harmony (with chord
  progressions written as Roman numerals), arrangement, mix and tips, plus the rules the starter parts follow (drum
  groove, swing, how the bass, chords and hook play). A style adds to or replaces its genre's entries. Shared by the
  starter parts and the Masterclass page.
- **Starter MIDI parts** *(built in 0.8.0; the owner confirmed they drag into Cubase and work, November 2026)*: for the palette on the Song page, 8-bar parts in the song's key
  and tempo: drums (from the style's groove; General MIDI notes, or a Song Savant drum map with the same name as
  the drum sound), bass (808 that follows the kick, root-fifth, 8ths, offbeat, walking...), chords (pads, strums,
  stabs, neo-soul voicings...), and a hook idea. The chords come from the Key Compass song when one is picked,
  otherwise from the style's progressions. Drag one part, or all of them (one track each), into Cubase. NEW IDEA
  makes another take. *(0.8.0: each card with a part has a MIDI tag on its picture to drag; ALL PARTS next to the
  palette tabs drags them all, one track each, and shows the chords and tempo; NEW IDEA takes the next progression
  and varies the drums and hook. A guitar card strums or picks and a piano doesn't strum (`chordStyleFor`). The
  drums use the drum card's Song Savant drum map when one has the same name. `Tests` render every style's parts;
  `SS_DUMP_PARTS=<folder>` writes them all out to listen to.)*
- **MASTERCLASS page** *(built in 0.8.0; the owner asked for a learning page, November 2026; the name pairs with
  Song Savant: the savant gives the masterclass)*: follows the genre and style on the Song page, or pick another one to learn. Shows
  the style's sound, the instruments and sounds it uses (and the best ones in your own library), drums, bass, chords
  in your key, arrangement, mix tips, and artists to listen to. *(0.8.0: a tab between SONG and LIBRARY; genre and
  style pickers, BACK TO MY SONG, USE FOR MY SONG; cards in two columns: At a glance, The sounds it uses, In your
  library (the best pick per part), Drums with the groove drawn as a grid, Bass, Chords (each progression in your
  key), Arrangement, Mix, Tips, Listen to. The header's tabs size to their names and the logo shrinks to fit.)*
- **Map a drum kit** *(built in 0.7.0, the owner's idea; owner to try it)*. Kits such as Analog Lab's "Beat Box"
  have no drum map in Cubase: the GM Map is wrong and "create drum map from instrument" is greyed out. The owner
  saves the kit as a preset from the plug-in window in Cubase (that file holds the plug-in's whole state, so it
  works for Analog Lab too) and drops it on the **DRUM MAPS** page. Song Savant finds the plug-in (by the preset's
  class ID in the plug-in's own info, then by name), runs **Song Savant Scanner --map**, which opens the plug-in in
  its own process, loads the preset, plays every key from C0 to C6 offline and listens to each hit
  (`Source/core/KitMap.*`: how low, bright, noisy and long it is, and how many bursts), names it (Kick, 808, Snare,
  Clap, Closed/Open Hat, Cymbal, Low/Mid/High Tom, Perc) and saves a **Cubase drum map** (`.drm`) in
  Documents/Song Savant/Drum Maps. The owner loads it once in Cubase (MIDI > Drum Map Setup > Load). A preset that
  plays one sound across the keys is spotted ("no drum map needed"). The tests map a tiny test kit plug-in
  (`Tests/TestKit`, tests only) end to end. To check on the owner's PC: that the helper can open Analog Lab and
  HALion with a saved preset, that the names are right, and that Cubase loads the `.drm`.
  - **Confirmed on the owner's PC (0.7.0):** the helper opens Analog Lab with a saved preset and plays it, and
    **Cubase loads Song Savant's `.drm` in Drum Map Setup** (the file layout is right).
  - **0.7.1, from the owner's first try** (Analog Lab "Beat Box": it mapped; C0-B2 right, 19 kicks, 11 snares and
    6 toms; C3-C6 wrong, nearly all called Snare, though they're a mix of toms, kicks and percussion played higher
    up). Higher-pitched sounds cross zero often, which the old "noisy" test took for a snare. Now each hit is also
    checked for **how clearly it has a pitch** (how well it matches itself one period later, 40 Hz-1 kHz): only
    noisy sounds can be snares, claps or hats; a tom also needs a low body (energy below ~400 Hz), so a cowbell is
    Perc. **Rename by hand:** click a pad to pick another name (Kick, Rim, Shaker, Cowbell...), type one, or leave the
    key out; typed names are kept and the drum map is saved again straight away.
  - **0.7.2, from the owner's second try:** still wrong at C3-F4 (toms called Perc and Snare) and C6 (perc called
    Snare). Beat Box is laid out in **zones**: kicks C0-F#1, snares G1-F2, toms F#2-F4, perc F#4-C6, each zone one
    recording stretched over several keys, higher on each key (how the old samplers Analog Lab copies work). Played
    two octaves up, a tom is short and bright. Now the helper checks each key against the key below (slowed down by
    a semitone, are they the same wave? `pitchedCopyMatch`), keys that match form a zone, and the whole zone is called
    what its **lowest third** sounds like (`groupPitchedZones`). "One sound across the keyboard" now means one
    recording over most of the keys. Also: shift-click a second pad to rename a whole range; step 4 on the page gives
    the load steps for the DAW in use (Cubase/Nuendo: MIDI > Drum Map Setup..., Remove the old map, Load..., set the
    track's Drum Map in the Inspector; other DAWs: Cubase maps only for now); and "<kit> - what Song Savant heard.txt"
    is saved next to each map (per key: the zone match, pitch, noise, decay...), for the owner to send back if
    names are still wrong.
  - **0.7.3, from the owner's video:** shift-click didn't work, because a click opens the rename menu and closing
    the menu also forgot the first pad. Now the first pad is remembered (`RangePicker`), and you can **drag across
    pads** to pick a run of them. The zone fix helped (C3-F3 now toms, C6 now Perc) but F#3-F4 were still called
    Snare.
  - **0.7.4, tuned on the owner's "what Song Savant heard" file** (Beat Box, 73 keys): the zones were found exactly
    (each key matches the one below at 1.00, and the match drops at every zone boundary). F#3-F4 is a second set of
    toms with a breathy, noisy hit and no clear pitch, while the real snares (G1-F2) are short (about 0.15 s). A
    noisy sound that isn't very noisy or bright (under 2,200 crossings a second, little above 5 kHz), is low (60-400
    Hz) and rings for 0.2 s or more is now a Tom. Replaying the owner's numbers gives C0-F#1 Kick, G1-F2 Snare,
    F#2-F4 Tom, F#4-C6 Perc, which is what the owner hears. (The owner's file isn't kept in the repo; the test uses
    round numbers like it.)
  - **Settled:** with drum maps fixed, Analog Lab and HALion kits may be suggested as freely as Groove Agent kits
    (the owner, November 2026): any drum preset that isn't a loop or a single drum counts as a kit (+4), and their
    "How to load it" points to the DRUM MAPS page.
  - Next: use these maps for the starter drum parts.
- **Starter MIDI parts** (chords, bass, rhythm parts, hook idea) in key and tempo; follow Key Compass chords.
  Drag to DAW.
- **Arrangement map** *(built in 0.9.0; the owner asked for it next, November 2026)*. The **ARRANGE** tab (after
  SONG): sections across (intro, verse, pre-chorus, chorus, bridge, drop...), the palette's parts down, a box for each
  part in each section. Each genre has its usual song shape in the style knowledge (bars, who plays: drums light /
  groove / build / full, bass, chords, pad, hook; "all" brings in the extras; which progression: the main one, the
  verse's, the bridge's). Shapes: the full song, a short one (the second verse goes, shorter intro and outro), or the
  picked Key Compass song's own sections and chords. Click a box to switch a part on or off (the drums step through
  light, groove, build, full); click a section's name to change its length, copy, move or remove it; RESET MAP
  (called START OVER until 1.0.1, which read like a play button) goes back to the shape. **WHOLE SONG** drags it all into Cubase: a track per part, each section's starter parts in
  place, a marker per section. The song keeps its map (`Source/core/Arrangement.*`, `Source/ui/ArrangePage.*`).
  The header's SETUP CHECK became a small icon next to the light/dark switch (it's a one-off tool now), to make
  room.
- **Groove Grabber hand-off** for drums *(built in 0.10.0, with Groove Grabber 1.0.12; see decision 5)*.
- **The manual** *(0.10.2; the owner asked for one, November 2026)*: `Resources/Manual.md`, read inside the app and the
  plug-in like Groove Grabber's (the **?** button left of the light/dark switch, or **F1**): contents on the left, a
  search box that highlights every match, Esc or CLOSE to leave (`Source/ui/HelpPanel.*`, adapted from Groove Grabber's
  viewer). Plain language, one chapter per page plus drums and the 808, Groove Grabber, Key Compass, the plug-in, where
  files live, troubleshooting and a quick reference card. **Update it in the same commit whenever behaviour changes.**
- **Hearing the parts, and Song Savant inside the DAW** *(1.0.0; the owner asked for it with the 1.0 release)*:
  **PLAY** on the Song page (the starter parts, looped: what ALL PARTS drags; PLAY ALL and a play button per card since
  1.0.1) and **PLAY SONG** on the Arrange page (a full transport since 1.0.1; the
  whole song, with a gold playhead on the map: what WHOLE SONG drags) play the parts with simple built-in **sketch
  sounds** (`Source/core/SketchPlayer.*`: synthesised drums on the General MIDI notes, a bass, keys / a guitar strum /
  an organ / strings by the card's kind of sound, a pad and a lead; never louder than full scale). They're for hearing
  the idea, not the real sounds. In a DAW the plug-in **follows the DAW**: the song's tempo is the project's (unless
  the BPM box says otherwise; the Song page says when the style usually sits elsewhere), and PLAY plays along with the
  DAW's play button and position (the loop along the timeline; the whole song from bar 1), stops when the DAW stops,
  and plays on its own when the DAW is stopped. The song was already saved with the project.
  - **Not in 1.0: sending a part out as MIDI** to a real instrument in the DAW. A JUCE plug-in has one MIDI output,
    and Cubase can't pick one channel out of it without the Input Transformer, so all the parts would land on one
    instrument. Revisit with real-sound previews (Phase 3).
- **Version 1.0.0** *(November 2026)*: a welcome screen the first time it opens (three steps, LET'S GO, OPEN THE
  MANUAL; `Source/ui/WelcomePanel.*`, shown once: the `welcomeSeen` setting), the manual, and a GitHub Release
  (push the tag `v1.0.0`: the workflow builds the installers and publishes them). **Still for the owner before
  selling:** a code-signing certificate (so Windows stops saying "Windows protected your PC") and the installer
  tool's commercial licence (Inno Setup prints "Non-commercial use only"); see Things to remember.
- **Transport and one part on its own** *(1.0.1; the owner asked for both, November 2026)*:
  - **ARRANGE** has a DAW-style transport instead of PLAY SONG: to the start, rewind, play / stop (gold), pause, fast
    forward, to the end (`TransportButton` in `Source/ui/Widgets.*`). The playhead stays on the map when stopped (it's
    where PLAY starts). STOP goes back to where you started playing or last moved the playhead (like Cubase's "return
    to start position on stop"); PAUSE stays put; the song's end goes back like STOP. Rewind and fast forward step by a
    bar (rewind first goes to the start of the bar it's in, unless it's just past the line) and repeat while held. A
    **bar ruler** above the section names: click or drag to move the playhead (to the nearest bar line). A readout
    shows the bar, the section and the time. A long song in a small window scrolls to follow the playhead.
  - Inside a DAW that's playing, the DAW decides where the song is (a plug-in can't move the DAW's playhead), so the
    moving buttons and the ruler rest until it stops, and the readout says so.
  - Starting part-way through, the sketch picks up notes already held there (a pad's chord, a long bass note), and so
    does a part coming back in.
  - **SONG**: PLAY became **PLAY ALL**, and every card with a starter part has a round **play button** (bottom right of
    its picture) that plays just that part. While one part plays, clicking another card switches to that card's part,
    in time; PLAY ALL and a card's button switch between all and one without starting over. The cards being heard
    show a small moving level meter. (`SketchPlayer::setSolo`, `SongSavantProcessor::setSketchSolo`, and the `song...`
    transport calls.)
  - START OVER on ARRANGE became **RESET MAP**: the owner read it as a transport button.
- **The piano roll: your own parts** *(1.1.0; the owner asked for an FL Studio-style MIDI editor with full control,
  November 2026: "simple but great", melodic parts first, separate sections, sketch sounds are fine for now)*.
  - **Patterns per section name.** A part plays one pattern per section name ("Chorus": every chorus), unless a section
    is made different (MAKE ONE DIFFERENT: its own pattern, "Chorus 3", starting as a copy; `ArrangementSection::patterns`).
    Only edited patterns are stored (`PatternBook` in `SongSession::patterns`, saved with the song); the rest stay
    Song Savant's suggestion, made fresh, so NEW IDEA still changes them and never touches yours. Keyed by the card's
    role and the pattern name, so a new palette or a new arrangement keeps them where the names match.
  - **Notes in beats**, with the song's key they were written in (`Source/core/Patterns.*`): a new key moves them
    (the nearest way, and the 3rd, 6th and 7th between major and minor); the tempo can change freely.
  - **Section length** (the roll's LENGTH, or ARRANGE's Length menu) is the sections'; a pattern has its own length.
    A longer section repeats the pattern (made part of it the moment you edit); a shorter one stops early and the
    notes after the end are kept.
  - **The card on SONG stands for the part's first chorus** (`mainSection`, else the first section it plays in): its MIDI
    tag, play button, PLAY ALL and ALL PARTS use your pattern there when you made one (YOUR PART on the card).
  - **Editing** (`Source/core/PatternEdit.*`, no drawing, all tested): click adds a note at the snap before the mouse,
    as long as the last one made; drag moves (the whole selection), the right end stretches, right-click (or ERASE)
    deletes; Ctrl / SELECT draws a selection box; velocity lane; Ctrl+C / X / V (into the bar under the mouse) / D / A,
    Delete, arrows (a semitone, Shift an octave), Ctrl+Z / Y (200 steps); snap from a bar to 1/32 and triplets.
    The clipboard is the processor's, so notes copy between sections and parts.
  - **The screen** (`Source/ui/PianoRollPage.*`): PART and SECTION rows, LENGTH, MAKE ONE DIFFERENT, START FROM (the
    suggestion, an empty grid, another section, another part's notes here), the drag tag (that part of that section as
    MIDI), DONE; the tools, snap, zoom, ghost notes (the other melodic parts, faint), play the section looped
    (`SketchMode::section`, `sketchOfSection`) alone or with the band; the keyboard (key notes brighter, each bar's chord
    gold, the chords along the top), velocity lane, scroll bars. Notes sound as you place them (`SketchPlayer::preview`,
    a lock-free queue). Every change is stored with the song straight away: no save button.
  - **Light in a DAW:** the grid's rows and lines are drawn once into a picture and only again when the view changes;
    the playhead repaints a thin strip; ghost notes are worked out once per part / section, not per repaint; no threads.
  - **ARRANGE:** double-click a box opens it (the first click's on / off is put back); drag a box out for that part in
    that section, a part's name for the whole part (with markers); a pencil marks your patterns, a star a section's own.
  - 1.1.1 (the owner's first try): with several notes selected, dragging a velocity stem moves them all by the same
    amount from where each was (it used to set them all to one value); in DRAW a double-click on a note deletes it.
  - **1.2.0: the building tools**, a panel on the right of the piano roll (`PatternEditor` does the work, all tested;
    each is one undo step, on the selected notes or all of them):
    - **Chord stamp** (`stampChord`): STAMP CHORDS on, then each click places the chord picked, its root at or just
      below the click, as long as the last note. THIS BAR (the song's chord in the clicked bar), the section's own
      chords as chips, MORE (the key's chords with their numerals, and sus2 / sus4 / maj7 / 7 / m7); TRIAD, 7TH (the
      7th in the key) or SPREAD (root, fifth, the third up an octave).
    - **Strum** (down or up, about 20 or 45 ms a note, so the same at any tempo), **arpeggiate** (up, down, up and
      back down; 8ths, 16ths, 8th triplets; for notes that start together), **quantize** (to the snap, all the way or
      halfway), **humanize** (a little or more; timing in ms, velocity +-6 or 12), **legato**, **chop** (beats, 8ths,
      16ths, 8th triplets), **flip** (back to front; upside down, kept in the key), **in key +/-** (the song's scale).
    - **A new idea for this part**: the part's suggestion with another seed, over what's there (undo brings it back).
  - **1.3.0: drums in the piano roll, and patterns dropped in** *(the owner asked for drums next, and to drag drum
    patterns between Groove Grabber and Song Savant both ways, November 2026)*.
    - **A row per drum**, not a keyboard (`Source/core/DrumLanes.*`): Crash, Ride, Open Hat, Closed Hat, Pedal Hat,
      High / Mid / Low Tom, Clap, Snare, Rim, Kick, 808, Shaker, Perc, top to bottom. Drum patterns are kept by drum,
      on General MIDI notes with the 808 on 35 (`Pattern::drums`, never moved by a key change), and turned into the
      drum card's own notes only when played or written (`drumsFromLanes`: a Groove Grabber kit's pads, the 808 on 52;
      a mapped kit's drum map; or General MIDI, where the 808 falls back to the kick). So a pattern survives a change
      of kit. Moving a hit up or down goes a row at a time (`PatternEditor::setRows` / `shifted`). New hits are 16ths.
    - The drum tools: QUANTIZE, HUMANIZE, CHOP (with 16th and 32nd rolls) and FLIP (back to front); no chord stamp,
      strum, arpeggio, legato, in-key or ghost notes. A new idea writes another beat in the style.
    - **Dropping a MIDI pattern in** (`readMidiFile`, `PatternEditor::pasteOver`, one undo step): on the roll (from the
      bar it lands on, replacing the bars it covers), on an ARRANGE box (that part in that section, from bar 1) or on a
      SONG card (the part's first chorus, from bar 1). Notes are moved to start from their first bar. Drums are read
      by drum: the file's "drums:" text, the drum card's own map, then Groove Grabber's pads or General MIDI
      (`laneForNote`), so a file from either app lands right. Hits it can't place are left out.
    - **Every drum MIDI file says its layout**: a text event "drums: <the kit's drum map>" (the card's MIDI tag, ALL
      PARTS, ARRANGE's boxes and parts, WHOLE SONG, the roll's drag tag). Groove Grabber 1.0.21 writes "drums: Groove
      Grabber's pads" and reads both; dropping a pattern on its SAUCE page makes it one of MY GROOVES (up to four
      bars, on 16ths).
    - Still to come for drums: hearing the real kit (Phase 3), and a step-grid view.
- **Changing the song's sections on ARRANGE** *(1.4.0; the owner asked to drag sections to change their order and to add
  and delete them from a right-click menu, November 2026)*.
  - **Drag a section's name** left or right: a gold line shows the gap it lands in (`ArrangementGrid::gapAt`), and it
    moves there with its parts and patterns (`moveSectionTo`). A click without a drag still opens its menu.
  - **Right-click anywhere in a section** (or click its name) for its menu: **Add a section before / after** (one more
    of a section the song has: a copy of the first, so it plays the same patterns; or a new kind, from the style's own
    names first, then the usual ones the style doesn't name, so a trap song is offered a Hook, never a Chorus:
    `sectionNamesInSong`, `newSectionNames`, `addSection`: a new kind gets the style's length, progression and parts for
    that kind of section), Length, Copy, Move left / right, **Delete this section**. Right-click after the last section
    adds one at the end.
  - **UNDO / REDO** on ARRANGE (buttons by the transport, Ctrl+Z / Ctrl+Y): every change to the map is a step (moves,
    adds, deletes, boxes, lengths, RESET MAP; 200 steps). The steps belong to the map: a new style, shape or palette
    (a new arrangement signature) forgets them. A double-click on a box takes the first click's step back instead of
    clicking the box round again.
  - 1.4.1 (the owner asked for adding and removing bars from the right-click menu): **Add bars** / **Remove bars**
    (1, 2, 4 or 8, at the end of the section; `ArrangePage::changeBars`), shown with the length they make. A section
    is one length for all its parts (the arrangement has no per-part lengths), so the menu says so: every part goes
    with it. Length lists the section's own length too when it's an odd one.
- **A blank song, your own chords, and sounds that aren't there** *(1.5.0; the owner asked for "an option to build my own
  arrangement / chords / notes using the recommended sounds", and said Analog Lab V no longer has "Smoker", November 2026)*.
  - **BLANK SONG** (SONG page, next to PLAY ALL; or "A blank song" in ARRANGE's shape box): `SongShape::blank`. The map
    starts with one empty 8-bar Verse, every part off. Nothing is suggested in a blank song: an unedited pattern is an
    empty grid (`patternAt`, `sectionNotes`), new kinds of section start empty (`addSection`), START FROM's suggestion
    becomes your pattern. Its signature is just "blank", so a new style, description or palette leaves it alone.
  - **A blank song keeps its own map and notes**: going into one puts the other song's arrangement and patterns aside
    (`SongSession::setSongShape`, `arrangementAside`, `patternsAside`, saved with the song), coming out brings them back.
  - **+ ADD SECTION** after the last section on ARRANGE (any song).
  - **Your own chords** (any song): click a bar's chord along the top of the piano roll: the key's chords with their
    numerals, Richer (7ths; 9ths and more since 1.23.0), Any chord (12 roots x 29 kinds since 1.23.0), Type a chord, Song Savant's chord
    here, All of Song Savant's chords. Stored per section (`ArrangementSection::chords` + `ownChords`) and set in every
    section of that name (`setSectionChord`, `clearSectionChords`, `styleChords`). Suggested parts follow them (they
    read `sectionChords`); your own notes don't move.
  - **Sounds that aren't in your library**: NOT IN MY LIBRARY? on the SONG page's details (asks first) and NOT IN MY
    LIBRARY / SUGGEST IT AGAIN on the LIBRARY page. `Source/core/HiddenSounds.*`: one sound key per line in
    <app data>/Hidden sounds.txt; makePalettes skips them; `SongSession::forgetSound` takes one out of the palettes
    (the next choice takes its place, unlocked). Analog Lab's "Smoker" is left out for everyone
    (`retiredArturiaPresets`, counted as left out like the Prophet V3 presets).
- **Maximise in the app** *(1.5.1; the owner asked for a full-screen button by minimise and close, November 2026)*:
  JUCE's standalone window asks for minimise and close only, so the editor adds maximise when it finds itself in a
  `DocumentWindow` (`SongSavantEditor::parentHierarchyChanged`; in a DAW there's none, the window is the host's). The
  title bar's double-click maximises too. The size limit went up to 3840 x 2400 so a maximised window fills big screens.
- **FAVORITES** *(1.6.0; the owner asked for favorites, "so I can save sounds/arrangements and use/edit later", a tab between
  MASTERCLASS and LIBRARY, November 2026)*. Small files only: nothing runs in the background.
  - **Favorite sounds** (`favorites::` in `Source/core/Favorites.*`): the heart on a SONG card and on a LIBRARY sound (and
    its FAVORITE button). Kept in Documents/Song Savant/Favorite sounds.xml with the sound's name, instrument, library and
    kind (so the list reads right without the library), read again when the file changes (app and plug-in). **They
    don't steer the palettes** (the owner's choice): they wait in the list until you pick one. USE IT puts one on a card
    of the palette, locked (`SongSession::putSound`; the cards it fits first); COPY NAME; how to load it; REMOVE.
  - **Saved songs** (`mysongs::`): SAVE SONG (SONG page, under FIND MY SOUNDS), Ctrl+S anywhere, SAVE THIS SONG / SAVE
    CHANGES and SAVE AS NEW on FAVORITES. One file per song in Documents/Song Savant/My Songs (`<name>.songsavant`: a
    `SongSavantSong` with name, style, key, tempo, size, blank, saved, around the session's own `Song` XML, so
    everything comes back: palettes with locks and choices, the arrangement, your patterns and chords, the blank
    song). `SongSession::savedAs` remembers which one it is (saved with the project too). OPEN (asks first when the
    song you have isn't saved), RENAME, DELETE (twice); a copy goes to My Songs/Backups before saving over or deleting
    (newest 200 kept), and BACKUPS brings one back as its own song. Opening clears ARRANGE's undo steps.
  - The header's note line ("Saved ...", "Opened ...") replaces the version for a few seconds. With six tabs, the tabs
    get a little tighter on a narrow window so the logo keeps its room.
  - 1.6.1 (the owner: the logo should be as big as before, "Favs" to make room, and less space above and below the
    header): the tab says **FAVS** (the page is still about your favorites), and the header is 106 px tall (was 124)
    with the logo's height unchanged, so the pages get the room back. Also from the owner: the window opens at
    1440 x 920, the same as Groove Grabber (was 1240 x 820); the instrument under each card's sound is as big and bold
    as the sound's name (same gold); HOW TO LOAD IT keeps its buttons at the bottom of the panel with the steps above
    them (smaller type, then cut at the last line that fits; the "Copied ..." note sits just above the buttons), so a
    small window no longer runs the text under the buttons; and the palette bar shrinks to fit (NEW PALETTES and BLANK
    SONG overlapped on a narrow window).
- **Drum maps from the drum card; kits that name their pads first** *(1.7.0; the owner found Groove Grabber kits already
  show their pad names in Cubase through Groove Agent, asked what DRUM MAPS is for, and chose to take it out of the header
  and rank Groove Agent and Groove Grabber kits higher, November 2026)*.
  - The header has no DRUM MAPS tab. **MAKE A DRUM MAP** shows under WHY IT WORKS on the drum card (and on the LIBRARY
    page) only for a kit Cubase can't name: a drum kit (or a drum plug-in) that isn't Groove Agent or Groove Grabber
    (`namesItsPads`). With a map already made it says DRUM MAP MADE: SEE IT. It opens the drum map page for that kit
    (`DrumMapsPage::setKit`: the title, the why and the steps name the kit and its instrument); BACK returns.
  - The steps are rewritten plainly: why (note numbers vs names, once per kit, about a minute), load and pick the kit,
    Save Preset..., drop it here (where Cubase keeps presets), check the names; step 4 loads it in Cubase.
  - Palettes: a drum kit that names its own pads scores +3 more (`scoreSound`; WHY IT WORKS says "Cubase shows its pad
    names"), so Groove Agent and Groove Grabber kits come first; the others stay among the choices.
- **Bigger words in a bigger window** *(1.8.0, with Groove Grabber 1.0.25; the owner asked that a full-screen window
  make the words bigger, "the text needs to expand and shrink appropriately as the window is resized", November 2026)*.
  - **The whole window zooms**: up to the size it opens at (1440 x 920) nothing changes; past it everything is drawn
    bigger, the words, buttons and cards together (`ss::ui::zoomFor`: the smaller of width / 1440 and height / 820,
    1 to 4). `SongSavantEditor::resized` lays the pages out at the window's size divided by the zoom (never under
    1440 x 820, a size the pages already fit) and scales them up with a transform, so nothing has to be laid out twice
    and nothing can overflow. A maximised window on a 1920 x 1080 screen draws about 23% bigger. Menus open at the
    same zoom (they're given the component they belong to), and the piano roll's grid picture is made at the screen's
    pixel size so it stays sharp. Groove Grabber does the same (its editor's `content`).
  - **The SONG cards fill a tall card**: the card's words, tags (EDIT, MIDI, YOUR PART), heart, lock, play button and
    arrows grow with the card's height, up to 1.35 times, instead of leaving empty space under the sound's name.
- **Groove Grabber's bigger kits** *(1.8.1; Groove Grabber 1.0.26 added KIT SIZE 17 / 23 / 32, November 2026)*. Its pads
  now go up to 68: 58 Kick 2, 59 808 2, 60 Closed Hat 2, 61 Open Hat 2, 62 FX 3, 63 Clap 2, 64 Rim 2, 65 Crash 2,
  66 Ride 2, 67 Perc 4, 68 FX 4; 40, 41, 45 and 48 are Snare 2 and the second floor, mid and high toms. A file tagged
  "drums: Groove Grabber's pads" reads them onto those drums' rows (`laneForNote`); a file that doesn't say keeps the
  usual layout above 57 (General MIDI's ride 2 and hand percussion). Song Savant still writes a Groove Grabber kit's
  part on the 17-sound kit's pads, which every kit size has. 1.10.1: Groove Grabber 1.0.31's Song FX bank (69-76, in
  every kit) reads onto the perc row with its other FX (General MIDI's 69 / 70 stay shakers); the owner OK'd the
  Groove Grabber session's change (its branch claude/gg-song-fx-notes), made here without its empty switch.
- **COACH MY SONG** *(1.9.0; the owner asked for "Coach my Song" in Masterclass: "on songs that I edit, change, or build from
  blank, Song Savant analyzes and gives specific feedback and coaching based on genre, style, layout, era", and chose
  **tips only, no score**, and **FIX IT with undo**, November 2026)*.
  - MASTERCLASS has two tabs under its title: THE LESSON and COACH MY SONG. The coach (`Source/core/Coach.*`, no UI;
    `Source/ui/CoachView.*`) works on songs you made your own (`coach::isYours`: a blank song, your own notes or chords,
    or a map that isn't the one Song Savant made); an untouched song has nothing to coach.
  - Rules only, offline, from the StyleGuide: the tempo against the style's ranges (half and double time fit; FIX IT to
    the nearest usual tempo, never a half-time range's; inside a DAW it says to change the DAW's tempo instead); major or
    minor when the style leans one way and you picked the key (no fix: a mode change would move your notes); when the
    chorus arrives (45 s for pop, trap, hip-hop, EDM and R&B, 60 s for the rest, 15 s more for the 90s and before, and
    never earlier than the style's own song shape gets there, plus a little: 1.9.2, hip-hop's 16-bar first verse is normal;
    FIX IT shortens the intro to 4 bars or the first verse to 8); a long intro against the style's; no chorus; a
    bridge, pre-chorus or outro the style has (once there are two choruses); a long song; a chorus that doesn't lift
    above the verse; every section the same; the last chorus no bigger than the first; your chords from outside the key
    (only the odd roots: a tritone away, and in minor the major 3rd and 6th, so borrowed chords pass); a chorus on the
    verse's chords; your melody wider than 19 semitones or with many notes outside the key; your bass rarely on the
    root on the one; your snare or clap not on the style's backbeat; straight hats where the style swings (55% or more).
  - WHAT'S WORKING lists what fits. TRY THIS shows five tips at a time, the most useful first. SHOW ME opens ARRANGE with
    the section framed in gold (`ArrangePage::showSection`) or the part in the piano roll. FIX IT (`coach::applyFix`)
    changes only the tempo, the map or your notes; the coach's UNDO restores a `coach::Snapshot` (form, map, your
    patterns), and only while nothing else changed the song since (`sameSong`), so it never throws away later work.
    ARRANGE's own undo steps are forgotten after a fix. I MEANT THAT keeps the tip's id in `SongSession::coachDismissed`
    (saved with the song); BRING BACK clears it.
  - Later: decade write-ups for each genre (Groove Grabber's SAUCE has them) for real era coaching, deeper note checks,
    and comparing with an artist named in the description.
  - 1.9.1: the line beside the tabs ("Following your song...") shows whole, or a short version ("Following your song"),
    or nothing: a smaller window had cut it to "..." against the genre box (the owner's screenshot).
- **A MIDI keyboard** *(1.10.0; the owner asked "to be able to use a midi keyboard for building my own arrangements, and
  ... when i am in songs and press a key the highlighted card should play the generic sound", chose **both** RECORD and
  STEP INPUT, and asked for "a metronome button: when engaged it clicks, when unengaged it doesn't", November 2026)*.
  - The processor reads incoming MIDI (it used to throw it away): notes play the sketch sound of the highlighted card on
    SONG (`SongPage::updateKeyboard`) or the piano roll's part (`setKeyboardPart`), held while the key is down
    (`SketchPlayer::liveNoteOn/Off`, velocity, the sustain pedal, all-notes-off); PLAY / STOP don't cut a held key. The
    drum card maps keys to its drums: its own map's notes, Groove Grabber's pads, or General MIDI (`keyboardDrum`).
  - Every note also goes to the message thread (`nextKeyEvent`, a lock-free FIFO) with the beat the sketch was at, to
    the sample. The MIDI light in the header glows with each note; in the app a click opens Options > Audio/MIDI
    Settings. Song Savant doesn't open MIDI inputs by itself: on Windows a keyboard is usually one program's at a time,
    and it mustn't take it from Cubase.
  - RECORD (the piano roll's red dot): the section loops (`playSection`), after a bar of clicks when METRONOME is on;
    notes go in where they were played (a touch early for beat 1 counts as beat 1; held over the end: to the end), one
    take = one UNDO (`PatternEditor::beginTake / addTakeNote / endTake`; an empty take leaves nothing). It adds; START
    FROM > An empty grid records over nothing. STEP INPUT: the keys held together go in at a blue cursor when the last
    is let go, as long as the snap (`addStep`), then the cursor moves on; arrows / Home / a click move it.
  - METRONOME (the piano roll and ARRANGE, one switch, remembered): a click on every beat while it plays (higher on
    beat 1; `SketchPlayer::metronome`), and RECORD's count-in (`play (from, countIn)`: the position runs below 0).
- **Building your own map, and your notes following your chords** *(1.11.0; the owner asked for "a blank map
  button", to "type in the exact amount of bars" for a section, and that changing a chord along the piano roll's top
  should change the notes too, November 2026)*:
  - **BLANK MAP** on ARRANGE (next to RESET MAP) is the blank song (1.5.0) from where you build the map: one empty
    section, nothing playing, nothing suggested. The song you had stays in the shape box; in a blank song the button
    empties the map again (one UNDO step). Kept as the existing blank song rather than a second kind of empty map.
  - **Type the number of bars...** in a section's menu: a small box opens under the section (`BarsPrompt`), 1 to 64,
    Enter or a click away keeps it, Esc doesn't; one UNDO step (`setSectionBars`).
  - **A chord picked in the piano roll moves your own notes in that bar** (before, they stayed as written):
    `followChord` maps each note of the old chord to the same note of the new one (root, 3rd or sus, 5th, 6th, 7th,
    9th, 11th), the nearest such note to where it was; where the new chord has no such note, the nearest note it has;
    notes not in the old chord move as far as the root did (-6..+5) and stay in the key. It applies to the open part
    (`PatternEditor::followChords`, one UNDO; the chord itself isn't part of UNDO, so the old chord moves the notes
    back) and to your other parts' patterns in the sections sharing those chords (`SongSession::followChords`; a
    shorter pattern that repeats is written out first). Not the drums; Song Savant's own parts followed already.
- **Chords on any beat, and the chord going in** *(1.12.0; the owner: following "works partially, didn't work on G, F
  or C" (those bars had no notes of that part: nothing to move), "I need to be able to click each beat within a
  timeline and add a chord / note", with a choice of chord or note in the menu that "should default to what is already
  in the section, or chord if the section is blank", November 2026)*:
  - The strip takes a click on every beat. A section keeps mid-bar chords in `ArrangementSection::beatChords` (beat
    -> chord, to its bar's end; "BeatChord" in the song file; every section of that name, like a bar's chord);
    `setBeatChord`, `chordsByBeat`. Song Savant's suggested parts keep to the bars' chords (not changed).
  - Picking a chord: your notes follow it beat by beat (`followChords` with a 1-beat span), and when nothing of the
    open part starts on that beat, `placeChord` puts it in: the part's last notes (within two bars) moved to the new
    chord, else the voicing (TRIAD / 7TH / SPREAD) at or below the part's middle; as long as the chord, to the next
    note or the bar's end; what still sounds there stops. Follow and put in are one UNDO step (`replaceAll`).
  - Put in a chord / Put in one note: the menu's first items (picking one reopens the menu); the default is
    `playsChords` (half or more of the part's onsets are two or more notes; empty counts as chords), kept per part
    until another opens.
- **The chord that goes in is the chord** *(1.12.1; the owner: "it's still not placing the right chords": a G bar
  got C E G and an Am bar kept A C D, because copying the part's last voicing carried its notes outside the chord
  along)*: notes played together are made into the new chord by `voiceAs` (each to the nearest chord note, then the
  root, 3rd, 7th and 5th, as many as there are notes, all there: a doubled or extra note moves to a missing one), in
  `placeChord` (three or more notes before it; fewer: the chord stamp's voicing) and `followChord` (a group of two
  or more different notes; a single line keeps the old way: role for role, notes in between with the root, in key).
  Picking a chord where notes already start makes them its own (`fitToChord`), so picking a bar's chord again tidies it.
- **The chord goes in where you're looking** *(1.12.2; the owner: "I clicked F and it put A3 and F4 ... some in 3 and
  some in 4 ... it should place the chord / note in the octave in view")*: picking a chord on the strip no longer
  reshapes what's there. The notes starting on that beat make way (their length and velocity kept) and the chord goes
  in whole (`voiced`: TRIAD / 7TH / SPREAD; one note: the root), centred in the keys the grid shows
  (`chordInRange` with `Grid::visiblePitches`; `putChord`). Notes elsewhere in the bar still follow a changed chord.
- **The piano roll's playhead, pasted chords named, every key named** *(1.13.0; the owner: picked chords should "default
  to the previous used octave"; "I need a playhead to move so I can copy / paste in specific areas and start / stop
  from specific areas, but the playhead only appears while playing"; "I copy / pasted chords and they pasted right but
  the chord on the timeline did not update"; "display every note")*:
  - A picked chord goes in at `rootNear`: the same root where you put it before (latest before, else first after),
    else the root nearest the lowest note of the chord before it; only notes in view count, else the view's middle.
  - The ruler is taller (46): a 16-pixel row on top (bar numbers, the playhead's marker) and the chord row under it.
    Clicking or dragging the top row sets the page's `cue` (snapped); stopped, the grid shows the playhead there.
    PLAY and RECORD start from it (`playSection (countIn, from)`); moving it while playing plays from there.
  - Ctrl+V pastes at the playhead (`PatternEditor::pasteAt`: the clip's first note on it) and moves the playhead to
    the paste's end (it used to go to the bar under the mouse). Pasted groups of three or more different notes on a
    beat rename the strip there (`chordFromNotes`: exact pitch classes, the bass as the root first, then the
    plainest name; `setBeatChord`, without moving any notes).
  - Every key on the keyboard has its name (C's and the key note bold).
- **Typed chords, 9ths and START OVER** *(1.23.0; the owner: "I need to be able to type in a chord and it accurately
  display. I would also like 9ths ... a modern R&B progression Fm9, Bb13, EbMaj9, Cm9 ... an option to remove the chords
  in a section so if I want to start over I can quickly reset the chords")*:
  - One table of chord kinds (`StarterParts.cpp` `chordKinds`: 41, from triads, 5 and sus to 6/9, m7b5, dim7, 7b9, 7#9,
    7#11, 11, m11, 13, m13, maj13), read by `findKind` the ways charts write them (maj / Maj / M / triangle, m / min / mi
    / -, ø, °, parentheses, aliases like 7+5, 9sus). `chordFromName` stays lenient (an unknown kind is the plain major
    or minor chord, so old songs open); `chordFromTyped` refuses one; `chordsFromTyped` reads a progression (spaces,
    commas, bar lines, dashes). 9ths, 11ths and 13ths are an octave up in `intervals`. Slash chords keep their name
    ("G/B": `Chord::bass`, `lowest()`; the bass line plays it and `pitchClasses` includes it). The 11th keeps its 3rd.
  - The piano roll's chord menu: **Type a chord (or a few)...** (`TypeChordsPanel` in Widgets: the box, REPEAT THEM TO
    THE END, PUT IN, CANCEL; a word it can't read is named in red and the box stays), Richer split into 7ths and "9ths,
    11ths and 13ths" that stay in the key, Any chord grouped (Triads, 6ths and 7ths, 9ths, 11ths and 13ths).
    `pickChordsAt` puts several in as one step.
  - `voiced`: a chord with more than a 7th (any interval besides the root, 3rd, 5th, b7, 7) plays all its notes in
    TRIAD and 7TH (the 5th dropped from an 11th or 13th); SPREAD puts the root and 5th low and the rest up an octave.
    Song Savant's own parts (`voice`) drop the plain 5th first, then the 9th under an 11th or 13th.
  - `chordFromNotes` knows the richer kinds, but only when every note played is one of theirs (a chord of 5 or more
    notes may leave out its 5th when its root is the lowest note: Bb D Ab C G is Bb13), after the old ones so old names stay; the closest-chord guess
    for a chord with stray notes still uses only the plain kinds (a C with a stray F is C, not Cadd11).
  - START OVER at the bottom of the menu: "Clear the chords I picked" (what "All of Song Savant's chords" was) and
    "Clear them and this part's notes" (`clearChordsAndNotes`, UNDO brings the notes back).
- **Highlighted boxes copy when dropped on the map** *(1.27.1; the owner's video: the highlighted Keys box dragged onto
  the Pad box got a "no entry" sign, "it should block me from dropping it in here [the drum piano roll] and erasing
  everything, but in the arrange I've got to be able to drag and drop it to make it copy and paste")*: 1.26.1 made the map
  refuse Song Savant's own drags except a plain box (`grid.boxOut`), so a highlighted box (which drags every highlighted
  box out, `writePicked`) couldn't drop back. Now `onDragPicked (section, part)` sets `boxOut` too and remembers the
  highlighted boxes (`pickedOut`) and the one held; dropped on a box, `copyBoxesTo` copies each, keeping its place from
  the held box, which lands where you let go (one step for UNDO, all patterns read before any is stored). Empty boxes
  copy nothing (and switch nothing off); boxes past the map's edge, or drums onto another part, are left out and the note
  says how many. So the whole Keys part goes onto the Pad: Highlight all its sections, drag one onto the Pad box below.
  The drum piano roll still refuses every Song Savant drag. `ArrangePage::onDragOutForTests` lets the tests run the drag.
- **Chords between beats, typed as note lengths** *(1.27.0; the owner: "please add quarter and half bars too (.25) (.5)
  when i type", then "what if i just typed C (1/8), G (1/4) and we add the option to do by note length")*: in TYPE A
  CHORD, a bracket after a chord can be a note length (`typedLength`: 1/16, 1/8, 1/4, 1/2, 1/1, 3/8, dotted "1/4.", the
  words 8th / quarter / half / whole / 16th / dotted quarter) or beats with a point (.5, 1.5); whole numbers stay beats,
  as before. `TypedChord::steps` is in 16ths (`stepsPerBeat` 4); anything shorter than a 16th or not a whole number of
  16ths (a triplet) is refused, in red, with what to type. A chord between beats lives in
  `ArrangementSection::stepChords` (16th from the section's start -> chord, beside `beatChords`; "StepChord" in the
  song file, which older versions pass over), set with `setStepChord` (on a beat it's `setBeatChord`), read with
  `chordsByStep` (`chordsByBeat` is the chord at each beat's start, so the coach, Groove Grabber's key and the rest
  see it from the next beat). Saving, clearing, copying, a section's new length, `hasOwnChords` and the coach's
  `sameSong` know them; Song Savant's suggested parts split and follow at them; the piano roll's strip draws them
  where they start, typed and picked chords go in on 16ths (`pickChordsAtSteps`) and your notes follow per 16th
  (`stepsHere`, span 1/4). Also: STAMP CHORDS' THIS BAR stamps the chord under the click (it took the bar's first
  chord, so a bar's second chord never came), and the chord chips list the chords that change mid-bar.
- **Song Savant's own drags never drop back in** *(1.26.1; Groove Grabber 1.0.46 took a Kick drag let go over its own
  window back in as a new pattern and the owner thought the other drums were gone: Groove Grabber 1.0.47 fixed it and
  its session passed the warning on)*: Song Savant's drop targets take MIDI too, and on the drum piano roll a drop pastes
  over the bars it covers, so a Kick let go there would have left only the kick in them (UNDO aside). Every drag out
  (the drag tags, a drum's name, ARRANGE's boxes, part names and highlighted boxes, a card's MIDI tag) goes through
  `ui::dragFileOut`, which remembers the file (`dragout::starting`, `ended` in JUCE's completion callback; a drag that
  never ends is forgotten after 10 minutes). The piano roll, ARRANGE's map and the SONG cards ignore that file while it's
  dragged and for 5 seconds after (`dragout::isOurs`, `othersOnly`): some systems end the drag before the drop lands.
  Other MIDI files drop as before. ARRANGE's box-onto-box copy still works (`ArrangementGrid::boxOut` lets that one box
  back in); a box let go on a part's name now does nothing (it used to paste the box over the part's pattern).
- **Each drum on its own DAW track** *(1.26.0; the owner asked for Song Savant's drums to work like Groove Grabber
  1.0.46's SAUCE grid: each drum part on its own Cubase track and mixer channel, the kick and 808 apart, the snare and
  clap apart, the hats alone)*: in the drum piano roll, press a drum's name and drag it (6 px) for a MIDI file of just its
  hits (`PianoRollPage::writeDrums`: the same file the drag tag writes, the same notes, tempo and "drums:" text, only those
  lanes kept; named "Drums - Hook - Kick 142 BPM.mid", "... - Snare + Clap ...", "... - 5 drums ..." past three:
  `drumsLabel`). Shift-click (Ctrl, Cmd on a Mac) lights names up (`Grid::lit`, drawn with the drums' colour) and a lit
  name drags every lit drum, top to bottom; an unlit one drags only itself; a plain click only plays. Lit names stay
  through edits and go when their row does. The names drag what the drag tag drags: this pattern, or the sections ticked
  in its menu, each in its place from bar 1 (`arrangePartSections` and `sectionNotes` take `onlyLanes`; Song Savant's
  suggested drums are kept by drum with `onlyDrums`). ARRANGE: the Drums name's right-click has "Each drum on its own DAW
  track...", which opens the drum roll with the drag tag on every section the drums play in (`dragEverySection`). The
  drag tag still drags every drum.
- **Ctrl-drag copies small selections too** *(1.25.1; the owner: "the ctrl or alt drag and copy worked on the whole
  section but i cant get it to work on smaller sections")*: a press on a note picked move or stretch by where it landed
  (each end's zone is up to 40% of the note), so a short note almost always stretched; and a Ctrl press in a gap (between
  a chord's notes) started a new box. Now with Ctrl or Alt held a press on any note copies (never stretches), and so does
  a press anywhere inside the highlighted notes' area (`Grid::selectedAround`: first start to last end, top row to
  bottom row), with either button. Outside that area Ctrl + drag still draws a box.
- **No Pedal Hat row for a Groove Grabber kit** *(1.25.1; the owner: "it all looks right but the pedal hat listed in
  ss")*: Groove Grabber's pad 44 is its closed hat played softer in the exported files, not a kit sound, and its SAUCE
  page doesn't list it, so `grooveGrabberDrums` leaves it out of the rows. A pattern with a hit there still gets the row
  (`drumRowsFor` adds the lanes a pattern uses).
- **The drum rows are your kit's; copy by dragging; the grid scrolls; Key and BPM at once** *(1.25.0; the owner: "the
  drum roll in arrange on ss doesnt match the drum kit from gg that was transferred to ss", "if i right click + hold
  ctrl and drag across timeline the highlighted notes/chords should paste to where i drag", "when i highlight or
  sidescroll in piano roll it should auto scroll if i go past the timeline window", and Groove Grabber got A minor at
  82 BPM for a song typed in Eb)*:
  - Drum rows: `drumRowsFor (kit, used)` gives the drum piano roll's rows. A Groove Grabber kit lists its own slots in
    its order with its names (`grooveGrabberDrums (pads)`, the kit file's slots with a "path", kept in `Sound::pads`);
    any other kit the usual 15, plus any lane a pattern uses that they don't show. Each row shows its key the way
    Cubase names it ("C1 (36)", `drumRowKey`). Groove Grabber's second sounds have their own lanes now (stored on
    100-125: kick2, 8082, snare2, ..., perc3, perc4, fx1-4, songfx1-8, each with a `base` drum): before 1.25.0 they
    landed on the first sound's row (and the Song FX on Perc). They drag out on their own pads; on a kit without them
    they play on the base drum (`drumsFromLanes`), and the sketch plays them as the base drum.
  - Ctrl or Alt + drag (either button) copies the selected notes (`PatternEditor::setDragCopy`, switchable while
    dragging; let go where it started: no copy). Copied chords rename the strip like a paste (`nameChordsFrom`).
  - Dragging a box, notes, a note's end, the playhead or the loop's ends past the grid's edge scrolls it
    (`Grid::autoScroll`, `beginDragAutoRepeat (40)` so it keeps going while held still); a box is anchored in beats
    and rows, so it keeps what scrolled out of sight.
  - Key and BPM on the SONG page take effect at once (`SongPage::applyKeyAndTempo`), with the sounds kept; before,
    only FIND MY SOUNDS read them, and it deals new palettes. A key change (here or through FIND) leaves your notes
    under chords you typed or picked where they are (`SongSession::keyChanged`: their names never move, so neither
    do the notes); everything else moves with the key as before.
  - With no key given, Groove Grabber gets the key of your own chords (`keyOfChords`: the key whose notes they use,
    its home chord, its V; `ownChordsKey`, `keyForGrooveGrabber`), spelled as you typed them. The send message says
    when the key or tempo is Song Savant's pick, and PUT IN (typed chords) says when they're in another key.
- **The key and tempo show in Groove Grabber's words** *(1.24.5; the owner: "it doesnt send the key, bpm, and when i
  click use it it doesnt appear in song savant")*: they were sent all along (Groove Grabber's KEY and BPM boxes), but its
  YOUR SONG box showed only the words. `wordsForGrooveGrabber` sends the description with the tempo and key the parts
  are in ("..., 142 BPM in F minor") when the words don't say them, so they show there; `newKitForSong` matches a kit
  saved with either wording. The message after sending names the key and tempo and the two clicks (USE IT AND BUILD,
  then SAVE KIT): only a saved kit comes back.
- **A few chords in a bar, typed** *(1.24.4; the owner: "the last bar was supposed to be Cm9 (1 beat), Dm7b5 (1 beat),
  Bb7 (2 beats) to make a full bar")*: `chordsWithBeats` reads beats in brackets after a chord ("(1)", "(2 beats)";
  written onto a chord only 1..4, so C7(9) stays a chord) and bar lines (chords sharing a bar split its 4 beats: 2+2,
  1+1+2, 1 each; "/" holds the chord before a beat). A chord with no beats lasts to the end of its bar, as before.
  `putTypedChords` places each from where the last ends (a chord held over a bar line starts the next bar too), says
  the beats in its message, and clears mid-bar chords it covers.
- **Typed chords stay as typed** *(1.24.3; the owner's video: an A minor chorus with Fm9 Bb13 Ebmaj9 Cm9 typed in showed
  D#maj9 and an extra D#maj7 halfway through bar 7, "it didnt place the last chord in the right order")*: chords the
  strip reads from your parts' notes (`nameChordsFromParts`, pasted chords) take the song's own spelling of that root
  (`spelledLike`: the chord they replace, then the section's), and notes that are all the chord's own
  (`notesOfChord`) don't make a new chord halfway through its bar. Typing chords clears any chord left halfway through
  the bars they go in. In a minor key the b5 is flat (Eb in A minor) except a diminished chord there (D#dim). The
  strip menu's "ii°" / "vii°" were read as Latin-1 (shown "iiÂ°", and played Bm): now UTF-8, so Bdim.
- **Keys and chords keep your spelling** *(1.24.2; the owner: "when i type a flat in song savant it displays as a #, is
  there any reason it shouldnt display as i type or choose?")*: a key was only a number (0..23), so "in Db" showed C#
  Major. Now `KeySpelling` (usual / sharps / flats) goes with it: `parseKey` reports how it was written, the SONG page's
  Key box lists a black note's key under both names, and the form, saved songs, My Songs and Koolaid Man's file keep
  it. The usual names are the common ones (Db and F# Major; C#, Eb and G# Minor). Chords follow the key's spelling
  (`keyUsesFlats (key, spelling)`), and a chord from outside the key gets the name musicians write there
  (`noteNameInKey`: b2 b3 b6 b7 flat and #4 sharp in major; b2 flat and the raised notes sharp in minor), so Bb in C
  major, not A#. The piano roll's keyboard keeps Cubase's sharps (C#3).
- **The cloud panel says what happened** *(1.24.1; the owner: "none of my saved stuff is showing up on laptop and i hit
  sync now and its been syncing for quite a few minutes with no results")*: SYNC NOW's "Syncing..." stayed for good;
  now it ends in "Synced just now" (with the songs line) or the problem in plain words (`problemText`: unknown code,
  busy, an unexpected answer...), and the status line shows a problem instead of "Syncing for the first time..." for
  ever. A "Songs: N in the cloud, M in My Songs" line. `Link::start` runs `keepInStep` straight away, so songs saved
  before the cloud was on go up without waiting for a save.
- **Working away from home: the Grabber Audio Cloud, step 2** *(1.24.0; the owner: "build a complete song on vacation
  and drag n drop my parts when I get home"; the plan: `docs/CLOUD-PLAN.md`, the checklist: `docs/CLOUD-PROGRESS.md`)*:
  - The shared module (`grabber_cloud`, from the Grabber-Audio-Cloud repository; a copy in `ThirdParty/grabber_cloud`,
    changed there first). The server is the owner's own Cloudflare Worker; nothing happens until it's turned on.
  - `ss::cloud::Link` (`Source/core/CloudLink.*`, one per program): the home computer puts its sound list up
    (`ss.library`, names only, after every library read); the laptop's catalog is the home list (`awayCatalog`), its
    own sounds marked as there and the rest `atHome` ("(at home)" on cards, AT HOME in LIBRARY). Saved songs are
    `ss.song` items with a song id kept in the file ("songId"): SAVE, rename and delete go across; a newer copy, a
    rename and a delete from the other computer always back up first; a song changed on both is a clash the CLOUD
    panel asks about (KEEP THIS COMPUTER'S / KEEP THE OTHER ONE / KEEP BOTH, the one not kept goes to BACKUPS).
  - The CLOUD panel (`Source/ui/CloudPanel.*`, the cloud button left of ?; a red dot when a clash waits): TURN IT ON
    (home) or I HAVE A CODE (laptop), SHOW MY CODE, SYNC NOW, MAKE THIS MY LAPTOP / HOME COMPUTER, TURN OFF HERE.
  - Added folders are saved by their drive (`ga::toPortable`), so the SanDisk is found as E: or D:; one that isn't
    plugged in is kept (`extraFoldersNotHere`).
  - Only what you have: `ga::markInstalled` when Song Savant starts; **For Koolaid Man** (`Source/core/ForKoolaidMan.*`)
    only when Koolaid Man is installed: every SAVE SONG (and a song the cloud brings) writes For Koolaid Man/<song id>/
    song.wav and drums.wav (the sketch player, from bar 1, 24-bit) and map.json (tempo, key, sections with start bar,
    bars and energy 1-5, every kick / snare / hat / 808 hit by bar and beat), in the background (`koolaid::Sender`).
- **The parts' names stay put** *(1.22.1; the owner: "freeze this part column so I can still see as I scroll")*: the
  map's names, M / S and + ADD PART are drawn over the scrolled map at the view's left (`ArrangementGrid::stickX`,
  `paintOverChildren` -> `drawLabels`, an opaque column with a soft edge); their hit areas follow it, and boxes
  under it can't be clicked. The view tells the map to redraw as it scrolls (`ArrangePage::ScrollView`).
- **Deleting parts** *(1.22.0; the owner: "I need to be able to delete parts too, I added a part then changed my mind")*:
  a part's name's right-click is a menu now (Highlight all its sections, Delete this part, Bring back...); + ADD PART
  has Delete a part and Bring back a part you deleted. `SongSession::deletePart`: an added part goes (`removePart`);
  one of the style's goes into `deletedParts` (saved as "deletedParts"), left out of every palette by
  `PaletteOptions::dropRoles` (`paletteOptions` builds every palette's options: added and deleted parts), its boxes
  and M / S cleared, the map re-signed (`keepArrangement`); never the last part. `bringBackPart` puts its slots back
  in their place among the style's parts; your patterns for it were never removed.
- **A box dropped on a box copies it** *(1.21.0; the owner: "drag and drop one part's section to another part's section
  in the arrange page and it copy / pastes")*: a box's drag is the same file drag as into the DAW; the page remembers
  the file it dragged out (`lastDragFile`, `lastDragCell`), and when that file comes back on another box (the grid's
  `filesDropped`) it's `copyBox` instead of opening the piano roll: `patternAt` of the source stored as the target's
  pattern (`storePattern`, the box switched on; drums only to drums). UNDO's steps are `MapStep`s now (the map, and
  the patterns when a step changed them), so a copy is one UNDO. A note under the transport says what happened.
- **+ ADD PART** *(1.20.0; the owner: "add a part option that matches the add a section look ... add a lead or bass or
  separate drums, then on the song page it populates that card with the sound options for that part")*: a dashed
  box over the parts' names (`ArrangementGrid::addPartArea`, `onAddPart`) with the kinds (`addablePartKinds`) and
  "Take away a part you added". `SongSession::addedParts` (role + kind, saved as "AddedPart"); `addedPartSpec` makes
  its PartSpec (the kinds of sound for that kind, the style's own part's words when it has one); `PaletteOptions::
  extraParts` puts them in every palette `makePalettes` makes (find, NEW PALETTES, restore), and `addPart` gives
  the palettes already there a slot each (`onlyExtraParts`). `keepArrangement` re-signs the map (and the one put
  aside) for the new parts so it isn't remade: the new part plays nowhere until you switch its boxes on.
- **Dragging what you choose, every section a tab, Cubase's note names** *(1.19.0; the owner: on ARRANGE "use the right
  mouse button to highlight all sections for a part ... all highlighted sections transport to the DAW"; in the piano
  roll "right click the drag and drop ... check which sections to drag"; "all sections of the part need to show up
  in the piano roll: I have 2 verses and 2 choruses but only one of each show"; and the bass "in the 1 and 2 octave"
  that "dropped into Cubase in the 0 and 1 octave")*:
  - ARRANGE: the right button highlights boxes (`ArrangementGrid::picked`: a click toggles, a right-drag paints the
    same way, a part's name: all its sections, `pickPart`); a section's menu is now its name's right-click. Dragging a
    highlighted box drags them all (`writePicked`: a track per part, `arrangePartSections`: each section at its place,
    the rest silent, the markers). Esc and any change to the sections' order clear them.
  - The piano roll: the drag tag's right-click (`DragChip::onRightClick`) ticks sections (`dragSections`, kept while
    the part stays open; Just this one / Every section it plays in); the tag then drags those (`writeChosen`).
  - The SECTION row has a tab for every section (VERSE 1, VERSE 2...), each opening that section; same-named ones
    share their notes as before (the tooltip says so). Many tabs shrink to fit.
  - The notes were always dragged at their pitch; the piano roll named them one octave higher than Cubase (60 was
    C4). Its keyboard and notes now use Cubase's names (60 = C3), like DRUM MAPS. A test checks the dragged notes are
    the shown ones.
  - NATURALIZE (the owner: "a naturalize velocity feature ... under the velocity title"): a small button the grid
    draws under VELOCITY; `PatternEditor::naturalize`: around the notes' average, the bar's first beat +14, the
    other beats +6, the 8ths between -3, the rest -9, then +-8 at random (25..127), each click another take, one UNDO.
- **GHOSTS: light up one part** *(1.18.0; the owner: "if I right click GHOSTS it pops up a menu to highlight a part ...
  those ghost notes have a glow ... to narrow down a part for building a bassline")*: `PillButton::onRightClick`
  (a right-click does that instead of clicking); the menu: every part alike, one part to light up (from the other
  melodic parts; "nothing here" when it has no notes in the section), hide / show. The page's `ghostFocus` (kept
  while the page is open): that part's ghosts drawn last with a glow, a brighter edge and their note names; the
  others fainter. The title line says which part is lit. 1.18.1 (the owner: "make it so I can select multiple parts"):
  `ghostFocus` is a list; each menu item ticks or unticks a part (`toggleGhostFocus`) and the menu opens again.
  1.18.2 (the owner: "make the yellow more visible when contrasted with the purple ... pads and sample parts are the
  same color, can we make each part a different color"): your notes are drawn brighter (velocity shades less) with a
  dark edge, and the lit ghosts' glow is softer; `ui::partColours` gives each part of a palette its kind's colour
  unless a part before it has it, then the next spare one; ARRANGE's rows, the piano roll (notes and ghosts) and
  the SONG cards (`PartCard::setTint`) all use it.
- **The piano roll's LOOP and mouse** *(1.17.0; the owner: "a loop option in the individual events too ... left click
  draw and right click select ... instead of a sight for draw keep it an arrow, the point clicked is where the note
  starts ... notes should be able to be expanded from either side")*: LOOP (the page's `looping`, `loopFrom / loopTo`,
  not saved; another section switches it off) with gold ends on the top row (`Drag::loopStart / loopEnd`, to a beat),
  played by `setSectionLoop` -> the player's loop split. The right button selects (a note, Shift adds; right-drag a box
  or the selection) instead of deleting (double-click and Delete still do). The pointer stays an arrow over empty
  grid (no crosshair). A note's left end stretches its start (`nearStart`, `dragResizeStart`; the end stays).
- **The harmony audit** *(1.16.0; the owner: "might as well audit and make sure all the notes and chords are playing
  correctly")*: `testHarmonyAudit` plays every style (50) in a major key, a minor key, and with chords you pick (a
  bVII, a major II, a maj7, a dominant 7 put in mid-bar), and checks every chord and pad note is a note of the chord
  sounding, the bass starts each chord on one of its notes, the melody stays in the key or on the chord, and PLAY's
  notes are the dragged MIDI's; and that every menu chord (12 roots x 14 kinds, sharps and flats) spells its notes.
  What it found and fixed: Song Savant's parts ignored mid-bar chords (now `suggestedNotes` splits notes held across
  one and follows it beat by beat); the rock riff's middle note could leave the key (now the chord's 3rd then);
  the gospel organ's walk-up in a section's last bar led into the section's own first chord, not what comes next
  (now none there). Walk-ups elsewhere (the next chord a half step lower on the last 16th) are kept, on purpose.
  Result: 0 wrong notes in about 97,000 chord / pad notes, 7,000 bass chord starts and 37,000 melody notes.
- **M / S on each track and LOOP on ARRANGE** *(1.15.0; the owner: "in each track can we add a solo and mute button",
  and "a loop option that allows me to move markers on the timeline and loop a section for playback")*: M and S sit
  at the right of each part's name (`ArrangementGrid::muteArea / soloArea`, `onMute / onSolo`); the roles are in
  `SongSession::mutedParts / soloedParts` (saved), and the processor turns them into the player's bit masks for the
  whole song only (`SketchPlayer::setMix`: any S plays only the S's, else everything not M; a change while playing
  fades the parts out and chases the ones coming back). Playback only: the drags still have every part. LOOP
  (`SongSession::looping / loopFrom / loopTo`, saved): a gold band on the bar ruler with ends dragged to bar lines
  (`onLoopChange`), "Loop this section" in a section's menu, first switched on: the section under the playhead.
  `SketchPlayer::setLoop`: the block that reaches the loop's end is split and the rest starts again at its start
  (`process` -> `processPart`), so it goes round on time; it loops only when playing from inside it, and PLAY
  outside it starts at its start (`songPlay`). Not while following the DAW's transport.
  1.15.2 (the owner: editing a box and playing it, "the soloed and muted parts should stay muted or soloed"): the
  piano roll's section playback WITH THE BAND gets the same masks (`applySolo`, from the section's sketch); ALONE
  still plays only the open part. 1.15.1: with any S, the other tracks' M lights softer.
  1.15.3 (the owner: "the timeline note / chords aren't updating"; and the song started on ARRANGE kept playing in
  the piano roll with no STOP): a part of yours that plays chords (`playsChords`) renames the strip whenever it's
  opened or edited (`nameOwnChords` -> `nameChordsFrom`; a chord with the same root and notes keeps its spelling, so
  Bb never turns into A#). Both pages' play buttons show STOP while anything plays and stop it (the piano roll stops
  the song with `songStop`); the roll shows the song's playhead inside its section, and its top row moves the song.
  1.15.4 (the owner: in the Lead "the timeline still doesn't match", and bar 7's C chords in Keys and Pad still
  said Am9): `SongSession::nameChordsFromParts` names a section's chords from all your parts that play chords
  (a chords part over a pad over the rest), whichever part is open, and ARRANGE runs it for each section name; and
  `chordFromNotes` falls back to the closest chord (most notes in it, its root and 3rd there, fewer extra notes
  than matching ones) when the notes aren't exactly a chord it knows.
- **Copy these chords to...** *(1.14.0; the owner asked for "a quick way to copy / paste a set of chords like other DAWs
  ... if I build an 8-bar loop but want it throughout multiple parts of the song", then "yes" to ticking sections)*:
  the chord strip's menu (and a section's menu on ARRANGE: "Copy its chords to...") opens `PickSectionsPanel` (tick
  the other section names, ALL / NONE, COPY, CANCEL, Esc). `copySectionChords` gives every section of a ticked name
  the source's bar chords bar for bar (repeated over a longer section, `ownChords`) and its mid-bar chords; your own
  notes there follow (`SongSession::followChords`, a beat at a time). On ARRANGE it's one UNDO step for the chords.
- **The video tutorial** *(1.9.2; the owner asked for "a video tutorial on how to use Song Savant", November 2026)*:
  about five and a half minutes, eight chapters since 1.10.1 (describe your song, your palette, starter parts, ARRANGE, the piano roll, playing it on a MIDI keyboard,
  MASTERCLASS and COACH MY SONG, saving / FAVS / LIBRARY / the manual), the real screens with a cursor, highlights and
  subtitles, an offline narrator (Piper, LJ Speech: public domain) and the song's starter parts underneath. Made the
  same way as Groove Grabber's (`tools/tutorial`, `SSTests --tutorial`); see CLAUDE.md.
- **The drag test is gone** *(1.0.2; the owner asked whether to keep it, November 2026)*. Phase 0's question (can
  presets and MIDI be dragged between Song Savant and Cubase?) is answered, nothing read its WORKED / DIDN'T WORK
  answers but the report, and to a buyer "Drag test with Cubase" looks like a step they must do. The setup check is
  now the scan and **"Something missing?"**: the report (saved after every scan, for asking for help) and a few
  things to try first. Gone with it: the drop target on that page, the test MIDI clip there, the scan's preset picks
  and the preset it copied out of a library for the test, the report's "Drag tests" section, and the answers saved
  with the project (old projects still open; the answers are ignored). `describeDroppedFile` and
  `extractEmbeddedPreset` stay (tested) for later: reading a MIDI part dropped from the DAW, loading a factory
  preset by drag. Also fixed: the ? and setup buttons showed a plain gold circle while their page was open.

### Phase 3: Hearing it
- Preview sounds by loading the instrument in the background and recording a short phrase. Run it in a
  **separate process**, so a crashing instrument can't take down the app or the DAW. Expected to work for
  Steinberg instruments; Analog Lab previews are an open question (plugins can't be told which preset to load
  by name).
- Sound analysis of the previews (brightness, low end, attack, width), using the same approach as Groove Grabber's
  analyzer, for real "these sounds fit together" scoring.
- "Play the whole palette" loop.
- Learns your taste (thumbs up and down, favourites, go-to sounds).

### Phase 4: Later
- **Working away from home: the Grabber Audio Cloud** *(planned December 2026; step 1, the server, and step 2, Song Savant,
  built in 1.24.0 (above); the other apps follow in their own sessions; the owner: "build a complete
  song on vacation and drag n drop my parts when I get home", with the home PC as "home base")*. One cloud on the
  owner's Cloudflare for Song Savant, Groove Grabber, Sample Snagger, Key Compass and Koolaid Man, one sync code; the
  laptop suggests sounds from the home PC's list; sync options only for apps installed on that computer; sounds found
  by their drive (the SanDisk), not the drive letter; Groove Grabber stand-ins, real samples off the drive and TAKE ON
  TRIP; Koolaid Man's Sync to Song Savant. The full plan, decisions and build order: `docs/CLOUD-PLAN.md`.
- More instrument readers (full level), more plugin profiles.
- Mac polish and notarised installer.
- Optional online AI mode.
- Deeper Cubase automation (Cubase's MIDI Remote scripting API, which can trigger Cubase commands).
- Pro Tools (AAX) if there's demand.

---

## Things to remember
- **Never keep fonts, images, timers or threads in statics.** In a DAW, JUCE shuts down when the last instance of the
  plug-in closes, but a static lives until the DAW unloads the plug-in at quit, and letting go of graphics there can
  freeze Windows. Groove Grabber 1.0.12 froze Cubase on quit that way (fixed in 1.0.13); Song Savant 0.10.1 stopped
  keeping its settings file in a static for the same reason.
- **Before selling:** the Windows installer tool (Inno Setup 6.7) prints "Non-commercial use only" in the build
  log. Check its licence (buy one or switch installers) before selling Song Savant or Groove Grabber, and sign
  the installers so Windows stops warning "Windows protected your PC".
- The repo started empty, so GitHub made the first branch (`claude/tender-hamilton-6xru5d`) the default branch.
  The owner may want a `main` branch (releases with `[release]` in the commit message only publish from `main`).
- Spotify no longer gives new apps tempo and key data (since 2024). Don't plan on it.
- Steinberg factory content is in `.vstsound` containers. Groove Agent's factory sounds are copy-protected.
- Arturia keeps presets in a local database. It's undocumented and an update could change it, so reading it has to fail
  gracefully.
- A plugin cannot see or control other plugins in the DAW. Loading a sound means drag-and-drop, preset files,
  or hosting the instrument ourselves (only for previews, Phase 3).
