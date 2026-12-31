# Song Savant manual

## Welcome

Song Savant helps you build a song with the instruments you already own. You describe the song in your own words, and it looks through every preset and instrument on your computer and suggests a **palette**: one sound for each part of the song (drums, bass, keys, pad, guitar, lead...), each with alternatives. Then it helps you write and shape the song: starter MIDI parts in your key and tempo, a map of which parts play in each section, and lessons on the style you're writing in.

This manual covers version {VERSION}. Open it any time with the **?** button in the header or the **F1** key. Type in the search box at the top to find any word in it.

The workflow, start to finish:

1. **SONG:** describe your song and click **FIND MY SOUNDS**. You get three palettes of sounds you own.
2. **Pick and load:** step through the choices for each part, lock the ones you love, and use **COPY NAME** to load each sound in your DAW.
3. **Starter parts:** drag a card's **MIDI** tag (or **ALL PARTS**) into your DAW for parts already in your key and tempo.
4. **Drums:** send the song to **Groove Grabber** for kits made from your own samples, tuned to your key.
5. **ARRANGE:** lay the parts out across the song (intro, verse, chorus...) and drag the **WHOLE SONG** into your DAW, with a marker for each section.
6. **The piano roll:** change any part in any section, or write your own from an empty grid (a card's **EDIT**, or double-click a box on ARRANGE).
7. **MASTERCLASS:** learn how your style is built: its sounds, drums, bass, chords in your key, arrangement and mix. Once the song is yours, **COACH MY SONG** says what's working and what to try.

Song Savant never suggests a sound you don't own, and it never changes or moves your files. It only reads them.

## Install and first run

Run the Windows installer (Song-Savant-...-Windows-Setup.exe). Windows may say "Windows protected your PC" because the app isn't signed yet: click **More info**, then **Run anyway**.

| What installs | Where |
| --- | --- |
| The Song Savant app | C:\Program Files\Song Savant (Start menu: Song Savant) |
| The VST3 plug-in | C:\Program Files\Common Files\VST3\Song Savant.vst3 |
| Song Savant Scanner (a small helper, see below) | next to the app |

Pick "Standalone app + plug-in" if you're not sure. To update, run the new installer over the old one: your songs and settings stay. Close your DAW first if the plug-in is in use.

**First run:** a welcome screen shows what Song Savant does in three steps; **LET'S GO** closes it (it won't show again), and **OPEN THE MANUAL** opens this manual. Song Savant reads your sound libraries in the background. That takes a few seconds, and the LIBRARY page shows its progress. Then it may spend a few minutes finding out what some of your plug-ins are (see "Song Savant Scanner" under LIBRARY). You can use the app while it does.

**The app or the plug-in?** Use the **app** for most things: it's quick to open next to your DAW, and dragging MIDI from it into your DAW works the same. The **plug-in** (an instrument in your DAW's list, by Grabber Audio) saves your song, palettes and arrangement inside the DAW project, so they're there when you open the project again. It doesn't make any sound yet.

## The screen at a glance

Every page sits under one header. Hover over almost anything to see a tip.

**The header, left to right**

| Control | What it does |
| --- | --- |
| Logo | Click it to switch between the light and dark look (like Groove Grabber) |
| ? | This manual (also the F1 key) |
| Sun / moon | Light or dark look, the same as clicking the logo. Song Savant remembers your choice. |
| Clipboard with a tick | The setup check: what Song Savant found on this computer |
| Cloud (left of ?) | Working away from home: your songs on your laptop too (see **Working away from home**). Filled in when it's on; a red dot means something needs you |
| MIDI (a little keyboard, left of the cloud) | Lights up when your MIDI keyboard plays. In the app, click it to pick your keyboard (see **Playing and recording with a MIDI keyboard**) |
| SONG | Describe your song and get your palettes and starter parts |
| ARRANGE | Your song's sections, and which parts play in each |
| MASTERCLASS | Lessons on any genre or style, and COACH MY SONG |
| FAVS | Your favorites: your saved songs and the sounds you hearted |
| LIBRARY | Every sound you own, in one searchable list |

The version number sits under the tabs. The window can be resized from its bottom-right corner, and everything fits itself to the size. Make it bigger than the size it opens at (or maximise it) and everything grows with it: the words, the buttons and the cards are easier to read on a big screen, and shrink back when you make the window smaller again. In the app, the **maximise** button (between minimise and close, at the top right) makes it fill the screen, and clicking it again puts it back; double-clicking the title bar does the same. (In your DAW, the plug-in's window belongs to the DAW: drag its corner to make it bigger.)

## SONG: describe your song

The top panel is where you tell Song Savant about the song.

**The description box.** Type the song the way you'd describe it to a musician. Song Savant understands:

- **Genres and styles:** "modern country", "trap", "90s boom bap", "worship", "pop rock", "lofi", "outlaw country", "UK drill"...
- **Decades:** "80s", "90s", "2000s", "today".
- **Artists and songs:** "like Morgan Wallen", "Elevation Worship", "Chris Stapleton", "Dr. Dre", and hundreds more (the same list Groove Grabber knows).
- **Describing words:** warm, dark, bright, airy, gritty, punchy, uplifting, dreamy, live, vintage... Your own words count the most when it picks sounds.
- **Tempo and key:** "120 BPM", "in A minor", "key of E", "F# maj", "in Db". A key keeps the name you give it: "in Db" stays **Db Major** and "in C#" stays **C# Major**, and the song's chords are spelled the same way (flats in Db, sharps in C#).

For example: "modern country like Morgan Wallen, warm, 120 BPM in A minor".

**The boxes under it** let you pick instead of type, and what you pick wins over the words:

| Box | What it does |
| --- | --- |
| Genre | "Genre: from my words" reads it from the description, or pick one of the 10 genres |
| Style | "Style: any", or one of the genre's styles (Modern Nashville, Atlanta Trap, Ambient Worship...) |
| Key | "Key: from my words", or pick a key. The starter parts are written in it. A key on a black note is in the list under both its names (C# Major and Db Major, D# Minor and Eb Minor...): pick the one you write, and the chords are spelled to match. |
| BPM | Type a tempo, or leave it empty to use the description's (or the style's usual tempo) |

**Changing the key or tempo later:** once you have palettes, a new **Key** takes effect the moment you pick it, and a new **BPM** when you press Enter or click away. Your sounds stay as they are (FIND MY SOUNDS would find new ones). Song Savant's parts move to the new key, and so do notes of yours written over its chords. Chords you typed or picked yourself stay as they are, and so do your notes under them. The line under the boxes says what the song is now ("Now Eb Major, 86 BPM..."). With no key of yours (no Key picked, none in your words), Song Savant picks one for the style, and with no tempo, the style's usual tempo: set yours here before you send the song to Groove Grabber.
| KEY COMPASS | Take the key, tempo, sections and chords from a Key Compass song (see Working with Key Compass) |
| SAVE SONG | (under FIND MY SOUNDS) Keeps the whole song in FAVS, to open again later (see FAVS). Ctrl+S does it on any page. |

Click **FIND MY SOUNDS** (or press Enter in the description box). The gold line under the boxes shows what Song Savant understood, for example "Your song: Country | Modern Nashville | Morgan Wallen | warm | 120 BPM | A Minor". If something is missing from that line, it wasn't understood: use the boxes, or say it another way.

## SONG: your palette

**FIND MY SOUNDS** makes three palettes, **PALETTE 1**, **PALETTE 2** and **PALETTE 3**. Each is a different take on your song: palette 1 has the best match for every part, the others try other good sounds. Click a palette's tab to see it.

Each palette has a **card for every part** the style uses. A country song gets drums, bass, acoustic and electric guitar, steel guitar or fiddle and so on; a worship song leans on pads and ambient guitar; trap gets drums with the 808 in the kit and a bass that sits above it. Cards marked **EXTRA** are optional parts: nice to have, not needed.

**On each card**

- The part's name and what it should sound like ("Warm bass, electric or a soft sub").
- The sound Song Savant picked, and the instrument that plays it (HALion Sonic, Analog Lab V, Groove Agent SE...).
- **The arrows** at the bottom step through the choices for that part ("2 of 7").
- **The lock** (top right of the picture) keeps that sound. Locked parts stay when you click **NEW PALETTES**.
- **The heart** (next to the lock) keeps the sound in your favorites (the FAVS page). Click it again to take it out. Hearting a sound doesn't change your palettes: it just waits in your list until you pick it.
- **The MIDI tag** on the picture is the starter part for that card: drag it into your DAW (see SONG: starter MIDI parts).
- **EDIT** (top left of the picture, on the bass, keys, guitar, pad, strings and lead cards) opens the part in the piano roll (see The piano roll: your own parts).
- **YOUR PART** (under EDIT) means you've changed this part in the piano roll: the card plays and drags your version.

Click a card to see its details in the panel at the bottom:

| Area | What it shows |
| --- | --- |
| The sound | Its name, instrument and library, and its tags as chips (Warm, Bright, Pop, Country...) |
| WHY IT WORKS | Why it fits this part of your song, as a short list |
| OTHER CHOICES FOR THIS PART | The alternatives. Click one to put it on the card. |
| HOW TO LOAD IT | The steps to load this sound in your DAW |
| COPY NAME | Copies the sound's name, ready to paste (see the next chapter) |
| SEND TO GROOVE GRABBER | On the drum card only (see Working with Groove Grabber) |
| MAKE A DRUM MAP | On the drum card, only for a kit Cubase shows as note numbers (Analog Lab, HALion...): names its pads (see Drum maps: pad names in Cubase). Once it's made it says DRUM MAP MADE: SEE IT. |
| NOT IN MY LIBRARY? | The sound isn't there when you look for it (Analog Lab dropped it, say). Pick **It isn't there: don't suggest it again**: the card moves on to its next choice, and Song Savant never suggests that sound again. Bring it back on the LIBRARY page (SUGGEST IT AGAIN). |

**BLANK SONG** (next to PLAY ALL) starts a song of your own with these sounds: no sections and no notes from Song Savant, just your palette. It takes you to ARRANGE with one empty section. See **Your own blank song** in the ARRANGE chapter.

**NEW PALETTES** makes three fresh palettes for the same song. Locked parts keep their sound in all of them, so you can lock what you love and keep looking for the rest.

**Plug-ins as choices.** Some instruments don't let Song Savant read their presets (SSD Sampler, FM8, Groove Grabber, many synths). Those are suggested as the instrument itself ("Pick a kit in the plug-in"), and you choose the sound inside it. Each part always offers up to two of them among its choices.

Song Savant remembers your song, your palettes, your choices and your locks, in the app and in your DAW project (plug-in).

## SONG: loading a sound in your DAW

Your DAW can't be told which preset to load from outside, so Song Savant gives you the exact name and tells you where to paste it. Click the card, click **COPY NAME**, then:

| The sound is from | Where to paste the name |
| --- | --- |
| Steinberg (HALion, HALion Sonic, Retrologue, Padshop, Groove Agent) | Cubase's MediaBay: press F5, click **All Media** at the top of the File Browser on the left, paste the name in the search box, and drag the result into your project. Cubase makes the instrument track with the sound loaded. Or load the instrument and paste the name in its own preset browser. |
| Arturia (Analog Lab) | Analog Lab's own search box. Load Analog Lab V on an instrument track first. MediaBay doesn't list Analog Lab sounds. |
| Cymatics | The plug-in's own preset list (Plinko, Daydream, Pandora...). |
| A plug-in suggestion | COPY NAME copies the name your DAW lists the plug-in under. Load it on an instrument track and pick a sound inside it. |
| Groove Grabber kits | Groove Grabber's MY KITS page (see Working with Groove Grabber). |
| Your own preset files | The instrument's preset browser. |

**HOW TO LOAD IT** on the card always gives the right steps for that sound. A short note under COPY NAME says where to paste it after you click.

## SONG: starter MIDI parts

Every card that plays notes has a starter part: 8 bars in your song's key and tempo, following the style's chords, groove and feel.

| Part | What it plays |
| --- | --- |
| Drums | The style's groove (kick, snare, hats, toms, crash), with a fill in the last bar |
| Bass | The style's bass line: an 808 that follows the kick, root and fifth, 8ths, offbeats, a walking line... |
| Keys, guitar, strings | The chords, played the way that instrument would: a guitar strums or picks, a piano doesn't strum, keys can play stabs or neo-soul voicings |
| Pad | Long, held chords |
| Lead or melody | A hook idea that fits the chords |

**To use one part:** drag the card's **MIDI** tag onto your DAW's track (or onto the empty space under your tracks to make a new one). Hover the tag to see what it plays.

**To use them all:** drag **ALL PARTS** (next to NEW IDEA) into your DAW. You get one track per part, named after the part and its sound. The chip shows the chords and tempo.

**NEW IDEA** writes another take: the style's next chord progression, a varied drum pattern and a new hook. Click it as often as you like. Parts you've changed in the piano roll (YOUR PART) stay as you made them.

**Your own parts.** Click a card's **EDIT** to change its part in the piano roll. Once you have, the card's MIDI tag, its play button, PLAY ALL and ALL PARTS all use your version: the card stands for the song's first chorus (or the first section the part plays in).

**PLAY ALL** (next to NEW IDEA) lets you hear every starter part together before you drag them in, and the **play button** on each card (bottom right of its picture) plays that card's part on its own: see Hearing your song.

**The key.** The line above the cards says which key the parts are in ("STARTER PARTS IN A MINOR"). If you didn't give a key, Song Savant picks one that suits the style and says "Key picked for you". With a Key Compass song, the parts follow that song's own chords.

**Which drum notes?** The drum part uses General MIDI notes (kick on C1, snare on D1, closed hat on F#1), which Groove Agent and most drum instruments follow. If the drum card is a kit you made a drum map for (MAKE A DRUM MAP), the part uses that kit's pads instead. If it's a Groove Grabber kit, it uses Groove Grabber's pads, and in styles built on the 808 the kit's 808 plays with the kick. Hover the drum card's MIDI tag to see which notes it uses.

## Hearing your song (PLAY)

You can hear your song's parts in Song Savant before dragging anything into your DAW.

**On the SONG page** the starter parts play as an 8-bar loop, in your key and tempo:

- **PLAY ALL** (next to NEW IDEA) plays every card's part together. It turns into **STOP**.
- **The play button on a card** (the round button at the bottom right of the card's picture) plays **just that card's part**, on its own. Its button turns into a stop square; click it again to stop.
- **While one part plays on its own, click another card** (anywhere on it) to hear that card's part instead. It changes in time, without starting over.
- **Switch between the two whenever you like:** while one part plays, PLAY ALL brings every part back in; while they all play, a card's play button leaves just that part. The loop keeps going either way.
- **Which parts you're hearing:** each card that's playing shows a small moving level meter at the top left of its picture.
- Click **NEW IDEA** while it plays to hear another take.

**On the ARRANGE page** the whole song plays, section by section, with only the parts you switched on in each. The buttons above the map work like your DAW's transport:

| Button | What it does |
| --- | --- |
| To the start (bar and arrow pointing left) | Moves the playhead to bar 1 |
| Rewind (two arrows pointing left) | Back a bar: to the start of the bar it's in, or the bar before if it's right at the start. Hold it down to keep going back |
| Play / Stop (the gold button) | Plays from the playhead. While it plays it's a stop square: **STOP** stops and the playhead goes back to where you started playing, so you can hear the same part again |
| Pause (two bars) | Stops right where it is: Play carries on from there |
| Fast forward (two arrows pointing right) | On a bar. Hold it down to keep going |
| To the end (arrow pointing right and a bar) | Moves the playhead to the end of the song. Play there starts again from bar 1 |
| METRONOME | On (gold): a click on every beat while it plays (the first beat of each bar higher). Off: no clicks. It's the same switch as the piano roll's, and Song Savant remembers it |

- **The playhead** is the gold line down the map, with a marker on the bar ruler above the sections. It shows where the song will play from, even when it's stopped.
- **Click or drag on the bar ruler** (the strip of ticks above the section names, one tick per bar) to move the playhead to that bar. While it plays, it carries on from there.
- **Moving the playhead while it plays** (any of the buttons, or the ruler) carries on playing from the new place, and STOP then goes back to there.
- **Where you are:** the box next to the buttons shows the bar ("Bar 17 of 72"), the section you're in, and the time, with the song's length.
- At the end of the song it stops by itself and the playhead goes back to where you started.
- In a small window the map scrolls sideways. While it plays it follows the playhead. The parts' names (with their M and S, and + ADD PART) stay put on the left while the sections scroll under them.
- **M and S on each track** (next to its name): **M** mutes that track while the song plays here (orange); **S** solos it (green): only the soloed tracks play, and you can solo several; the other tracks' M lights up softer, to show they're silent because of the solo. A muted or left-out track's boxes go faint. They change while it plays, and they're saved with the song. The piano roll keeps them too while it plays **WITH THE BAND** (**ALONE** plays the part you're editing on its own). WHOLE SONG and the drags into your DAW still have every part.
- **LOOP** (next to METRONOME) plays a stretch of the song round and round. The loop shows on the bar ruler between two gold ends: **drag an end** to move it (to a bar line). Switched on for the first time, it loops the section the playhead is in; **right-click a section > Loop this section** loops that one. PLAY starts at the loop's start when the playhead is outside it. LOOP off plays straight through again. It's saved with the song.

Song Savant plays them with **simple built-in sketch sounds**: synthesised drums, a bass, keys or a guitar strum, a pad and a lead. They're there to hear the idea (the groove, the chords, the hook, how the song builds), not your real sounds. For the real thing, load the sounds on the cards in your DAW and drag the parts in.

In the app, the sound comes out of your computer's speakers or audio interface. If you hear nothing, click **Options** at the top left of the window, then **Audio/MIDI Settings**, and pick your output.

Inside Cubase it plays through the track Song Savant is on, in time with Cubase (see Using Song Savant as a plug-in).

## Drums and the 808

**The drum card wants a full kit you play yourself:** a Groove Agent kit, a Drum Machine kit, a kit from Analog Lab or HALion, or a Groove Grabber kit. Ready-made drum loops (they play their own beat) and single drums (just a kick or a snare) are moved down the choices, because they're hard to use as your drum track.

**The 808 goes with the drums.** In trap, country rap and other 808 styles, the drum card says "808 in the kit". The **Bass** card then suggests a bass that **sits above the 808** (plucked, synth or punchy basses) so the two don't turn the low end to mud. Two deep sub basses always stay among the bass choices, with a note: play the same notes as the 808, or use one instead of it.

**No pad names in Cubase?** Kits from Analog Lab, HALion and some other instruments show note numbers instead of Kick, Snare, Hat in Cubase's drum editor. Click **MAKE A DRUM MAP** on the drum card and Song Savant names the pads for you (see Drum maps: pad names in Cubase). Groove Agent and Groove Grabber kits name their own pads, so the drum card puts them first.

## Working with Groove Grabber

Groove Grabber builds drum kits from your own samples. The two apps work together, so your song gets kits made for it. You need **Groove Grabber 1.0.12 or newer** for this, and **1.0.15 or newer** so Cubase doesn't freeze when it quits after using Groove Grabber. Groove Grabber has its own manual for everything else it does: its **?** button or F1.

**The whole trip, in three clicks**

1. In Song Savant, click the **drum card**, then **SEND TO GROOVE GRABBER** (next to COPY NAME; it says "TO GROOVE GRABBER" when the window is narrow).
2. In Groove Grabber, a bar under your description says **Song Savant sent "...":** with the style, key and tempo. Click **USE IT AND BUILD**. Groove Grabber sets the genre, style, decade, key and tempo, and builds four kits, with the kick, 808 and toms tuned to your key. The key and tempo show in its top bar (KEY and BPM) and in the YOUR SONG box: Song Savant adds them to your words ("dark trap, moody, 142 BPM in F minor") when your words don't already say them.
3. Listen to the four kits, then click **SAVE KIT** on the one you like (or its heart).

That's it. Within a few seconds the kit you saved appears on Song Savant's **drum card** by itself, locked, in every palette. The starter drum parts and the ARRANGE page use it straight away. Keep Song Savant open while you save the kit. **USE IT AND BUILD alone doesn't send anything back:** only the kit you save with SAVE KIT comes to Song Savant.

**Good to know**

- Groove Grabber can be the app or the plug-in in your DAW. If it wasn't open when you sent the song, the song waits in Groove Grabber's **IMPORT SONG** menu, under FROM SONG SAVANT (its BUILD page offers it for a day).
- Song Savant sends your key (the Key box, or your words). With no key of yours, it sends the key **the chords you typed** are in (Fm9 Bb13 Ebmaj9 Cm9: Eb Major), or else the key it picked for the starter parts, so the 808 matches. When the key or tempo it sends is its own pick, the note after SEND TO GROOVE GRABBER says so: set **Key** and **BPM** on the SONG page and send again. After typing chords in the piano roll, the line under it also says when they're in another key than the song's pick.
- Groove Grabber still shows the older song? Click the **X** on its "Song Savant sent" bar, then send again.
- Only a kit made for the song you sent goes on the drum card. Every other kit you save shows up among the drum choices, with your kits made for the song's style near the top.
- The Groove Grabber plug-in itself stays among the drum choices, so you can build new kits any time.

**Drum patterns both ways (Groove Grabber 1.0.21 or newer)**

- **From Groove Grabber to Song Savant:** on Groove Grabber's SAUCE page, drag the groove's MIDI tag onto Song Savant: onto the drum card, a drums box on ARRANGE, or the drum piano roll. Each drum lands on its own row, the 808 and a bigger kit's second sounds (Kick 2, Snare 2...) too. With your Groove Grabber kit on the drum card, the piano roll's rows are that kit's sounds with their keys (Kick C1 (36), 808 E2 (52)...), the same as on SAUCE.
- **From Song Savant to Groove Grabber:** drag the drum piano roll's drag tag (or a drums box on ARRANGE) onto Groove Grabber's SAUCE page. It becomes one of **MY GROOVES**, ready to play on your kit, edit on the grid and save. Groove Grabber keeps up to four bars, lined up to 16ths.
- If one app is the plug-in in your DAW, drag the pattern into the DAW first, then from the DAW's track onto the other app (or drop the .mid file from the folder it's in).

**Playing the kit in Cubase:** put Groove Grabber on an instrument track, open **MY KITS** and click **LOAD** on your kit. Then drag the drum card's MIDI tag (or the drums from ALL PARTS or WHOLE SONG) onto that track. Every Groove Grabber kit uses the same pads, so the part plays the right drums with any of them. To use Groove Agent instead, click **EXPORT** in Groove Grabber and follow its steps.

## Working with Key Compass

If you wrote the song in Key Compass, Song Savant can start from it.

1. On the SONG page, click **KEY COMPASS**. Your Key Compass songs are listed with their key and tempo.
2. Pick one. Song Savant takes its key, tempo, sections and chords. The gold line says "(key, tempo and chords from Key Compass: ...)".
3. The starter parts now play that song's chords, and the ARRANGE page can use its own sections ("Key Compass: ..." in the shape box).

To stop using it, click **KEY COMPASS** again and choose **Don't use ... any more**.

## ARRANGE: your song's shape

The ARRANGE page lays your palette's parts out across the whole song. Make your palette on the SONG page first.

**The map.** Sections run across the top (Intro, Verse, Pre-Chorus, Chorus, Bridge, Hook, Drop, Outro...) with their bars and chords. Your parts run down the side. A coloured box means that part plays in that section. Each genre starts with its usual song shape: in a trap song the drums and 808 come in with the hook; a worship song builds from a quiet start.

**Changing it**

- **Click a box** to switch a part on or off in that section.
- **Double-click a box** (any part, the drums too) to open that part of that section in the piano roll.
- **Drag a box** into your DAW for just that part in that section, or **drag a part's name** (on the left) for that part across the whole song, with the section markers.
- **Each drum on its own DAW track:** right-click the **Drums** name and pick **Each drum on its own DAW track...**. The drum piano roll opens, and dragging a drum's name (Kick, Snare...) gives you that drum through the whole song (see **Each drum on its own track in your DAW**, under the piano roll's drums).
- **Drag a box onto another box** to copy it there: that part's notes in that section become the other box's (another section of the same part, or another part: the keys' chorus onto the pad's chorus, say). The box you drop on switches on, and its notes are yours from then on (like notes written in the piano roll; every section with its name plays them). Drums copy only onto drums, the other parts only onto non-drum parts. A line under the transport says what was copied; **UNDO** takes it back.
- **+ ADD PART** (the dashed box over the parts' names) adds a part: Drums, Percussion, Bass, Keys, Pad, Lead, Guitar, Strings, Brass, Pluck, Vocal or Synth. It's named after its kind ("Lead 2" when there's a Lead already), gets its own row (empty: click its boxes to bring it in), its own colour, M and S, its own tab in the piano roll, and **its own card on the SONG page** with sounds from your library to choose from, like the other cards. It's in every palette, NEW PALETTES keeps it, and it's saved with the song.
- **Deleting a part:** right-click a part's name and pick **Delete this part** (or + ADD PART > **Delete a part**). Any part can go, the style's own too (not the last one). It leaves every palette and the SONG page; the rest of the map stays as it is. NEW PALETTES doesn't bring it back, and it's saved with the song. Changed your mind? + ADD PART (or a part's right-click) > **Bring back a part you deleted**: it comes back in its place, with your notes for it (switch its boxes on where it should play).
- **Highlight boxes with the right button:** right-click a box to highlight it (a white frame; right-click it again to let it go), **right-drag** along boxes to highlight them all, or **right-click a part's name** and pick **Highlight all its sections** (again: none). **Drag any highlighted box** into your DAW and all the highlighted boxes go together: a track per part, each section in its place in the song (from bar 1, so drop it at the start). **Esc** lets them all go.
- **Copy several boxes at once:** highlight them, then drag one of them onto another box in the map. They all go, keeping their places around the one you hold: it lands where you let go. To give the pad everything the keys play, right-click **Keys** and pick **Highlight all its sections**, then drag one of the Keys boxes straight down onto the Pad box in the same section: the Pad gets the Keys in every section, in one step for **UNDO**. Empty highlighted boxes copy nothing (they don't switch anything off), and a box that would land past the map's edge, or drums that would land on another part, are left out.
- **A pencil** on a box means it plays your own pattern (from the piano roll). **A star** means that section has a pattern of its own (MAKE ONE DIFFERENT).
- **The drums** step through no drums, **light**, **groove**, **build** and **full** as you click: light is a sparse pattern, groove the main beat, build adds energy into the next section, and full is everything with a crash.
- **Drag a section's name** left or right to move that section somewhere else in the song (a verse before the first hook, say). A gold line shows where it will land; let go there. Its parts and patterns go with it.
- **Right-click a section's name** (or click it) for its menu:
    - **Add a section before** / **Add a section after**: **one more** of a section your song already has (another Verse or Chorus: it plays the same parts and patterns as the others), or **a new section** your song doesn't have yet (Bridge, Pre-Chorus, Breakdown, Drop, Solo...), named the way your style names it (a trap song gets a Hook, not a Chorus). A new section starts with the style's usual length and the parts the style plays in it.
    - **Add bars** (1, 2, 4 or 8 more, at the end) and **Remove bars** (1, 2, 4 or 8 fewer, from the end). A section is one length for all its parts, so every part in it gets longer or shorter together; the menu shows the new length. Your patterns repeat into the new bars, and notes in bars you remove are kept in case you add them back.
    - **Length** (pick 2 to 32 bars), **Type the number of bars...** (a box opens under the section: type any length from 1 to 64 and press Enter; Esc leaves it as it was), **Copy this section** (right after it, playing the same patterns), **Copy its chords to...** (see below), **Move left**, **Move right**.
    - **Delete this section**.
- **Right-click the empty space after the last section** to add one at the end.
- **UNDO** and **REDO** (next to the transport, or Ctrl+Z and Ctrl+Y) take back any change to the map, one at a time: a move, a section added or deleted, a box switched, a new length, even RESET MAP. They remember your changes until the map starts fresh (a new style, shape or palette).
- **The shape box** (top) picks the song's shape: **The full song**, **A short song** (one verse and chorus fewer, shorter intro and outro), **Key Compass: ...** (your Key Compass song's own sections and chords), or **A blank song** (see below).
- **+ ADD SECTION** (after the last section) adds a section at the end of the song.
- **RESET MAP** (it used to say START OVER) puts the map back the way it came for that shape, undoing your changes to it. It doesn't play anything. (UNDO brings your map back.)
- **BLANK MAP** (next to RESET MAP) is for building your own map from scratch: it switches to your blank song (one empty section, nothing playing; see below). The song you had is kept: pick **The full song** in the shape box to go back to it. In a blank song, BLANK MAP empties the map again (UNDO brings it back).

Your changes stay while the song stays the same. Swapping a sound (a different drum kit, say) keeps them. Changing the style, the shape or the parts starts a fresh map.

**Your own blank song**

Click **BLANK SONG** on the SONG page, **BLANK MAP** on ARRANGE, or pick **A blank song** in the shape box. You keep your palette's sounds, and everything else is yours:

1. **The map starts with one empty 8-bar Verse.** Add your sections with **+ ADD SECTION** or by right-clicking a section (**Add a section before / after**). Drag them into order, and use **Add bars / Remove bars** or **Type the number of bars...** to set their lengths.
2. **Your chords.** Double-click any box to open the piano roll for that section, then **click a chord along the top** (over each bar) and pick your own: the chords in your key (with their numbers), richer ones, or **Any chord**. Every section with that name gets it (change the Chorus once, every chorus has it). Notes you've already written in that bar move to the new chord.
3. **Your notes.** Write each part in the piano roll: click notes in, or turn on **STAMP CHORDS** with **THIS BAR** and click along the bars to lay down your chords. A part comes in where you write it (its box lights up). **START FROM > Song Savant's idea for this part** gives you a starting point if you want one.
4. **Nothing plays that you didn't write.** Song Savant doesn't fill in any part of a blank song. PLAY SONG, WHOLE SONG and the boxes' drags all use your notes.

Your full song is kept while you work on the blank one: pick **The full song** in the shape box to go back to it (with your changes), and **A blank song** to come back to yours. A blank song stays when you change the style or the description. **RESET MAP** empties it again (UNDO brings it back).

**WHOLE SONG** (top right) drags it all into your DAW: one track per part with each section's starter parts in place, the tempo and key, and a **marker for every section** (in Cubase, on the Marker track). The chip shows the length in bars and minutes.

**The transport** (the round buttons under the title: to the start, rewind, play / stop, pause, fast forward, to the end) plays the whole song with the sketch sounds, with a gold line moving across the map. Click or drag on the bar ruler above the sections to move it. See Hearing your song.

The panel at the bottom explains how songs in your style are usually built.

## The piano roll: your own parts

The piano roll is where you change a part note by note, or write your own from an empty grid (with chord stamps, strums, arpeggios and the other building tools on the right), then hear it and drag it into your DAW. It edits every part: bass, keys, guitar, pad, strings, lead, and the drums (a row for each drum, see **Drums in the piano roll** below).

**Opening it:** click **EDIT** on a card (it opens the part's first chorus), or **double-click a box** on ARRANGE (that part in that section). **DONE** (or Esc) goes back.

**Sections and patterns.** Every section name has its own pattern for each part: change the chorus bass once, and **every chorus** plays it. A section that should be different (a bigger last chorus, say) can have its own pattern: **MAKE ONE DIFFERENT** asks which one, and it starts as a copy you can change. It shows a star on ARRANGE and in the SECTION row.

**Across the top**

| Control | What it does |
| --- | --- |
| PART | The part you're editing. A star (*) means you've changed it somewhere. |
| SECTION | Every section of the song, in order (two verses: VERSE 1 and VERSE 2). Sections with the same name play the same notes, so changing VERSE 2 changes VERSE 1 too, until you click MAKE ONE DIFFERENT on it (a star). Dim ones: the part doesn't play there yet; draw a note to bring it in. |
| 8 BARS | How long this section is (every section that plays this pattern). Longer: your pattern repeats into the new bars. Shorter: it stops early, and the notes after the end are kept in case you make it longer again. |
| MAKE ONE DIFFERENT | Gives one of the sections that share this pattern a pattern of its own |
| START FROM | Start this pattern again from Song Savant's suggestion, an empty grid, a copy of another section, or a copy of another part's notes here |
| The drag tag (BASS - CHORUS) | Drag this part of this section into your DAW as MIDI. **Right-click it** to pick which sections of this part it drags (tick them; the menu stays open for the next; or Every section it plays in): it then drags those, each in its place in the song (from bar 1), and says how many. **Just this one** goes back. The notes keep their pitches exactly: the keyboard's names are Cubase's (middle C is C3), so a note called E1 here is E1 in Cubase. |
| DRAW / SELECT / ERASE | What a click does (see below) |
| SNAP | What notes line up to: a bar, 1/2, a beat, 1/8, 1/16, 1/32, triplets, or off |
| - / + | Zoom out and in (or Ctrl + mouse wheel) |
| GHOSTS | Shows the other parts' notes faintly behind yours, so you see how they fit. **Right-click it** to light up parts (Lead, Strings, Keys...): tick one or more (each click ticks or unticks one, and the menu stays open for the next); their ghost notes glow, with their names, and the others fade back, handy for writing a bass line under the keys and pad, say. **Every part alike** puts them back; the line under the title says which parts are lit. Your own notes are always the brightest, with a dark edge, so they stand out from any ghosts behind them. Each part has its own colour (the same on ARRANGE, the SONG cards and here): a part whose usual colour another part already has (a second pad, a sample beside a pad) gets a colour of its own |
| Record (red dot) | RECORD from your MIDI keyboard: see **Playing and recording with a MIDI keyboard** |
| Play (gold) | Plays this section, looped. Space does too. |
| STEP INPUT | Your MIDI keyboard puts notes in one step at a time, at a blue cursor |
| METRONOME | On (gold): a click on every beat while it plays, and a bar of clicks before RECORD. Off: no clicks |
| ALONE / WITH THE BAND | Hear just this part, or with everything else in the section |
| UNDO / REDO | Ctrl+Z / Ctrl+Y |

**The grid.** The keyboard is down the left, with every key's name on it (the C's and your song's key note stand out), named the way Cubase names them (middle C is C3), so a note here has the same name in your DAW: click a key to hear it. The rows of your song's key are brighter, and in each bar the notes of that bar's chord are lit gold (the brightest is the chord's root), so you can see which notes fit. The chords run along the top, and above them a thin row with the bar numbers holds **the playhead**.

**The playhead** (the gold marker and line) shows where things start, even when it's stopped. If the whole song is playing (started on ARRANGE), the play button here shows STOP and stops it, and the song's playhead shows while it's in this section; clicking the top row moves the song there. **Click or drag the thin top row** (with the bar numbers) to move it, to the snap. **Play** (or Space) and **RECORD** start from it, and moving it while it plays carries on from there. **Ctrl+V pastes at the playhead** (the first note you copied lands on it), then the playhead moves to the end of what you pasted, so pressing Ctrl+V again carries on after it.

**LOOP** (next to METRONOME) plays round part of the section: its stretch shows on the top row between two gold ends; **drag an end** to move it (to a beat). Switched on, it loops two bars from the playhead's bar. PLAY starts at the loop's start when the playhead is outside it. Opening another section switches it off.

**Your own chords.** Click along the top, over **any beat**, to put a chord there: the chords in your key with their numbers (I, IV, V, vi...), **Richer** ones (7ths, then 9ths, 11ths and 13ths that stay in your key: the R&B, neo-soul and gospel sound), or **Any chord** (every root: triads and power chords, 6ths and 7ths, 9ths, 11ths and 13ths), or **type it**. Chord names follow your key's spelling, and a chord from outside the key gets the name musicians write there (Bb, Eb and Ab in C major, not A#, D# and G#). A chord you type keeps your spelling, and when the strip names a chord from the notes your parts play, it spells it the way you wrote that chord (your Ebmaj9's notes are Ebmaj7, never D#maj7). Some of the chord's own notes played again halfway through a bar don't make a new chord there. Every section with this name gets it. The gold notes, STAMP CHORDS' THIS BAR and the chord chips follow your chords, and so do the parts Song Savant suggests here. **Your own notes follow too**: in that bar, each note of the old chord moves to the same note of the new one (the root to the new root, the 3rd to the new 3rd, the 7th to the new 7th), staying as close to where it was as it can, and the notes in between move with it and stay in the key. That goes for the part you're in and your other parts in that section (not the drums). **UNDO** takes back this part's notes (the chord stays: pick the old chord again and your notes move back).

- **The chord goes in on that beat, in the octave you've been using.** Picking a chord puts its notes on the beat you clicked (TRIAD, 7TH or SPREAD in the CHORD STAMP panel decide how many and how they're spread): where you put that chord before, or next to the chord just before it. When none of what you've played is in view (you scrolled to another octave), it goes in the middle of the keys you can see, so scroll there first to put it higher or lower (or drag it afterwards). Whatever this part had starting on that beat makes way for it (its length and how hard it played are kept). With nothing there before, it lasts until the next chord, the next note or the end of the bar, and a note still sounding there stops where it starts. Pick a bar's chord again to put it back in clean.
- **Type a chord (or a few)...** (near the top of that menu) opens a box: type one chord, or a whole progression with spaces between (**Fm9 Bb13 EbMaj9 Cm9**), then Enter or **PUT IN**. Each chord gets a bar, from the bar you clicked, in the order you typed them. **A few chords in one bar:** put each one's beats in brackets after it, **Cm9 (1) Dm7b5 (1) Bb7 (2)** (or "(1 beat)", "(2 beats)"), or put bar lines between the bars, **Fm9 | Bb13 | Ebmaj9 | Cm9 Dm7b5 Bb7**: chords sharing a bar split its 4 beats (two: 2 each; three: 1, 1 and 2; four: 1 each), and a **/** holds the chord before it one more beat (**Cm9 / Dm7b5 Bb7**: 2, 1 and 1). **Note lengths** work too, for chords that change between beats: **C (1/8) G (1/4)** is C for an 8th note (half a beat), then G for a quarter note (a beat). 1/16 is a 16th, 1/8 an 8th, 1/4 a quarter (a beat), 1/2 a half (2 beats), 1/1 a whole bar, 3/8 three 8ths, and a dot after one makes it dotted (**1/4.** is a beat and a half). You can write the words instead, **(8th)**, **(quarter)**, **(half)**, **(whole)**, **(16th)**, **(dotted quarter)**, or beats with a point, **(.5)** for half a beat, **(1.5)** for a beat and a half. The shortest is a 16th. Triplets aren't in yet, so Song Savant says so, in red, and the box stays open. The strip shows a chord that starts between beats where it starts, and its notes go in right there. A chord with no length lasts to the end of its bar; a chord that was there halfway through one of those bars goes, so each bar is just the chord you typed. Chords past the section's last bar are left out (the message under the piano roll says how many): type from an earlier bar, or add bars, to fit them all. Light **REPEAT THEM TO THE END** to fill the rest of the section with them (a 4-chord loop in an 8-bar verse). The strip shows them as written (EbMaj9 shows as Ebmaj9), and the notes that go in are the whole chord: Fm9 plays F, Ab, C, Eb and G. It reads chords the way charts write them: m or min or - for minor; maj, M or a triangle for a major 7th (CM7 is Cmaj7); 6, 7, 9, 11, 13; add9, 6/9, sus, sus2, sus4, 7sus4; dim, dim7, a circle (C°7); m7b5 or ø (half-diminished); aug or +; 7b9, 7#9, 7#11; 5 (a power chord); and a bass note after a slash (G/B: the bass plays the B). Commas or bar lines between chords are fine too (Am | F | C | G). A chord it doesn't know is never swapped for a different one: it says which word it couldn't read, in red, and the box stays open so you can fix it.
- **9ths, 11ths and 13ths play their colour notes.** TRIAD, 7TH and SPREAD shape plain chords; a chord whose name has more than a 7th (a 6, 9, 11 or 13, add9, a b9 or #9, dim7) always goes in with its own notes, or it wouldn't be the chord you picked. An 11th or 13th leaves out its 5th to make room (Bb13: Bb, D, Ab, C, G).
- **Put in a chord / Put in one note** (at the top of that menu) picks which goes in. It starts on what the part already plays (chords for keys and pads, one note for a bass or melody line, a chord when the part is empty); pick the other and the menu opens again, ready for the chord. It stays that way for this part until you open another one.
- **On beat 2, 3 or 4** the chord plays from that beat to the end of the bar, and its name shows there on the strip. **No chord change here** takes it away (the notes there move back to the bar's chord). Song Savant's own parts change with it too (a chord held across it is split there).
- **Copy these chords to...** (at the bottom of that menu, or **Copy its chords to...** in a section's menu on ARRANGE) gives this section's chords to others in one go: a box lists the song's other sections; tick the ones you want (**ALL** ticks them all) and click **COPY**. Each gets the chords bar for bar (a longer section repeats them, a shorter one takes the first bars), mid-bar chords included, and your own notes there move to fit. Build an 8-bar loop's chords once and give them to every verse and chorus. On ARRANGE, UNDO takes the chords back.
- **Your chords name themselves.** The strip (and the chords on ARRANGE's sections) says what your own chord parts play: wherever a part of yours that plays chords (keys, pads: three or more different notes together, on a beat) starts one, its name shows there ("G", "Fmaj7"...), in every section with this name, whichever part you're looking at. A chords part (keys) has the last word over a pad. A melody or bass line doesn't rename anything. A chord with a stray note or two still reads as the chord the most notes belong to. **Song Savant's chord here** puts one bar back.
- **START OVER** (at the bottom of that menu): **Clear the chords I picked in the Verse** puts the whole section back to Song Savant's chords (your notes move to them). **Clear them and this part's notes** does that and empties this part in this section too, for a clean start (UNDO brings the notes back). Under the notes, the **velocity** lane shows how hard each note plays.

**Editing with the mouse**

- **Left-click** an empty spot: a new note, starting where the arrow's tip clicks (to the snap), as long as the last one you made. You hear it.
- **Right-click** selects: a note (Shift adds it to the others), or **drag with the right button** on an empty spot for a box round several. Right-drag a selected note to move them all.
- **Drag** a note to move it; **drag either end** (the left or the right) to make it start earlier or later, or end earlier or later.
- **Copy by dragging:** highlight the notes or chords (right-drag a box round them), then hold **Ctrl** (or **Alt**, as in Cubase), press on one of them, or anywhere inside the highlighted area (the gaps between a chord's notes too), and drag. With either mouse button. A copy goes where you let go; the ones you had stay where they were, and the copy is highlighted, ready to drag again. A short note copies too (Ctrl never stretches a note). You can press Ctrl or let it go while you drag (a copy, or a move). Copied chords rename the strip along the top, the same as a paste. Let go where you started and nothing is copied. One UNDO takes the copy back.
- **Past the edge, it scrolls.** Drag a box, notes, a note's end, the playhead or the loop's ends past the edge of the grid and it scrolls that way (up and down too, for notes and boxes); the further past, the faster. Hold the mouse still out there and it keeps going. A box keeps everything from where you started, even once that's out of sight.
- **Double-click** a note to delete it (or press Delete for the selected ones). With **ERASE** picked, a normal click deletes.
- **Ctrl + drag** (or **SELECT**) on an empty spot outside the highlighted notes also draws a box. Dragging a selected note moves them all.
- **NATURALIZE** (the button under VELOCITY, bottom left) makes how hard the notes play sound like a player: the first beat of each bar a little harder, the other beats a touch harder, the notes between them softer, and every note a little different, around how loud they are now. It works on the selected notes, or all of them. Click it again for another take; UNDO goes back.
- **Velocity:** drag a note's stem up or down. With several notes selected, they all move up or down together by the same amount, each from where it was (so the louder ones stay louder).
- Mouse wheel: up and down; Shift + wheel: across; Ctrl + wheel: zoom.

**Keys**

| Keys | What they do |
| --- | --- |
| Ctrl+C / Ctrl+X | Copy / cut the selected notes |
| Ctrl+V | Paste them at the playhead (which then moves to the end of the paste), in this section or another, in this part or another |
| Ctrl+D | A copy right after the selection |
| Ctrl+A | Select every note |
| Delete | Delete the selected notes |
| Up / Down arrow | Move the selected notes up or down a semitone (with Shift: an octave) |
| Ctrl+Z / Ctrl+Y | Undo / redo |
| Space | Play / stop |
| Esc | Select nothing (again: DONE) |

**Copying a whole section:** Ctrl+A, Ctrl+C, pick another section, click the top row at bar 1, Ctrl+V. Or use **START FROM** > A copy of another section.

**The building tools** (the panel on the right)

*Chord stamp:* turn on **STAMP CHORDS**, pick a chord, and every click on the grid places the whole chord: its root at (or just below) the note you click, as long as the last note you made. Drag right away to move it. You hear it as it lands.

| Choice | What it stamps |
| --- | --- |
| THIS BAR | The song's own chord where you click (a bar's second chord too, on its beat): click along the bars and the chords follow the song |
| The song's chords (D, A, Bm...) | That chord, wherever you click |
| MORE | The other chords in your key (with their numbers: I, ii, IV...), and a few richer ones: sus2, sus4, maj7, 7, m7 |
| TRIAD / 7TH / SPREAD | Three notes; four, with the 7th that fits the key; or spread wide (root, fifth, and the third an octave up) |

Click **STAMP CHORDS** again (or DRAW) to go back to single notes.

*Shape the notes:* these change the **selected notes**, or **every note** when none is selected. Each is one step: Ctrl+Z puts it back.

| Tool | What it does |
| --- | --- |
| STRUM | Notes that start together play one after another, like a guitar: down (the low note first) or up, gentle or wider |
| ARPEGGIATE | Breaks each chord into single notes: up, down, or up and back down, in 8ths, 16ths or 8th triplets |
| QUANTIZE | Lines the notes' starts up with the grid (the SNAP), all the way or halfway (keeps some feel) |
| HUMANIZE | A little looser: tiny changes in timing and in how hard each note plays (a little, or more) |
| LEGATO | Each note (or chord) lasts until the next one starts: no gaps |
| CHOP | Cuts long notes into repeated beats, 8ths, 16ths or 8th triplets |
| FLIP | Back to front, or upside down (kept in the key) |
| IN KEY + / IN KEY - | Moves the notes up or down to the next note of your song's key (a note outside the key goes to the nearest one in it) |

*Ideas:* **A NEW IDEA FOR THIS PART** writes another take on this part in your song's style (a new bass line, a new hook...), over what's there. Click it again for another; Ctrl+Z brings yours back.

**Drums in the piano roll**

Open the drum card's **EDIT** (or double-click a drums box on ARRANGE) and the keyboard becomes a list of drums, a row each. Each row says the drum and, on the right, the key it plays in your DAW ("C1 (36)": the note's name the way Cubase says it, then its number), so you can see which pad each row hits. Click a row to hear that drum.

- **With a Groove Grabber kit on the drum card**, the rows are that kit's own sounds, in Groove Grabber's order and with its names: Kick, Kick 2, 808, Snare, Snare 2, Clap, Rim, Closed Hat, Open Hat, Crash, Ride, the toms, Perc 1 to 4, FX 1 to 4 (only the ones the kit has). The keys are Groove Grabber's pads (Kick C1 (36), 808 E2 (52), Kick 2 A#2 (58)...), the same as its SAUCE page. There's no Pedal Hat row: Groove Grabber's Pedal Hat pad (G#1, 44) is its closed hat played softer, not a sound of the kit. A pattern with a pedal hat hit in it still shows the row.
- **With any other kit**, the rows are the usual ones, top to bottom: Crash, Ride, Open Hat, Closed Hat, Pedal Hat, High / Mid / Low Tom, Clap, Snare, Rim, Kick, 808, Shaker, Perc. A pattern with a second sound (a Kick 2 dropped in from Groove Grabber) shows that row too, under them; it plays on the kit's kick (or snare, hat...).

- Click to add a hit, drag to move it (up and down goes a row at a time: from the snare to the clap, say), double-click to delete, right-click to select. The arrow keys move the selected hits a row.
- Hits start as 16ths. Velocity, copy, paste, duplicate and undo work the same as for the other parts.
- The tools for drums are **QUANTIZE**, **HUMANIZE**, **CHOP** and **FLIP** (back to front). CHOP makes rolls: pick a hit (or draw a longer one), then CHOP > *Into 16ths (a roll)* or *Into 32nds (a fast roll)*. That's the trap hi-hat roll. **A NEW IDEA FOR THIS PART** writes another beat in your song's style.
- Your beat plays on the kit on the drum card. Drag it into your DAW and each drum lands on that kit's own pad: a Groove Grabber kit gets Groove Grabber's pads (the 808 on its own pad), other kits get their drum map's notes, or the usual layout (General MIDI). Here in Song Savant you hear simple sketch drums (the 808 plays as a kick).
- Changing the key never moves the drums.

**Each drum on its own track in your DAW.** Mix each drum on its own: the kick and the 808 apart, the snare and clap apart, the hats on their own, each on its own mixer channel. Drag a drum's name out of the list on the left:

1. In your DAW, make a track with your kit on it (the same kit as the drum card: Groove Grabber, Groove Agent...).
2. In the drum piano roll, **press a drum's name (Kick, say) and drag it** onto that track. You get a MIDI file with only that drum's hits, on the same notes, tempo and pads as the drag tag's.
3. Make another track with the same kit, and drag the next drum (or drums) onto it.

- **Several drums on one track** (the snare and the clap, say): **Shift-click** their names (or **Ctrl-click**; on a Mac, Cmd-click) to light them up, then drag any lit name. You get all the lit drums together, in one file. Shift-click a lit name again to turn it off. A name that isn't lit still drags just its own drum.
- Lit names stay lit while you edit. A plain click on a name only plays it, as before.
- The file says which drums it has: "Drums - Hook - Kick 142 BPM.mid", "... - Snare + Clap ...", or "... - 5 drums ..." for more than three.
- **This pattern, or the whole song:** a name drags what the **drag tag** (top right) drags. On its own, that's the section you're in. For the whole song, right-click the drag tag and pick **Every section it plays in** (or tick some sections): each drum's name then drags that drum through those sections, each in its place in the song (the file starts at bar 1, so drop it at the very start of your DAW's song). Or, on **ARRANGE**, right-click the **Drums** name and pick **Each drum on its own DAW track...**: the drum piano roll opens with the drag tag set to the whole song.
- A drum with no hits there has nothing to drag: the line along the bottom says so.
- The drag tag itself still drags every drum, as before.

**Dropping a pattern in (from Groove Grabber, your DAW, or anywhere)**

Drag a MIDI file (.mid) onto Song Savant and it becomes your pattern:

- **Onto the piano roll:** it starts at the bar you drop it on and replaces the notes in the bars it covers. The rest of the section stays as it was.
- **Onto a box on ARRANGE:** the piano roll opens on that part in that section, and the pattern goes in from bar 1.
- **Onto a card on the SONG page:** the piano roll opens on that part's first chorus, and the pattern goes in from bar 1.

A gold dashed line shows where it will land. A line under the title says what came in ("Dropped ...: 24 notes from bar 1"). **Ctrl+Z puts it back**, all in one step.

Something you drag **out of** Song Savant (a drum's name, a drag tag, a box) is for your DAW: let go of it over Song Savant's own window by mistake and nothing happens, so your pattern stays as it was. (The one exception is a box on ARRANGE dropped onto another box: that copies it there.)

For the drums, Song Savant works out which note is which drum: Groove Grabber's pads, the usual General MIDI layout, and the kits you made drum maps for. Files from Groove Grabber and Song Savant say which layout they use, so the 808 and the percussion land on the right rows. Groove Grabber's bigger kits (23 or 32 sounds, Groove Grabber 1.0.26 or newer) have second sounds: Kick 2, 808 2, Snare 2, Clap 2, Rim 2, the second hats, crash, ride and toms, Perc 3 and 4 and FX 1 to 4 each land on their own row, and drag back out on their own pads. Groove Grabber's Song FX (1.0.31 or newer) get their own rows too (Song FX 1 to 8). A hit Song Savant doesn't know is left out. A pattern shorter than the section fills only the bars it covers: copy it along with Ctrl+D, or drop it again further on.

**What happens to your notes**

- They're kept with the song **as you make them** (saved in your project, or by the app). There's no save button to forget.
- ARRANGE, WHOLE SONG, the card's MIDI tag, PLAY ALL and ALL PARTS all play your version.
- **NEW IDEA and NEW PALETTES leave them alone.** The parts you haven't touched still change with NEW IDEA.
- **Change the key** and your notes move with it (to minor or major too). Change the tempo and they keep their place in the bar.
- **START FROM > Song Savant's suggestion** puts a pattern back to the suggestion (and it follows NEW IDEA again). Undo brings yours back.

## Playing and recording with a MIDI keyboard

Song Savant listens to a MIDI keyboard (or pad controller). Its sounds are simple sketch sounds, there so you can hear the idea: the real sound is the instrument you load in your DAW.

**Connecting it**

- **In the app:** click the **MIDI** light in the header (the little keyboard left of the ?), or **Options > Audio/MIDI Settings** at the top left of the window, and tick your keyboard under the MIDI inputs. Song Savant remembers it. (Song Savant doesn't switch keyboards on by itself: on Windows a keyboard can usually be used by only one program at a time, and it shouldn't take yours away from Cubase.)
- **In Cubase (or another DAW):** your keyboard reaches Song Savant when its track is selected or record-armed, like any instrument.
- The **MIDI** light glows each time a key comes in, so you know it's connected.

**Playing**

- **On SONG**, your keyboard plays the **highlighted card's** sound: the bass card sounds like the bass, the keys like the keys, and so on. Click another card to play that one. Notes hold while you hold the key, play as hard as you press, and the sustain pedal works.
- **The drum card** puts the drums on the keys the usual way (C1 the kick, D1 the snare, F#1 the closed hi-hat, A#1 the open hat, C#2 the crash). A Groove Grabber kit plays its own pads (its 808 too), and a kit you made a drum map for plays that map's notes.
- **In the piano roll**, it plays the part that's open.

**RECORD (play along)**

1. Open the part and section in the piano roll (a card's **EDIT**, or double-click a box on ARRANGE).
2. Turn **METRONOME** on if you want the click: RECORD then counts you in with a bar of clicks. With it off, RECORD starts straight away.
3. Click **RECORD** (the red dot). The section loops, **ALONE** or **WITH THE BAND**, and what you play goes in where you play it. Each time round adds more (you hear what you just played on the next pass).
4. Click **RECORD** again (or press Space) to stop.

- **UNDO** takes the whole take back in one go.
- To record onto an empty grid, choose **START FROM > An empty grid** first.
- Tidy the timing afterwards with **QUANTIZE** (select the notes, or none for all of them).
- A note held over the end of the loop stops at the end. On the drums each hit is a short note on its drum's row.

**STEP INPUT (one note at a time)**

1. Click **STEP INPUT**. A blue cursor shows where the next note goes (at the start of the section).
2. Hold a key, or a chord, and let go: it goes in at the cursor, as long as the **SNAP** (1/16, 1/8, a beat...), and the cursor moves on one step. Nothing plays and there's no timing to worry about.
3. **A rest:** the right arrow key moves the cursor on without a note; the left arrow goes back a step; **Home** goes back to the start. Or click the grid where you want the cursor.
4. Click **STEP INPUT** again to stop. **UNDO** takes notes back one step at a time.

**METRONOME** (in the piano roll and on ARRANGE): on, it clicks on every beat while Song Savant plays (higher on the first beat of each bar); off, it doesn't. Inside Cubase you may prefer Cubase's own click.

## FAVS: your songs and sounds

The FAVS page (your favorites) keeps the songs you saved and the sounds you hearted, for any song, any day: in the app and in your DAW alike.

**My songs (left)**

- **SAVE THIS SONG** (or **SAVE SONG** on the SONG page, or **Ctrl+S** on any page) keeps everything about the song you have now: the description, key and tempo, the palettes with your locks and choices, the arrangement, your own chords and notes, your blank song. A new song is named after the description's first words ("Dark moody trap"); **RENAME** it to call it what you like. Once a song is saved, the button says **SAVE CHANGES** and saving puts your changes into it. A line at the top right says what was saved.
- **SAVE AS NEW** keeps it as another song, and leaves the one it came from as it was: handy for a second version.
- Each song shows its style, key, tempo and size, and when it was saved. **OPEN NOW** marks the one you have open; **BLANK SONG** marks your own blank songs.
- **OPEN** (or double-click a song) brings it back exactly as you saved it, on the SONG page, to keep working on it. If the song you have now isn't saved, Song Savant asks first: save it, open anyway, or cancel.
- **RENAME** gives a song a new name (type it, then Enter; Esc keeps the old one).
- **DELETE** removes it (click twice: the first click asks SURE?).
- **A copy is always kept.** Before a song is saved over or deleted, a copy goes to the Backups folder. **BACKUPS** lists them: pick one to bring it back as a song of its own.

**My sounds (right)**

The sounds you hearted, on a card (SONG) or in the LIBRARY, sorted by kind. Click one to see how to load it.

- **USE IT** puts it on a card of your palette (the cards it fits are listed first), locked there. Song Savant takes you to the SONG page with that card selected.
- **COPY NAME** copies its name, ready to paste into your instrument's browser.
- **REMOVE** takes it out of your favorites (the sound stays in your library).
- A sound marked **NOT FOUND** isn't in your libraries right now (an instrument missing?); it comes back when it's found again.

Your favorites never change what Song Savant suggests: they wait here until you choose them.

## Working away from home

Take your songs on the road. The cloud keeps your saved songs on both computers, and while you're away from your sounds, Song Savant still suggests the sounds you have at home, so what you make on the trip plays with your real sounds when you're back. It's your own cloud (the Grabber Audio Cloud, on your Cloudflare account): nobody else's server sees your songs. Nothing about it happens until you turn it on.

**Setting it up (once)**

1. On your **home computer** (the one with your sounds), click the **cloud** in the header, then **THIS IS MY HOME COMPUTER: TURN IT ON**. It puts the list of your sounds in the cloud (names only, never the sounds themselves) and gives you a code.
2. Click **SHOW MY CODE** and write the code down. Keep it to yourself: it works like a password.
3. On your **laptop**, click the cloud, then **THIS IS MY LAPTOP: I HAVE A CODE**, type the code and click **JOIN**.

That's it. Your other Grabber Audio apps use the same code on that computer, so you only type it once.

**Every day**

- **SAVE SONG** on either computer and the song is on the other one too, in FAVS, the next time it's online. Renames and deletes go across as well.
- **On the laptop**, palettes come from your home computer's list of sounds. A card for a sound the laptop doesn't have says **(at home)**, and the LIBRARY marks it **AT HOME**: you can't hear it here, but it's what the song will use at home. Sounds the laptop has too play as usual.
- **No internet?** Everything keeps working. Songs wait on the computer and go up when it's back online. **SYNC NOW** (in the cloud panel) checks straight away, then says "Synced just now" with how many songs are in the cloud, or what went wrong.
- **A song changed on both computers** before they caught up: the cloud panel (and the red dot on the cloud) asks which one you want. **KEEP THIS COMPUTER'S**, **KEEP THE OTHER ONE**, or **KEEP BOTH** (yours becomes "Song name (this computer's name)"). Nothing is lost: the one you don't keep goes to BACKUPS.
- Before the cloud brings a newer copy of a song, the old one goes to BACKUPS, the same as when you save over it.

**Other buttons in the cloud panel**

- **MAKE THIS MY LAPTOP / MAKE THIS MY HOME COMPUTER** swaps what this computer is (for when you move your sounds to another computer).
- **TURN OFF HERE** (click twice) stops the cloud on this computer. Your songs stay in FAVS.

**Your sounds on a portable drive**

If your samples are on a portable drive (an SD card or a USB drive), Song Savant remembers your folders by the drive, not by its letter. Plug it into the laptop as E: when it was D: at home, and your folders are still found. A folder on a drive that isn't plugged in is kept for when it is, not forgotten.

## Working with Koolaid Man

When Koolaid Man is on the same computer, every **SAVE SONG** also gets the song ready for Koolaid Man's **Sync to Song Savant**: the whole song as Song Savant plays it (song.wav), the drums alone (drums.wav), and a map of the song (its tempo, its sections and how big each one is, and every kick, snare, hat and 808 hit). They go in Documents\Song Savant\For Koolaid Man, one folder per song. After saving, the line at the top of FAVS says "Koolaid Man gets it too." (the files take a few seconds, in the background).

Koolaid Man then knows where your sections change and puts a transition at each one. A song that arrives through the cloud is made ready the same way. Renaming or deleting a song in FAVS renames or removes its Koolaid Man copy too. Without Koolaid Man on the computer, Song Savant doesn't make these files.

## MASTERCLASS: learn a style

The MASTERCLASS page teaches how a genre or style is put together. It follows the genre and style of your song on the SONG page, so the lesson is about the song you're writing.

**Pick another genre or style** in the boxes at the top to study it. The page says "Studying another style". **BACK TO MY SONG** follows your song again. **USE FOR MY SONG** makes the style you're studying your song's style and takes you to the SONG page.

**The cards**

| Card | What it covers |
| --- | --- |
| At a glance | Tempo, feel and the keys it uses |
| The sounds it uses | The instruments and sounds that make the style |
| In your library | The best sound you own for each part |
| Drums | How the drums go, with the groove drawn as a grid (and its swing) |
| Bass | What the bass plays and how |
| Chords | The style's chord progressions, written out in your song's key |
| Arrangement | How songs in the style are laid out |
| Mix | How it's usually mixed |
| Tips | The things that make it sound right |
| Listen to | Artists and songs to study |

### Coach my song

Under the page's title, **THE LESSON** shows the cards above and **COACH MY SONG** looks at your own song. The coach works on songs you've made your own: you changed the map on ARRANGE (moved, added, lengthened or shortened sections, switched parts on or off), wrote or changed notes in the piano roll, picked your own chords, or started a BLANK SONG. On a song Song Savant made and you haven't touched, it says there's nothing of yours to coach yet.

It reads your sections, what plays in each, your chords and your notes, and compares them with what your genre and style usually do (and your decade, when the description names one). Then it shows:

- **WHAT'S WORKING** (on the right): what already fits the style, like "The hook arrives at 0:14, in good time for Trap".
- **TRY THIS:** tips, the most useful first (five at a time; **SHOW ALL** shows the rest). Each says what it noticed, why it matters in your style, and what to try.

What it looks at:

| Area | What it checks |
| --- | --- |
| Tempo and key | A tempo outside the style's usual range (a half-time or double-time feel counts as fitting); a minor key in a style that's mostly major, or the other way round |
| Song shape | How soon the chorus (or hook) arrives, in seconds (only when it's later than the style's own songs have it); a long intro; no chorus; a bridge, pre-chorus or outro the style usually has; a song much longer than usual |
| Energy | A chorus that doesn't lift above the verse; every section playing the same parts; a last chorus no bigger than the first |
| Chords | A chord you picked from outside the key (the odd ones, not the usual borrowed chords); a chorus on the verse's chords |
| Melody | A melody too wide to sing comfortably; many notes outside the key |
| Bass | A bass that rarely starts the bar on the chord's root |
| Drums | A snare (or clap) that isn't where the style puts it; straight hats in a style that swings |

The notes it checks are yours: the parts you wrote or changed in the piano roll. Song Savant's own suggestions already follow the style.

**The buttons on each tip:**

- **SHOW ME:** takes you there. A tip about a section opens ARRANGE with that section framed in gold; a tip about your notes opens that part in the piano roll (DONE brings you back).
- **FIX IT** (the gold button, named for what it does: SET 130 BPM, SHORTEN THE INTRO TO 4 BARS, LIFT EVERY CHORUS, ADD A BRIDGE, USE G, BRING IT IN, ROOTS ON THE ONE, SWING THE HATS...): Song Savant makes the change for you. Not every tip has one: some are yours to decide (a minor key, a long song).
- **I MEANT THAT:** you broke the rule on purpose. The tip is put away for this song (it's saved with the song). **BRING BACK THE TIPS YOU MEANT** shows them again.

**UNDO** (top right, while you're coaching) takes back the last FIX IT, one at a time. If you change the song somewhere else after a fix (on ARRANGE, in the piano roll), that fix can't be undone here any more, so nothing you did since is lost: change it back by hand instead.

What the coach can't do: it can't hear anything. It reads notes, chords and sections, not your recording, your vocals or your mix, and changes you make in Cubase after dragging parts out aren't seen (drop the MIDI back in to coach it). Its tips are the usual ways of the style, not rules about what's good.

## LIBRARY: every sound you own

The LIBRARY page lists every sound Song Savant found, from every library it can read, in one place.

| Library | What Song Savant reads |
| --- | --- |
| Steinberg (HALion, HALion Sonic, Retrologue, Padshop, Groove Agent, Drum Machine) | MediaBay's database: every preset with its tags (category, style, character, rating) |
| Arturia (Analog Lab) | Arturia's preset database. Presets you'd have to buy are marked NOT OWNED and never suggested. Presets for instruments Analog Lab no longer has are left out, and so are single presets Analog Lab V dropped (Smoker). |
| Cymatics | The preset files in each plug-in's folder (names and folders, so the kind of sound is a guess) |
| Your own .vstpreset files | Marked YOURS |
| Groove Grabber | The kits you saved, as drum kits |
| Other instruments | Plug-ins whose presets it can't read, suggested as the instrument itself |

**Finding sounds**

- **The search box:** every word must match somewhere (name, instrument, library, kind, tags, description): "warm piano", "country", "Retrologue pad".
- **Kinds of sound:** click kinds on the left (Piano, Keys, Bass, Pad, Lead, Drums...) to show only those.
- **The instrument box:** only one instrument's sounds ("All instruments" shows everything).
- **ONLY SOUNDS I OWN:** hides Analog Lab sounds that show a buy button.
- **ONLY MY OWN PRESETS:** shows only presets you saved yourself.

Click a sound to see where it lives and **HOW TO LOAD IT**, and click **COPY NAME** to copy its name. **The heart** on each sound (or the **FAVORITE** button) keeps it in your favorites (FAVS).

**NOT IN MY LIBRARY** (above COPY NAME): a sound Song Savant lists but you can't find in the instrument (Arturia's list sometimes keeps presets Analog Lab no longer has). Click it and Song Savant never suggests that sound again; the list marks it NOT IN MY LIBRARY. Click **SUGGEST IT AGAIN** to bring it back (it shows up on the next NEW PALETTES).

**REFRESH LIBRARY** reads your libraries again, for example after installing a new instrument or library. Groove Grabber kits you save show up by themselves; you don't need to refresh for those.

**Song Savant Scanner.** Many plug-ins don't say what they are (a synth? drums? an effect?). After reading your libraries, Song Savant asks each of those plug-ins itself, the way a DAW does, using a small helper program, Song Savant Scanner, one plug-in at a time. The LIBRARY page shows "Finding out what your other plug-ins are: 3 of 12". A plug-in that crashes or hangs only takes the helper down, never Song Savant or your DAW. The answers are remembered until the plug-in is updated.

## Drum maps: pad names in Cubase

**Do you need one?** Only for a drum kit whose pads Cubase shows as note numbers (C1, C#1, D1...) in the drum editor instead of names (Kick, Snare, Hat). That happens with kits from Analog Lab, HALion and some other instruments: Cubase's GM Map is wrong for them, and "Create Drum Map from Instrument" is greyed out.

**You don't need one for** Groove Agent kits and Groove Grabber kits: Cubase already shows their pad names. That's why the drum card puts them first.

**Where to start.** When the drum card's kit needs a drum map, a **MAKE A DRUM MAP** button shows under WHY IT WORKS (and on the LIBRARY page for that kit). Click it: the drum map page opens with the steps for that kit. **BACK** takes you back.

**The steps** (once per kit, about a minute):

1. **In Cubase**, load the kit's instrument (Analog Lab, HALion...) on an instrument track and pick the kit.
2. **Save it as a preset:** in the plug-in window's top bar, click the small arrow next to the up and down preset arrows, choose **Save Preset...**, give it a name (the kit's name is fine) and click **OK**.
3. **Bring that preset to Song Savant:** drop it in the box on the drum map page, or click **CHOOSE A PRESET...** and pick it. Cubase keeps presets in Documents > VST3 Presets > (the maker) > (the instrument); you can also drag one straight from Cubase's MediaBay. Song Savant opens the kit in the background (with Song Savant Scanner), plays every key from C0 to C6, listens, and names each pad. Check the names on the right.
4. **Load the drum map in Cubase** (once):
   - Open **MIDI > Drum Map Setup...**
   - Click **Load...**, pick the kit's .drm file in Documents > Song Savant > Drum Maps, and click **OK**. (If an older map for the same kit is in the list, select it and click **Remove** first.)
   - Click the drum track, and in the **Inspector** on the left set **Drum Map** to the kit's name.

The drum editor now shows Kick, Snare, Hat... for each pad. And Song Savant knows the kit's pads too: its starter drum parts, the drum piano roll and the MIDI you drag all land on the right keys.

**The pads.** The page shows every key Song Savant heard and what it called it: Kick, 808, Snare, Clap, Closed Hat, Open Hat, Cymbal, Low, Mid and High Tom, Perc. Many kits play one recording across several keys, higher on each key. Song Savant spots those zones and names the whole zone after its lowest keys.

**Renaming pads.** If a name is wrong, click the pad and pick the right one, or choose **Type a name...**, or **Leave this key out of the map**. To rename a run of pads at once, drag across them (or click one and shift-click another): they're numbered for you (Conga, Conga 2...). The drum map is saved again straight away; load it in Cubase again (step 4) to see the change.

| Button | What it does |
| --- | --- |
| CHOOSE A PRESET... | Pick a kit preset file instead of dropping it |
| MAP IT AGAIN | Listens to the same kit again (after a Song Savant update, say) |
| SHOW THE DRUM MAP | Shows the .drm file in File Explorer |
| BACK | Back to the page you came from |

Next to each drum map, Song Savant saves "<kit> - what Song Savant heard.txt": what it measured on every key. If names are still wrong, send that file.

A preset that plays one sound up and down the keyboard (an 808, a single drum) doesn't need a drum map, and the page says so. Song Savant makes Cubase drum maps for now; other DAWs are planned.

## The setup check

The clipboard icon in the header opens the setup check: a one-off look at what's on this computer. You don't need it to use Song Savant, but it helps when something isn't found.

- **SCAN MY SETUP** looks at your plug-ins, preset files, sound libraries and preset databases. It only reads, and takes a minute or two. **STOP** stops it, and **ALSO LOOK IN A FOLDER...** adds a folder it should look in too.
- **Something missing?** If a sound or instrument you own doesn't show up in the LIBRARY or on the cards, the report shows what Song Savant could and couldn't read on this computer. It's saved as Documents\Song Savant\Setup Report.txt after every scan. **OPEN REPORT**, **SHOW FILE** and **COPY TEXT** get it to you: attach it (or paste it) when you ask for help. It never contains your user name: your home folder shows as ~.
- **Try these first** (listed on the page): click REFRESH LIBRARY after installing something; open Cubase's MediaBay once so it lists new Steinberg libraries; instruments are found as VST3 plug-ins (one installed only as VST2 or AAX isn't listed); for sounds on another drive, ALSO LOOK IN A FOLDER... then SCAN AGAIN.

## Using Song Savant as a plug-in

In Cubase (or any VST3 DAW), add Song Savant on an instrument track: it's in the instrument list, made by Grabber Audio (under Tools when the list is sorted by category). Everything works the same as in the app, plus:

- **It follows Cubase's tempo.** The song's tempo is your project's tempo: the starter parts, the whole song and what you send to Groove Grabber all use it. The gold "Your song" line shows it ("120 BPM (Cubase)"), and says if the style usually sits somewhere else ("the style is usually 70-80 BPM"): change Cubase's tempo to try it. To use another tempo anyway, type it in the **BPM** box.
- **It plays in time with Cubase.** Click **PLAY ALL** or a card's play button (or the gold play button on ARRANGE), then press play in Cubase: the sketch plays along, from wherever Cubase is. On the SONG page the 8 bars loop along Cubase's timeline; on ARRANGE the whole song starts at bar 1 of your project, so it lines up with WHOLE SONG once you've dragged it in. When Cubase stops, the sketch stops. With Cubase stopped, Song Savant plays on its own.
- **While Cubase is playing, Cubase decides where you are.** Song Savant can't move Cubase's playhead, so on ARRANGE the rewind, fast forward, to the start and to the end buttons (and the bar ruler) rest until Cubase stops: move with Cubase's own transport then. The box next to the buttons says so. Stop and Pause still silence Song Savant.
- **The sound** comes out of Song Savant's track in Cubase: turn that track down or mute it whenever you like.
- **It's saved with the project:** your song (description, palettes, choices, locks and arrangement) is there next time you open it.

## Where your files live

| What | Where |
| --- | --- |
| The setup report | Documents\Song Savant\Setup Report.txt |
| Drum maps (and what Song Savant heard) | Documents\Song Savant\Drum Maps |
| Songs sent to Groove Grabber | Documents\Song Savant\Songs |
| Your saved songs (FAVS) | Documents\Song Savant\My Songs (copies before saving over or deleting: My Songs\Backups) |
| Your favorite sounds | Documents\Song Savant\Favorite sounds.xml |
| Sounds you said aren't in your library | AppData\Roaming\Song Savant\Hidden sounds.txt |
| Starter parts you drag | a Song Savant folder in Windows' temporary files (your DAW copies them into the project) |
| Settings and what your plug-ins are | AppData\Roaming\Song Savant |
| Groove Grabber kits it reads | Documents\Groove Grabber\Kits |
| Key Compass songs it reads | AppData\Roaming\KeyCompass\Songs |
| Songs ready for Koolaid Man | Documents\Song Savant\For Koolaid Man (only when Koolaid Man is on this computer) |
| The cloud's settings and what's waiting to go up | AppData\Roaming\Grabber Audio\Cloud (shared by every Grabber Audio app) |

## Tips and troubleshooting

| Problem | Try this |
| --- | --- |
| A sound wasn't suggested though you have it | Check it's in the LIBRARY (search its name). If it's missing, click REFRESH LIBRARY. Steinberg sounds come from MediaBay: open Cubase's MediaBay once so it lists new libraries. |
| A suggested sound isn't in your instrument | Tell us its name and instrument. Analog Lab presets for instruments it no longer has are left out, and sounds you'd have to buy are never suggested. |
| Pasting the name in MediaBay finds nothing | Click **All Media** at the top of MediaBay's File Browser first: MediaBay only searches the folder that's selected. |
| A word or artist you typed changed nothing | Check the gold "Your song" line. Use the Genre and Style boxes, or say it another way ("like Morgan Wallen"). |
| The drum card shows loops or single drums | Your library may have few full kits for that style. Look further through the choices, send the song to Groove Grabber, or use an Analog Lab or HALion kit (MAKE A DRUM MAP names its pads). |
| The drum part plays the wrong drums | Check which notes it uses (hover the drum card's MIDI tag). For Analog Lab and HALion kits, click MAKE A DRUM MAP on the drum card. |
| Cubase freezes when you quit after using Groove Grabber | Install Groove Grabber 1.0.15 or newer. If it still happens, force-close Cubase and send Documents\Groove Grabber\Groove Grabber log.txt: its last lines show where it got stuck. |
| Groove Grabber got the wrong key or tempo | Song Savant sends your Key and BPM from the SONG page. With none set it sends the key of the chords you typed, or its own pick for the style (the note after SEND says so). Set Key and BPM on the SONG page, then send again; if Groove Grabber still shows the old song, click the X on its "Song Savant sent" bar first. |
| Your Groove Grabber kit didn't land on the drum card | Click **SAVE KIT** in Groove Grabber on the kit you like (USE IT AND BUILD only builds the kits). Song Savant needs to be open when you click SAVE KIT, and the kit has to be built for the song you sent. Saved kits always show up among the drum choices. |
| In the piano roll, Space or Ctrl+C work Cubase instead of Song Savant | Click the piano roll's grid first, so Song Savant's window has the keyboard. |
| Nothing plays when I click play | In the app: Options (top left) > Audio/MIDI Settings, and pick your output. In Cubase: check Song Savant's track isn't muted or turned down. |
| Dragging MIDI into Cubase made a silent track | Drop it on the lane of a track that has the instrument, or set the new MIDI track's output to that instrument. |
| The markers didn't appear in Cubase | Cubase puts them on a Marker track; add one if your project has none (Project > Add Track > Marker). |
| The Library is empty | Wait for "Reading your libraries..." to finish, then click REFRESH LIBRARY. Run the setup check to see what was found. |
| A song saved on the other computer isn't here | Your songs go up from the computer they're on while Song Savant is open there, so open it once on that computer with the cloud on. Click the cloud: the panel says when it last synced and how many songs are in the cloud, and "Your other computers" lists the computers using your code (none? the other one hasn't joined with this code: compare SHOW MY CODE on both). SYNC NOW checks straight away. |
| The laptop's cards say "(at home)" | That sound is on your home computer, not this one: it's what the song uses at home. Pick another sound if you want to hear it on the trip. |
| Windows says "Windows protected your PC" | Click More info, then Run anyway. The installer isn't signed yet. |

## Quick reference card

| Do this | How |
| --- | --- |
| Open this manual | ? in the header, or F1 |
| Get palettes for a song | Describe it on SONG, then FIND MY SOUNDS (or Enter) |
| See another sound for a part | The card's arrows, or click a sound under OTHER CHOICES |
| Keep a sound | The card's lock |
| A favorite sound, for any song | The heart on a card (SONG) or a sound (LIBRARY) |
| Save the whole song | SAVE SONG (SONG page), or Ctrl+S on any page |
| Open a saved song | FAVS: pick it, OPEN |
| Your songs on your laptop too | The cloud in the header: TURN IT ON at home, then I HAVE A CODE on the laptop |
| A song changed on both computers | The cloud (red dot): KEEP THIS COMPUTER'S, KEEP THE OTHER ONE or KEEP BOTH |
| Put a favorite sound on a card | FAVS: pick it, USE IT |
| New takes, keeping locked parts | NEW PALETTES |
| Load a sound | Click the card, COPY NAME, paste where HOW TO LOAD IT says |
| One starter part into your DAW | Drag the card's MIDI tag |
| Every starter part | Drag ALL PARTS |
| Another take on the parts | NEW IDEA |
| Hear all the parts | PLAY ALL on SONG (looped) |
| Hear one part on its own | The play button on its card; click another card to switch |
| Hear the whole song | ARRANGE: the gold play button (plays from the playhead) |
| Move around the song | ARRANGE: to the start, rewind, fast forward, to the end; or click the bar ruler |
| Stop here / go back | ARRANGE: Pause stays where it is; Stop goes back to where you started |
| Drums from your own samples | Drum card, SEND TO GROOVE GRABBER, then USE IT AND BUILD and SAVE KIT in Groove Grabber |
| Start from a Key Compass song | KEY COMPASS on the SONG page |
| Change who plays where | ARRANGE: click boxes; click a section's name for its menu |
| Move a section | ARRANGE: drag its name left or right |
| Add or delete a section | ARRANGE: right-click the section, then Add a section before / after, or Delete this section |
| Make a section longer or shorter | ARRANGE: right-click its name, then Add bars or Remove bars |
| One drum (or a few) on its own DAW track | The drum piano roll: drag the drum's name (Shift-click names to light up several, then drag one); for the whole song, ARRANGE: right-click Drums > Each drum on its own DAW track... |
| Drag some sections of a part (or several parts) into the DAW | ARRANGE: right-click the boxes (or a part's name), then drag one of them; or the piano roll: right-click the drag tag, tick the sections, drag it |
| Take back a change to the map | ARRANGE: UNDO (Ctrl+Z); REDO (Ctrl+Y) |
| Change a part note by note | A card's EDIT, or double-click a box on ARRANGE: the piano roll |
| Write your own part | The piano roll: START FROM > An empty grid, then click to add notes |
| A whole song of your own with these sounds | SONG: BLANK SONG, then add sections on ARRANGE |
| Change a section's chords | The piano roll: click a chord along the top (your notes in that bar move with it) |
| Put a chord (or one note) on any beat | The piano roll: click that beat along the top, pick Put in a chord or Put in one note, then the chord |
| Type a chord or a progression (Fm9 Bb13 Ebmaj9 Cm9) | The piano roll: click the bar along the top, Type a chord (or a few)... |
| Put two or three chords in one bar | Type a chord (or a few)...: their beats in brackets, Cm9 (1) Dm7b5 (1) Bb7 (2), or bar lines between the bars |
| A chord that changes between beats | Type a chord (or a few)...: note lengths, C (1/8) G (1/4) (or (8th), (.5)...) |
| Start a section's chords over | The piano roll: click the chords along the top, START OVER |
| Set a section to an exact length | ARRANGE: right-click it, then Type the number of bars... |
| Build a map from scratch | ARRANGE: BLANK MAP |
| Add another part (a second lead, more drums...) | ARRANGE: + ADD PART (over the parts' names); its card is on SONG |
| Delete a part (or bring it back) | ARRANGE: right-click its name, Delete this part; + ADD PART > Bring back a part you deleted |
| Copy one part's section to another part or section | ARRANGE: drag its box onto the other box |
| Copy a whole part onto another (the keys onto the pad) | ARRANGE: right-click its name, Highlight all its sections, then drag one of its boxes onto the other part's box in that section |
| Mute or solo a track | ARRANGE: M or S next to its name |
| See other parts clearly while you write | The piano roll: right-click GHOSTS, then tick the parts |
| Loop part of the song | ARRANGE: LOOP, then drag the gold ends on the bar ruler (or right-click a section: Loop this section) |
| Use one section's chords in others | The piano roll: click the chords along the top, Copy these chords to... (or ARRANGE: right-click the section, Copy its chords to...) |
| A sound that isn't in your library | SONG: NOT IN MY LIBRARY? (or LIBRARY: NOT IN MY LIBRARY) |
| The same change in every chorus | Edit the Chorus pattern once (MAKE ONE DIFFERENT for one that isn't) |
| Copy notes | The piano roll: select, Ctrl+C, then Ctrl+V (another bar, section or part); or Ctrl + drag the selected notes where they should go |
| Change the key or tempo, keeping your sounds | SONG: pick the Key, or type the BPM and press Enter (no need for FIND MY SOUNDS) |
| Place whole chords | The piano roll: STAMP CHORDS, pick THIS BAR (or a chord), click the grid |
| Strum, arpeggiate, quantize, humanize... | The piano roll's panel on the right (the selected notes, or all of them) |
| Another take on one part | The piano roll: A NEW IDEA FOR THIS PART |
| Edit the drums | The drum card's EDIT: a row for each drum |
| A hi-hat roll | The drum piano roll: select hits, CHOP > Into 16ths (a roll) or Into 32nds |
| Bring in a MIDI pattern (Groove Grabber, your DAW) | Drop the .mid on a card, a box on ARRANGE, or the piano roll (at the bar it should start) |
| Send a beat to Groove Grabber | Drag the drum piano roll's drag tag onto Groove Grabber's SAUCE page |
| One part of one section into your DAW | Drag its box on ARRANGE (or the piano roll's drag tag) |
| One part, the whole song | Drag the part's name on ARRANGE |
| The whole song into your DAW | ARRANGE: drag WHOLE SONG |
| Learn your style | MASTERCLASS |
| Play a card's sound from your MIDI keyboard | Highlight the card on SONG and play (the app: click the MIDI light to pick your keyboard first) |
| Record a part from your keyboard | The piano roll: RECORD (the red dot); METRONOME on for a count-in |
| Put notes in one at a time from your keyboard | The piano roll: STEP INPUT, then hold a key or chord; the arrows move the cursor |
| Tips for your own song | MASTERCLASS > COACH MY SONG (SHOW ME, FIX IT, UNDO, I MEANT THAT) |
| Name a kit's pads in Cubase | The drum card's MAKE A DRUM MAP: save the kit as a preset, drop it in, then load the .drm in MIDI > Drum Map Setup |
| Light or dark | Click the logo, or the sun / moon button |
