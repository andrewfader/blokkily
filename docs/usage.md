# Using Blokkily

A session contains the whole song: named patterns, tracks with their instruments
and mixer settings, and arrangement clips. A pattern such as VERSE or CHORUS
contains a separate part for each track. Selecting a track shows its part of
the open pattern; notes entered there belong to that track.

The tracker, piano roll and step grid edit the same underlying parts. A change
in one appears in the other two, the step inspector and playback. The code
calls a whole pattern a section, and each track's part a pattern.

Press F1 or click HELP (beside the ? above the editors) for
a guided tour: Blokkily, the mascot, points out each part of the window in turn.
The tour leaves on DONE, CANCEL, Escape or a second press of HELP, and the
window stays playable while it runs. CLEAR in the transport bar empties the
session to one blank pattern and track, keeping the metronome settings. It is
one undo step, so UNDO brings everything back, including each plugin's sound.

The hint line along the foot of the window says what the pointer rests on: a
button's job and its key, or the gestures of the editor under it, such as
"SHIFT+CLICK lengthens" over the arrangement. Holding Shift, Ctrl or Alt
lights the gestures that use that key and dims the rest, so what a click will
do can be read before it is made. While a fader, pan, send or other dial is
dragged, the right end of the line reads its value as the strip shows it.
Resting, it points at Ctrl+/, the list of every key. WINDOW · HINT LINE in
SETTINGS turns it off, which gives its room to the editors and brings the
buttons' tooltips back. See [the scenarios](../features/hint_line.feature).

## Editing patterns

Use the view switcher to focus one editor or show them all. Notes entered in any
editor are auditioned through the running engine, whether the transport is
stopped or playing. Editing during playback keeps the playhead in place. If you
erase a sounding note, the engine releases it.

SWING beside the pattern length delays the even sixteenths when they play,
from 0% (straight) to 100% (half a sixteenth late). 67% is a 40-tick delay,
close to a triplet shuffle. The editors keep the straight grid. Click +/−, or
scroll the control; hold Shift to jump by 25%. It sets every track's part of
the pattern; hold Ctrl to swing only the selected track's, and the readout is
marked with * while the tracks differ. The change is one undo step and is
saved with the pattern.

The step inspector edits transposition, velocity, micro-timing, probability,
ratchets, loop conditions and parameter locks. Locks have an
automation/modulation switch: automation sets a parameter's value, while
modulation offsets it. Both can apply to the same parameter.

On a chord step the inspector also sets its voicing. INV ▲ lifts the lowest
voice an octave and ▼ INV drops the highest one. The chord's voices change in
the pattern itself, so the tracker and piano roll show the inversion you hear.
STRUM delays each voice after the one below it by 0 to 60 ticks (up to half a
step). Each click, and each drag of the dial, is one undo step. See
[the voicing scenarios](../features/chord_voicing.feature).

### Step grid

Click a step to toggle it, or drag across steps to paint them: the press
decides the stroke, so a drag that starts on a dark step lights every step it
crosses and one that starts on a lit step clears them. Right-click or
right-drag erases, as it does in the arrangement, the roll and the tracker.
Only the first step a stroke lights is heard, and one undo takes the whole
stroke back. New steps use the tracker's entry octave. The rows of the track
list above the grid paint the same way, each on its own track's part.
Shift-click selects a step for the inspector without toggling it, and
Ctrl-click moves the playhead to that step; on a row of the track list both
first select that row's track. A stroke stays on the pattern it began on: if
the song moves on to another pattern while the button is held, as FOLLOW does
during playback, the rest of the drag paints nothing. See
[the step painting scenarios](../features/step_painting.feature).

### Tracker

The tracker shows the section's instrument tracks side by side. Tab and
Shift+Tab select the next or previous channel, and long patterns scroll
vertically.

Click or drag in the note column to enter notes. Type ZSXDCVGBHNJM for one octave
and use the two keyboard rows above for the next. The entry octave is shown on
screen; Ctrl+Left and Ctrl+Right change it. Backspace or Delete clears a row.

The velocity column sets the row's velocity. Copying and pasting a step keeps
its locks and length.

### Piano roll

Click a pitch lane to write a note in the column under the pointer. Drag across
lanes to draw a phrase. Drag a note's body to move it, or its right edge to
change its duration. The arrow buttons shift the pitch window by octaves,
covering MIDI keys 0–127.

Zoom with + and − (or Ctrl with the wheel, under the pointer): each step gets
wider, up to eight times, and the roll scrolls sideways. K− and K+ (or Alt with
the wheel) show fewer or more keys, an octave at the least and all 128 at the
most. Under the roll, the CTRL lane's VELOCITY shows each note's velocity as a
stalk on its step; drag across it to set the velocities of the notes you pass,
as one step of undo.

### Pattern and track management

DUP copies the open pattern into a new one. Right-click a pattern to rename,
duplicate, clear or delete it. Right-click a track to rename, mute, solo,
colour or delete it. Double-click either name to edit it. A track given a
COLOUR has its clips drawn in it and a bar of it on its header and its mixer
strip; Automatic draws it as before. The colour is saved with the song.

+TRK adds a track on the piano preset of the first SoundFont already assigned
in the session, or of an installed bank if none is assigned. Without an
available bank, the new track has no instrument. Renaming the track does not
change its preset.

The default instrument loader runs only when the session has no instruments.
It prefers an installed General MIDI SoundFont and falls back to the first
bank it finds. It picks each track's preset from its name:

| Name contains | Preset |
| --- | --- |
| DRUM, PERC or KIT | Percussion bank 128 |
| BASS | Program 33, fingered electric bass |
| PAD or STRING | Program 48, string ensemble |
| LEAD or SYNTH | Program 81, sawtooth lead |
| Anything else | Program 0, acoustic grand piano |

If any track already has an instrument, the loader leaves all tracks
alone, including empty ones. With no installed SoundFont, load an instrument
from the browser to hear notes.

QUANT in the pattern header moves every step of the open part onto the grid
it shows; a right click picks 1/16, 1/8 or 1/4, and Shift-click moves the
steps halfway there. HUMAN loosens every step's timing (up to 8 ticks) and
velocity (up to 0.08), differently each time. Each is one undo step. See
[the scenarios](../features/quantize_humanize.feature).

The ARP rows under MIDI OUT switch the selected track's arpeggiator. While it
is ON, the notes held on the track, whether written, launched or played,
sound one at a time on a grid of 1/4 to 1/32 (T for triplets): UP, DOWN,
UP/DN, in PLAYED order or at RANDOM, across 1 to 4 octaves, each held for
its gate (25 to 100% of a step). LATCH keeps the arpeggio going after the
keys are let go, until a new chord is played. It runs before the
instrument, so it works with any of them, and it plays in exports. See
[the scenarios](../features/arpeggiator.feature).

Several notes can be edited at once in the piano roll. Shift-click adds a
note to the notes chosen (or takes it away), Shift-drag from an empty place
draws a band that chooses the notes inside it, Ctrl+A chooses every note and
Ctrl+Shift+A every note not chosen. Shift-click a key of the roll's keyboard
to choose every note of that pitch (again to let them go); a key whose notes
are all chosen is washed amber. Escape lets the notes go.

What is chosen is what the note keys change, so while notes are chosen only
they are amber: the note under the cursor goes back to green. Dragging one chosen note moves
them all, Delete removes them, Shift+Up/Down (Ctrl for octaves) transposes
them, Alt+Left/Right nudges them a tick earlier or later, Alt+Up/Down makes
each a step longer or shorter, Ctrl+C / Ctrl+V copies them to the cursor's
step, and Ctrl+D repeats them straight after themselves, on the next beat,
choosing the copy so each press adds one more. Notes that start together are
one chord, so a nudge moves the chord as one. Copies that would run past the
end of the part or land on a note are left out; when none fits, a notice
says so. Each is one undo step. See
[the scenarios](../features/note_selection.feature).

The piano roll's CTRL lane also edits expression. NOTE PITCH, NOTE TIMBRE
and NOTE PRESS draw the selected note's own bend (-12 to +12 semitones),
timbre and pressure across its length; POLY draws one key's poly pressure
across the pattern (the selected note's key, or another with the arrows).
See [the scenarios](../features/note_expression_editing.feature).

## Arranging a song

The arrangement sits above the editors, with one lane per track and one cell
per bar. Patterns can have different lengths.

| Action | Result |
| --- | --- |
| Click an empty bar | Place the open pattern's parts on all tracks with room for them |
| Ctrl-click an empty bar | Place only that track's part of the open pattern |
| Click a filled clip | Open its pattern, select its track and seek to the clicked bar |
| Right-click a clip | Remove only that track's clip |
| Shift-click a filled bar | Set that clip's repeat count so it ends at the clicked bar |
| Shift-click an empty bar | Extend the preceding clip on that lane to cover the clicked bar |
| Alt-click an empty bar | Move the clip under the playhead on that lane to the clicked bar |
| Drag a clip along its lane | Move it to where it is let go |
| Ctrl-drag a clip | Copy it to where it is let go |
| Click a clip, then Ctrl+C | Copy it; Ctrl+V pastes it at the playhead's bar on the selected track, as that track's part of the pattern |
| Click a clip, then Delete | Remove it. The click outlines the clip, and the editing keys act on it rather than on a step of its pattern |
| Click a clip, then Ctrl+D | Lay it out again straight after itself and choose the copy, so each press adds one more to the run. When the bars after it are taken, a notice says so |
| Click a clip, then Alt+Left / Alt+Right | Move it a bar earlier or later, unless another clip or the song's start is in the way |
| Ctrl+E | Split the chosen clip at the playhead's bar (with no clip chosen, the clip under the playhead on the selected track). The pieces play exactly what the clip played, and the piece from the playhead on is chosen, so Delete then removes from there |
| Ctrl+J | Join the chosen clip to the clip of the same pattern that starts where it ends and goes on from where it stops, else to the one it continues: the pieces of a split (so Ctrl+E then Ctrl+J puts the clip back), or a run laid out by Ctrl+D. Anything else stays apart, and a notice says why |
| Ctrl+Shift+L | Loop the chosen clip's bars (with no clip chosen, the playhead's bar) and turn LOOP on; again to turn LOOP off |
| Click, Ctrl-click, Shift-click or Alt-click an empty bar | The clip that click placed, lengthened or moved is chosen, so Delete and Ctrl+D act on it next. A click that shapes nothing lets go of the chosen clip |
| Escape, or a click or key that moves the step cursor | Let go of the chosen clip, handing the keys back to the step. The playhead moving on, and opening another part as it goes, does not |
| Drag a track's name up or down | Move the track there (also Move up / Move down in its menu) |
| Drag the right edge of the track names | Size the list, remembered; double-click the edge for its first width |
| Drag the arrangement's bottom edge | Down makes every lane taller; up makes the frame shorter and the wheel scrolls the lanes. Remembered; double-click the edge for the lanes' first height |
| Click a track's name, then M, S or A | Mute, solo or arm it; the same key again takes it back. Up and Down walk to the track above or below and keep these keys, and F2 renames. Any other note typed, step moved with Left or Right, or click elsewhere makes M and S notes again |
| Right-click a track's name | Its menu, with Mute first |
| Click M beside an arrangement track's name | Toggle mute for that track while keeping the current selection |
| Click a bar number on the ruler | Locate the audio engine on that bar |

Shift-click uses whole pattern repeats, so a clip may end beyond the clicked
bar, and a clip repeats at most 64 times. Shift-clicking within a long clip
shortens it; a plain click only opens it. Resizing and moving clips
cannot overlap another clip on the same lane.

Where one clip starts straight after another, a dark seam marks the bar line,
so the two pieces of a split, or the clips of a Ctrl+D run, read as separate
clips. A split is one step of history, and so is a join; the two pieces of a
split are saved as two clips. Splitting is on Ctrl+E and joining on Ctrl+J
because hands that know other DAWs reach for them there. A take of a looped
recording does not join: its stack keeps its own comping (see
[Punch and comping](#punch-and-comping)).

The arrangement scrolls horizontally and has +/− zoom controls, so long songs
can keep usable bar widths. Each repetition of a clip advances its pattern's
loop count; probability and loop conditions work across the arrangement.

LOOP on the arrangement wraps playback from OUT back to IN, so a phrase can
be heard over and over without stopping. IN is the first bar of the loop; OUT
is the bar it wraps at. Click IN or OUT at the playhead, or Shift-click a bar
number for IN and Ctrl-click for OUT. Turning LOOP on with no region yet
loops the first four bars. Mixer moves still reach the running engine.
Export still renders the whole arrangement from its start; the bounce turns
the loop off for that pass and puts it back afterwards. The region is saved
with the song and is not undone.

The playhead reads the audio engine's position in bar.beat.sixteenth across the
whole song. The tempo lane supports steps and ramps. Meter edits on the ruler
keep clips on their bar numbers. Drag or scroll the tempo to change it, hold
Shift for tenths, or double-click to type a value.

## Playing with tunings and scales

Below the editors, choose the session's tuning, scale and root, then select a
piano, isomorphic grid, fretboard or chord-pad surface. Auto-scale snaps a played
key to a note in the scale.

Tunings are stored in cents. They include equal divisions of any period,
rational and historical tunings, and Scala-style lists. Notes and individual
chord voices carry a twelve-tone key plus a retune offset, so CLAP, VST3 and
SoundFont instruments receive the intended microtonal pitch. Every editor names
notes in the song's tuning.

Playing a surface auditions the selected track's instrument. With the song
stopped a key also writes the selected pattern step (WRITING STEP; AUDITION
ONLY turns that off), or, with recording armed, joins the step beside the
notes it already holds. While the song plays, a key is only heard unless
recording is on, when it is captured into the take where it was played. A key
sounds on press and is released when you let go, including with the
transport stopped.

After a key is played it is ringed amber, the next note of the scale above
it is ringed blue (breathing) and the one after that violet, so a hand
grooving up the scale sees where it is and what to press next (past the top
the rings wrap to the lowest keys in the scale). While the song plays, the keys the
open pattern sounds light up, and with BEAT FLASH on under NOTE FX in
SETTINGS (off as it ships) the surface flashes faintly on every beat. NOTE FX
in SETTINGS draws a burst over every key played: fire, lightning, water, a
tornado or an 8-bit star, with knobs for how many particles, how far they
reach and how long they last.

The isomorphic grid has seven layouts:

- Wicki-Hayden, Bosanquet, harmonic table and B-system accordion on hexagonal tiles.
- Jankó, fourths and major thirds on square tiles.

Each layout uses cents per step, so its fingering follows the song's tuning.
Surfaces can run across the window or down it. Rotating one by a quarter turn
moves its keys without changing notes or pitches. If keys would become too
small to play, the surface scrolls instead of shrinking further.

Fretboards offer nine string tunings. Chord pads label harmonies by numeral and
show a row for each inversion.

## Instruments and the plugin browser

The browser scans standard CLAP and VST3 locations and labels each result by
format. It also lists Sampler and Drum Sampler, which support keyed zones,
loops, envelopes, kit pads and slicing. SoundFont instruments load SF2/SF3
banks and let you choose presets. CLAP and VST3 plugins provide stereo ports and
can open native editor windows; see the [display restrictions](limitations.md#plugin-windows).

The scan runs in a helper process while you work. A thin blue strip along the
bottom of the transport bar fills as it goes, and runs a moving block while
audio is being imported or warped. Plugins the last scan already described are
listed at once.

Opening a song, starting a new one, or loading an instrument or effect that
takes more than a quarter of a second covers the window with a card. The card
names what is loading, shows a bar filled as far as it has got, and names each
instrument as it loads ("FUZZBOI · 5 OF 16"). Clicks, keys and agents' MCP
requests wait until it is done.

Ctrl+F focuses the browser's search field. Search matches letters in order
across a name, maker or format: "fbs" finds "Fat Bass". Use the arrow keys to
select a result and Return to load it. Escape clears the filter.

MULTI in the sampler panel imports a multi-sampled instrument: pick every
file at once and each is placed by its name (Piano_C#3_v2.wav: key C#3,
velocity layer 2; pp, mf, ff work too). EDIT opens the zone map (keys
across, velocities up; click a box to edit that zone), the zone's VEL range,
and its waveform, where START, END and the loop markers are dragged. Double-click
the waveform to zoom in on that point and right double-click to zoom out;
Ctrl and the wheel zoom around the pointer, Shift and the wheel move along
the file. See
[the scenarios](../features/sampler_editing.feature).

LV2 plugins are found in `$LV2_PATH`, `~/.lv2`, `/usr/local/lib/lv2` and
`/usr/lib/lv2` and listed with an LV2 badge; they play and are saved like any
other plugin. See [the LV2 scenarios](../features/lv2_hosting.feature).

## MIDI input and recording

The MIDI IN panel on the left chooses the controller. Its light flashes on
each incoming key. A controller plays the selected track's instrument while
stopped or playing. Its keys map to degrees of the song's tuning and scale, as
on the on-screen piano.

Each track's R button arms notes and audio. Its input controls choose MIDI
channels or audio-device inputs and monitoring (see
[Audio recording](#audio-recording)). With no track armed, the
selected track records. The on-screen keyboards and tracker can also record
while the song plays.

During recording, notes go into the pattern under the playhead. They land on
the nearest step, keep their timing offset as micro-timing, and last as long as
the key was held. Notes on the same step become a chord; each voice keeps its
own velocity and length. Recording uses the position at which the engine heard
the input. One take is one undo step, shared by its notes, automation and audio.
A bounce does not hear or record live MIDI input.

Pitch wheel, control changes and pressure reach the track's instrument on the
controller's channel. SoundFont, VST3, CLAP and the sampler follow the wheel;
SoundFonts also accept poly pressure. The sustain pedal holds released keys at
the input for every instrument.

Recorded wheel, controller, channel-pressure and poly-pressure movements become
pattern controller events. Poly pressure follows the key sent by the song's
tuning. Events are saved with the project, played at their sample offsets,
chased when the playhead jumps and exported as heard.

The controller lane below the piano roll shows one controller at a time. Its
picker offers BEND, MOD, EXPR, any numbered CC or PRESSURE. Drag to draw a
stroke, drag a point to move it, or right-click to erase it. Each gesture is one
undo step and reaches playback on the next block.

Played notes and controllers keep their timing to the sample. Each message is
stamped as it arrives and placed at the matching sample of the next audio
block, so what you play is heard, and recorded, one block late but without
jitter. See [the timing scenarios](../features/midi_timing.feature).

For MPE, enable MPE on the MIDI IN panel or let the keyboard send its
configuration message. MPE reads the lower zone (notes on channels 2-16);
click UPPER beside it for a keyboard set to the upper zone (channels 1-15). Each note's bend, CC 74 and pressure affect that note
alone and are recorded with it. Playback uses CLAP note expressions or a
per-note channel for SoundFont and VST3. See
[the continuous MIDI scenarios](../features/continuous_midi.feature) and
[format-specific limits](limitations.md#midi-and-mpe).

CLICK follows the tempo and meter. CI counts in up to four bars without moving
the song. Exports exclude the click unless + CLICK is enabled.

## Audio recording

Any track can record from the audio device's inputs into audio clips. On its
mixer strip, the input chip below R says what the track records. A click steps
it from MIDI through the inputs, each pair followed by its two inputs alone
(IN 1-2, IN 1, IN 2, IN 3-4 and so on), and a right click steps back. The
monitor chip beside it says when the input is heard through the track:

| Chip | Input heard |
| --- | --- |
| MON AUTO | while the track is armed, even with the song stopped |
| MON | always, armed or not |
| MON OFF | never |

The chip lights while the input is actually heard. A monitored input follows
the track's pan and mute; a mono input is heard on both sides. A bounce or
export never hears it.

To record a take:

1. Choose the input and arm the track with R. With no track armed, the
   selected audio track records.
2. Press the transport's record button (Ctrl+R): on a stopped song it arms
   recording and starts playing, after the count-in if one is set. While the
   song plays it arms or disarms; pressed again on a stopped song it disarms.
3. Press Stop. The take becomes a clip on the track.

The clip is placed where you heard the song, not where the input received it.
It is moved earlier by the device's round trip, the plugin latency on the way
out, and the song's record offset: the OFFSET row in the left rail, shown while a
track records audio input, in samples, for a device that reports its round
trip wrongly. The offset is saved with
the song but is not a step of history. With PUNCH, only what
is played between IN and OUT is kept. With LOOP, each pass is a take of the
same bars (see [Punch and comping](#punch-and-comping)). The audio clips and
the notes of one pass are one undo step. The status line reports the takes
recorded, and any input frames dropped when the disk could not keep up.
Dropping frames splits the take rather than stalling playback.

Takes are WAV files, one per track, holding the chosen inputs exactly as
played. Before the first save they are written to a temporary folder of the
session's own. Saving moves them into `<project>.audio/` beside the project.

The device opens duplex only while some track takes audio input. If the server
refuses inputs it plays output only, and nothing is recorded. See
[the scenarios](../features/audio_input.feature).

To record what Blokkily itself plays, use RESAMPLE or STEM (see
[Export, resampling and stems](#export-resampling-and-stems)).

## Exporting

BOUNCE (Ctrl+Shift+R) writes the whole arrangement through the playback engine.
Bouncing moved from Ctrl+E to Ctrl+Shift+R, the key other DAWs export audio
with, because Ctrl+E now splits the chosen clip as it does elsewhere. A stale
Ctrl+E makes a split, which sounds the same and undoes in one step. The
WAV / MP3 / OGG chips choose the file type; 16, 24 and F32 set a WAV's depth
and are out of play for MP3 and Ogg Vorbis, which are encoded at high VBR
quality. A file name ending in `.mp3` or `.ogg` is encoded as such whichever
chip is lit. DITHER (on unless turned off) adds TPDF dither when a WAV is
written at 16 or 24 bits, so quiet fades and tails keep their sound rather
than breaking up; the same mix still writes the same bytes. See
[the dither scenarios](../features/dither.feature). LOOP ONLY, while the
arrangement has a loop, makes BOUNCE and STEMS write only its bars, IN to OUT,
each starting from silence as playback from IN does and keeping its tail. The
format, depth and DITHER are remembered between launches; LOOP ONLY is not:
WHOLE SONG is back at the next launch.

STEMS asks for a folder and writes every track, then every return, as a file
of its own in the chosen type: `01 Lead.wav`, `02 Bass.wav`, ... Each is the
bus after its inserts, fader and pan, as long as the bounce and aligned with
it; with nothing on the master they add up to the bounce. A muted track's
stem is silent, and the click is never in a stem. The song is rendered once
for all of them, so a stem export takes about as long as one bounce.

SCOPE VIDEO renders an oscilloscope video in the manner of corrscope: a lane
for every track and a wide master lane beneath, each triggered so a steady
note stands still, with the master bounce as its sound. It is 1280 x 720 at
30 fps, H.264 and AAC in an `.mp4`, and needs `ffmpeg` on `PATH` (or
`BLOKKILY_FFMPEG` naming one). See
[the export scenarios](../features/export_formats.feature).

## Settings

SETTINGS, the gear beside HELP above the editors, opens what belongs to the
machine rather than to the song in the editors' place; a second press goes
back to the view it was opened from. Everything on it is remembered between
launches and none of it is saved with a song.

NOTE FX · STYLE picks the burst drawn over every key played on the
keyboard panel's surfaces (NONE, FIRE, LIGHTNING, WATER, TORNADO, STARMAN),
and the INTENSITY, SIZE and DECAY knobs set how many particles it has, how
far they reach and how long it lasts.

AUDIO · SYSTEM chooses the audio system: ALSA, PulseAudio, or
JACK - which is also how PipeWire is reached through its JACK interface, as
a client called Blokkily that any patchbay can route - or AUTO, as it ships,
which plays through PipeWire's JACK interface when a PipeWire or JACK server
answers, else PulseAudio where it has devices, else where RtAudio chooses. A Windows build offers WASAPI, DirectSound and ASIO, a Mac build
Core Audio; only the systems the build can open are listed.
`BLOKKILY_AUDIO_API=jack` (or `alsa`, `pulse`) overrides the choice for one
run. OUTPUT and INPUT choose the devices on that system (DEFAULT follows the
system's own default; REFRESH lists a device plugged in since), SAMPLE RATE
the rate the device is asked for and BUFFER its block size. Each change
reopens the device at once; the device can still answer with another rate,
and RUNNING shows what it actually gave. Under JACK the server sets the rate
and the block and the patchbay chooses the devices, so those are not asked
for. The input device is only opened while a track records audio input.

MIDI · CLOCK OUT and SYNC are the clock described under
[outboard gear](#outboard-gear-and-midi-clock) and
[following an external clock](#following-an-external-clock).

PLUGINS · ISOLATE (on where the platform allows it: Linux) runs
each CLAP, VST3 and LV2 plugin in a process of its own. A plugin that crashes
or hangs then costs only that process: its track goes silent, a red banner
above the editors names it, and RELOAD loads it again from the last state it
reported, while the song and every other plugin keep playing. The price is one
audio period of latency on each isolated plugin (512 samples at least), which
the mixer compensates so every track stays in time; a key played live is heard
that much later. An export waits for each plugin and is unchanged. Turn it off
to load plugins inside Blokkily, as before; switching reloads every plugin from
the state it has. See [the scenarios](../features/plugin_isolation.feature).

WINDOW · AUTO-HIDE lets the left bar (devices, plugins, project) and the right
bar (the mixer) tuck into a strip at the window's edge, which is how they
ship. A tucked-away bar comes back over the editors when the pointer rests on
its strip, when the strip is clicked, or with Ctrl+[ (left) and Ctrl+] (right);
passing over the edge on the way somewhere else does not bring it out. It
stays while the pointer is over it, while something in it has the keyboard
(the plugin search), while a press that began in it is still held, and while
a menu is open, and goes a moment after none of that is true. Ctrl+F brings
the left bar out with its search. Turned off, a bar is always docked. The
bars auto-hide at any window width as they ship; WINDOW · DOCK · WHEN WIDE
lets a window wide enough for both bars beside the editors dock them whether
or not they auto-hide.

WINDOW · HINT LINE · SHOW, on as it ships, keeps the hint line at the foot of
the window; off, the editors take its room and the buttons show tooltips.

PROJECT · AUTOSAVE says how often unsaved work is copied to the recovery folder
(and offered back after a crash): every 10 or 30 seconds (as it ships) or 2
minutes, or OFF, when a crash loses whatever was not saved. The choice takes
effect at once and is remembered.

WINDOW · LANGUAGE is ENGLISH, DEUTSCH, or SYSTEM, the desktop's own
language as it ships, in English where Blokkily has no translation. The
window's labels, menus, hints and the tour change at once; names a song gives
its patterns and tracks, plugin names, and messages that come from the engine
(the status lines, the audio device's name) stay as they are. Translations
live in `i18n/`: `cmake --build build --target update_translations` gathers
new strings into each `.ts` file, which Qt Linguist edits. See
[the scenarios](../features/language.feature).

WINDOW · THEME is DARK (as Blokkily ships), LIGHT - a white window whose
accents are deepened so text in them still reads - or SYSTEM, which follows
the desktop's light or dark preference as it changes.

The window's panels can be rearranged and sized. Each editor panel (the
arrangement, the editors, the keyboard, the inspector and the modulators) has
a grip of six dots in the margin to its left: drag it up or down to move the
panel. Drag the gap under the keyboard to size it (double-click the gap for
the height its keys want), and drag a bar's inner edge to widen it. Inside
the editors, the step grid and the tracker-and-roll row have grips of their
own (under the editors' grip) to swap their order, and the gap under the step
grid sizes it: drag it down for a taller grid, up for more tracker and roll
(double-click for the height it wants). A panel moved to the bottom is sized
by the gap above it instead, so the gap between two areas always sets where
they meet. The step grid's track list has an edge of its own under it: drag
it down to make every track's row taller, or up to show fewer (the list then
scrolls); the grid keeps its height. Double-click it for the rows' first
height. The
layout is remembered; LAYOUT · RESET puts everything back. See
[the settings scenarios](../features/audio_settings.feature) and
[the layout scenarios](../features/window_layout.feature).

## Audio system
The audio system is chosen in [SETTINGS](#settings).
On Linux Blokkily talks to JACK directly, so it plays at whatever block size
the server runs, which PipeWire changes whenever another application asks for
a different latency. See
[the scenarios](../features/audio_systems.feature).

## Following an external clock

EXT in the SYNC row of SETTINGS follows the MIDI clock arriving at the MIDI input:
Start plays from the top, Continue plays on, Stop stops, a song position
pointer moves the playhead, and the clock's tempo is the one the song plays
at (shown beside the chip). The song is kept on the clock's beat, not only at
its tempo: each tick is compared with where the song is heard, and the tempo
is trimmed by up to 2% to close the gap, so a long take never drifts away
from the drum machine; a song that starts out of step is moved onto the beat
once. The song's own tempo is kept and comes back when
EXT is turned off, and an export renders the song at it. See
[the scenarios](../features/midi_clock_input.feature).

## MIDI learn

Right-click a mixer strip and choose MIDI learn gain, pan, mute or solo,
then move a knob, fader or button on your controller: that controller now
moves the control. A macro card's LEARN chip does the same for the macro
(right-click it to forget), and since a macro can aim at any plugin
parameter, that is how a knob reaches a synth's cutoff. Escape cancels a
learn; Forget MIDI controls unbinds a strip. Bindings are saved with the
song. See [the scenarios](../features/midi_learn.feature).

## Outboard gear and MIDI clock

The MIDI OUT row under MIDI IN gives the selected track a MIDI output port in
place of an instrument, and a channel beside it. The track's notes, its
patterns' controller movements and keys played into it then go to that port on
that channel. Each one is timed to the sample it is heard on, so the gear plays
in time with the rest of the mix. Pick OFF to take the port away. The port and
channel are saved with the song, and each change is one undo step.

CLOCK OUT in SETTINGS sends MIDI clock to a port so a drum machine or sequencer follows the
song: Start when the song plays from its beginning, Song Position and Continue
when it plays from anywhere else or jumps, 24 pulses a beat on the song's tempo
map, and Stop when it stops. An export sends neither notes nor clock. The CLOCK
setting is the studio's, not the song's: the first Blokkily window remembers
it between launches and sends the clock there again once the port is listed.
Other windows open with the clock off, so the gear never follows two songs.

These are not the project panel's MIDI IN and MIDI OUT buttons, which import
and export Standard MIDI Files.

## MIDI file exchange

The project panel's MIDI IN / MIDI OUT buttons import and export Standard MIDI
Files. Export uses the playback scheduler to write arranged notes and
controllers, track names, tempo and meter. Tempo ramps become sixteenth-note
tempo steps.

Import accepts formats 0 and 1, splits channels into instrument parts and
appends four-bar sections as one undoable edit. It keeps the current song's
tempo and instruments; assign instruments to any additional tracks. Import
uses the recording grid: notes on one sixteenth form a chord with shared
timing, and durations are capped at the section length.

MIDI exchange omits plugin state, parameter automation, per-note expression,
audio clips and microtonal retuning. Use project files to back up a session.

## DAWproject exchange

DAWPROJ OUT, beside MIDI OUT, writes the song as a `.dawproject` that Bitwig
Studio, Studio One, Cubase and other hosts open. It carries what MIDI cannot:

- Each track's notes, controller movements, per-note expression and value
  step locks as the engine plays them, one clip per placement, named after
  its section. A retuned note carries its retune as a transpose expression.
- The mixer: volume, pan, mute, solo, sends, the returns and the master.
- The tempo map (ramps included), the meter changes and the automation lanes.
- Audio clips, with their files copied into the archive and warp markers
  that place the audio where it plays here.
- Each running plugin's state as the other host loads it: a CLAP plugin's
  state, a VST3's `.vstpreset`. Load the song's instruments before exporting.

The export's status lists what the format cannot carry: the scene launcher,
the arpeggiator (its notes are written as played into it), modulation step
locks, LFOs, macros and followers, clip gain and pitch shift, sidechain keys,
instrument outputs routed to other tracks, and SoundFont, sampler, LV2 and
built-in processors, which go as placeholder devices (Blokkily itself loads
them again from a file it wrote).

DAWPROJ IN opens a `.dawproject` from another host, or one Blokkily wrote, as a
new, unsaved session (unsaved work is asked about first). Each clip becomes a
section placed on its track; clips that share a name and a length share a
section, one part per track. Notes keep their timing, length, velocity,
retune and expression, and controller lanes come in with them. Instruments
and effects are found among the installed plugins (a CLAP plugin by its id, a
VST3 by its name) and get their saved states; Blokkily's own built-in effects
and placeholder devices come back as they were. The mixer, returns, sends and
the strip and parameter automation follow; audio files are unpacked beside the
session. The status lists anything left behind, such as a plugin that is not
installed here.

## Freezing a track

FRZ on a mixer strip renders the track's instrument and inserts to audio
and plays that instead, unloading them to save processing; the fader, pan,
sends, mute and solo still apply. FRZ again (or undo) brings them back as
they were. See [the scenarios](../features/track_freeze.feature).

## Punch and comping

PUNCH, beside LOOP, IN and OUT, records only what is played between IN and
OUT; with LOOP on too, each pass becomes a take of the same bars. Takes of
the same bars on a track are a stack: after a recording the last pass
plays and the others are kept, drawn faint beneath it. A clip's TAKE badge
(n/m) plays the next take instead. To build a comp, put the playhead where
one take should give way to another and press SPLIT: the selected track's
takes are cut there, and each side's badge chooses its own take. Choosing
and splitting undo like any edit.

MIDI recorded with LOOP on stacks the same way while TAKES (beside PUNCH) is
lit, as it is unless you switch it off: each pass becomes a take of its own
over the loop's bars, shown as TAKE n/m on the clip, and the last pass plays.
The pattern the passes were recorded over keeps playing under them, so a
take is an overdub you can choose; its badge plays the next pass, and SPLIT
cuts MIDI takes as it cuts audio ones. A take's pattern is kept with the song
but not listed among its patterns. With TAKES off, every pass merges into the
pattern played there, the way an overdub loop on a drum machine builds up. See
[the scenarios](../features/comping_and_punch.feature).

## Audio clips and files

+AUD imports WAV, FLAC or AIFF files as waveform clips with trim, fades and gain.
Overlapping clips sum. A clip's W control enables tempo following, a manual
stretch ratio or pitch shift. Rubber Band processes these changes on a worker;
the clip is silent until the rendition is ready.

Unwarped clips whose decoded size exceeds 128 MiB stream from disk by default.
`BLOKKILY_STREAM_THRESHOLD_BYTES` overrides the threshold. Streams are prepared
ahead of clip starts and song wraps and relocated when you seek. An underrun
fades out and back in to avoid a click. Export waits for streamed data on its
own thread, so it does not reproduce playback underruns. Warped clips and
sampler samples still decode into memory.

Imported files stay in their original locations. Recordings go into
`<project>.audio/`, or a temporary session folder before the first save.
COLLECT copies referenced clips and sampler samples into the saved project's
audio folder, deduplicates shared files and updates references as one undoable
edit. Save afterwards to persist the references. Original files are kept so
undo can still play them.

## Mixing and effects

The mixer on the right has one strip per track plus a master fader. Each track
owns its instrument and channel strip, with gain in decibels, constant-power
pan, mute, solo and a peak meter. Mixer changes reach the running engine
without rebuilding the graph or interrupting playback.

Every dial and fader, in the mixer, the sends, the inspector and the click
level, takes hold the same way. A press on the handle grabs it where it is,
so nudging a fader mid-playback never leaps the mix; a press on the travel
away from the handle jumps there, then drags on from that point. Shift-drag
moves at a tenth of the rate, and with Shift held a press never jumps; Shift
can come and go mid-drag without the value moving. A double-click puts the
default back (0 dB, centre, a send off, the click at -6 dB). Double-click a
dial's readout to type a value: `-6` or `-6 dB` for a gain (`-6,5` with a
decimal comma works, and `-inf` is silence), `L20`, `C` or `R35` for a pan
(a plain `-20` is L20 too). A value is typed in the units its
readout shows: `64` for a velocity of 64, `50` for a 50% chance, `250` for an
attack of 250 ms. Return applies it, Escape or a click elsewhere lets it go,
and the keys go back to the editors either way. A send at the bottom of its
travel reads off.
Each drag, reset or typed value is one step of history; a double-click on
the travel is one step too, the jump of its first click taken back with it.

The FX browser adds CLAP, VST3 or built-in inserts to a track, return or
master rack. The built-ins are EQ Three, Delay, Reverb, Compressor, Limiter,
Filter (resonant low-, high- or band-pass, MODE 0, 1 or 2, whose cutoff
glides so an LFO can sweep it), Saturation (tanh drive, anti-aliased),
Chorus, Flanger and Gate (with hold, hysteresis, a range for ducking rather
than shutting, and a sidechain key). The limiter belongs last on
the master: it keeps every peak, including those between samples, under its
ceiling (-1 dBTP unless set otherwise), and leaves quieter audio untouched;
GAIN drives the mix into it. Sends are post-fader and pre-pan.
Returns remain audible when a source track is soloed. Playback and export both
compensate plugin latency.

Each insert row shows the browser's effect name on its own line. E opens its
native window. A chooses a parameter to edit in the selected track's automation
lane. A plugin-window gesture is one undo step, including on return and master
inserts.

### Automation and modulation

Automation has OFF / READ / TOUCH / LATCH / WRITE modes. A step lock targets
the track's instrument, one of its insert effects, or an insert of a return or
the master (ON in the step inspector). Removing a parameter's last lock puts
it back where it was before it was locked, or where you last turned it in the
plugin's own window while it was locked. See
[the scenarios](../features/insert_locks.feature).

The MODULATION panel under the inspector adds:

- LFOs with sine, triangle, saws, square or random shapes. Set a rate in Hz, or
  enable SYNC for a note value from 1/16 to 4 bars that follows the tempo map; a bar is as long as the meter's bar.
  Each note value also comes as a triplet (1/8T) and dotted (1/8.).
- Macros, each with one 0..1 knob.
- Envelope followers, measured from a selected track after its inserts and
  before its fader.

+ TARGET routes a modulator to a parameter of the selected track's instrument
or inserts. Depth ranges from -100% to +100% of the parameter's range.
Modulation offsets the parameter's value and automation; it does not write
into a lane. Multiple modulators on one parameter add up. The engine sends
CLAP parameter modulation or its VST3 and built-in-effect equivalent.

Rates, shapes, depths and macros change live without recompilation. Modulators
and sidechain keys are saved and undone with the song and exported as heard.
During playback, an LFO's phase comes from song position. See
[modulation timing limits](limitations.md#modulation).

### Sidechains

The built-in compressor and CLAP/VST3 effects that declare a sidechain input
have a SIDECHAIN chip. For CLAP this is a non-main input port; for VST3 it is an
auxiliary input bus. Choose another track as the key source. The compressor
then listens to that key instead of the signal it compresses.

The key signal is taken after the source's inserts and before its fader, so a
muted or faded-down kick can still duck a bass. The engine renders the source
first and rejects self-routing or cycles of keys.

### Auxiliary instrument outputs

An instrument with extra CLAP output ports or VST3 auxiliary output buses gets a
+ OUT chip. Break out an output into its own mixer channel, such as "PAD AUX 1".
The channel has no instrument: it receives that output and renders after its
source. Its fader, pan, mute, solo, inserts, sends and automation work like
those of any other track. The output is heard only through this channel, not
also through the source track.

Soloing the source keeps its output channels audible; soloing a channel alone
plays only that channel. Output channels are saved and undone with the song
and exported as heard. Removing the source leaves its channels as plain tracks.

## Export, resampling and stems

The arrangement exports to 16-bit, 24-bit or 32-bit float WAVE through the same
engine as playback. Float files preserve the rendered samples; 16-bit and
24-bit files round them to the chosen precision and clip levels above full
scale. Export is the mix you hear when you play the arrangement from its start:
before the bounce, the engine resets instruments, effects, LFOs and followers
to rest. A live pass can differ where state carried over from earlier
playback, such as an LFO's phase or a plugin that does not fully reset.

An export renders as fast as its plugins allow, which can be slower than real
time for a song full of heavy synths. While it runs, a card shows how much of
the song is written ("1:23 OF 3:10"); STEM shows the same card. The file is
the same whether or not the card was shown.

RESAMPLE in a rack arms its track, return or master output for the next
recording pass. Arm the transport's record button and press Play. When the pass
ends, the output is written off the audio thread into a new audio track. The
destination cannot feed back into its recording. The master tap excludes the
guide click.

STEM bounces a rack through the same engine into a new audio clip and can mute
its source. Both STEM and RESAMPLE compensate latency up to the selected tap.
When a master bounce replaces muted sources, it also bypasses the old master
inserts and resets the master fader to avoid processing the mix twice. Undo
restores these changes.

Stems are bus taps:

| Tap | Contents |
| --- | --- |
| Track | Inserts and stereo fader/pan, excluding send returns |
| Return | Sends and return processing |
| Master | The complete mix |

Bounce returns as well as tracks to reconstruct the signal before master
processing. A nonlinear master effect cannot be distributed among independent
stems. Muting a source also stops its sends; bounce returns separately if you
need to keep them. See [output-recording limits](limitations.md#output-recording).

## Scene launcher

The LAUNCH view has scenes down the rows and tracks across the columns. Each
cell refers to one of the song's patterns, shared with the pattern editors.

Click an empty cell to put the open pattern in it. Click a filled cell to
launch it on that track. Cell quantization can be none, a sixteenth, a beat,
one, two or four bars. A scene's chip launches the whole row at the grid's
quantization.

A cell can play a set number of loops and then stop, move to the next,
previous, first or last cell, choose randomly, or repeat. Launches, stops,
loop turns and follow actions occur at the exact sample of their boundary.
A launched track plays its cell instead of its arrangement until the transport
stops.

Right-click a scene's chip for its row. TEMPO gives the scene a tempo of its
own, and SONG takes it off again. Launching the scene plays at that tempo
until STOP ALL or the transport stops. The song's own tempo map stays as it
is, and an export still renders the song at it. A followed MIDI clock wins
over a scene's tempo. See [the scenarios](../features/scene_tempo.feature).

With REC ARRANGEMENT enabled, each stretch played from a cell becomes clips
when it ends, as one undo step. Those clips replay the performed pattern
sequence through the arrangement engine and can be exported. Printing over a
longer clip splits it and keeps the portion after the take.

Adding or removing a track or changing an instrument during a jam rebuilds the
engine without stopping the jam. Launched cells stay in phase and the playhead
stays in place. If a launch queue is full, the launch is refused with a status
message. The status line also reports takes lost to a full take queue. The
grid is saved with the song. Export renders the arrangement, so print a live
performance into it before exporting.

## Saving and undo

Projects save all named patterns, including chords, locks, ratchets,
microtiming and loop conditions; tracks, channel strips and clips; and the
opaque state of every CLAP, VST3 and SoundFont instrument and effect.

Ctrl+S saves to the current project file. Ctrl+Shift+S asks for a new file. A dot
in the window title marks unsaved changes. Opening a file, starting a new
session or closing the window asks before discarding unsaved work.

While a song has unsaved changes it is copied aside every 30 seconds. If
Blokkily crashes, is killed or loses power, the next launch offers the song
back: RECOVER opens it as it was, unsaved, as the project it came from (so
Ctrl+S saves it there); DISCARD lets it go. Saving, opening or starting a
song, or closing normally, removes the copy. Copies live in Blokkily's data
folder (`~/.local/share/Blokkily/Blokkily/recovery` on Linux), or in
`BLOKKILY_RECOVERY_DIR`; `BLOKKILY_AUTOSAVE_MS` changes the interval.
Recordings of a song never saved stay in their temporary folder, which the
system may clear on reboot. See [the scenarios](../features/autosave.feature).

`blokkily song.blok` opens that project at launch, and so does
double-clicking a `.blok` in GNOME Files, COSMIC Files or any file manager
that follows the freedesktop standards. Installing puts the desktop entry in
`share/applications` and the project type in `share/mime/packages`; for an
install into `~/.local`, run
`update-mime-database ~/.local/share/mime` and
`update-desktop-database ~/.local/share/applications` once afterwards (a
package does this itself). A file that cannot be read leaves a new song open
and says so on the project card. While Blokkily runs, a file opened this way
goes to the window already open. That window opens it itself only while it
holds nothing yet (an untitled song with no changes) or already holds that
file, and comes forward; otherwise the file opens in a new window beside it.
`blokkily --new-window song.blok` always opens one of its own. See
[the scenarios](../features/open_from_desktop.feature).

Several songs can be open at once, each in its own window. + WINDOW on the
project rail (Ctrl+Shift+N) opens an empty one; OPEN NEW (Ctrl+Shift+O)
asks for a project and opens it in a new window, leaving this one as it is.
Each window is a process of its own, with its own audio stream, undo history
and autosave, so closing or crashing one leaves the others playing. A song
is open in one window at a time: opening it again, from OPEN NEW or the
desktop, brings forward the window that holds it. One window serves MCP at a
time; when it closes, another open window takes over within moments and the
agent's bridge carries on there. Two windows started after a crash never
recover the same copy: the first to press RECOVER takes it. See [the scenarios](../features/multiple_windows.feature).

Ctrl+Z undoes and Ctrl+Shift+Z or Ctrl+Y redoes edits to steps, strokes, clips,
tracks, patterns, faders and tuning. A phrase-drawing or fader drag is one undo
step, rather than one per pointer movement. Resting the pointer on UNDO or
REDO says which step it would take ("Undo · Track renamed TWO"), and each undo
or redo leaves a short notice naming what came back ("Undid · Song cleared");
a run of undos leaves one notice, naming the last step taken back. See [the
scenarios](../features/undo_history.feature).

## Packages

Installing also puts AppStream metadata in
`share/metainfo/dev.blokkily.Blokkily.metainfo.xml`, for software centres.
`packaging/appimage/build-appimage.sh <release-build-dir> [output-dir]`
installs a Release build into an AppDir and bundles it with linuxdeploy and
its Qt plugin, which it downloads once into `~/.cache/blokkily-appimage`. The
result is `Blokkily-<version>-<arch>.AppImage`. It carries Qt and the
libraries Blokkily links, and still uses the plugins, SoundFonts and audio
server of the machine it runs on. To build the Flatpak, run
`flatpak-builder --user --install build-flatpak packaging/flatpak/dev.blokkily.Blokkily.json`.
It runs on the KDE 6.8 runtime and may reach the audio server, MIDI devices
and the usual plugin and SoundFont folders. The suite checks that the
metadata, manifest and script agree with the build, but it does not build
either package. See [the scenarios](../features/packaging.feature).

## Versions and notes

VERSIONS (VERS when the window is narrow) lists the versions of the song saved
along the way, newest first. Type a name and press SAVE VERSION, or leave the
name empty for VERSION 1, VERSION 2 and so on. A version keeps the whole song,
with what every plugin sounds like. RESTORE puts one in the song's place as a
single undo step, so UNDO brings back the song it replaced. It also keeps the
song it replaces as a version named BEFORE <version>, unless that song is
already saved as one, so a restore never loses work even after the session
is closed. Each row says what its version holds and how it differs from the
song now in tempo, tracks, patterns and note count. RENAME (or a double-click
on the name) edits it in place. Saving, restoring and deleting versions is
never undone itself. DELETE asks again (SURE?) before it removes a version.
Versions are saved in the project file.

NOTES holds free text about the song: lyrics, ideas, what to try next. It is
saved with the song, and each burst of typing is one undo step. Escape returns
the keyboard to the editors.

## Keyboard shortcuts

The keys sheet (Ctrl+/, or the ? beside HELP) lists the same keys, and its
search finds one by its name or by what it does. While a text field has
focus, typing a search or name does not trigger editing or transport
shortcuts. bdd_window_layout checks that this table, the sheet and the keys the
window answers agree.

### Transport

| Keys | Action |
| --- | --- |
| Space | Play or stop |
| Return or Home | Go to the start of the song |
| Ctrl+R | Record: arm and play; again to disarm |

### Writing notes

| Keys | Action |
| --- | --- |
| Z S X D C V G B H N J M | Write a note of the lower octave on the step, and move down |
| Q 2 W 3 E R 5 T 6 Y 7 U I | Write a note of the upper octave on the step, and move down |
| Ctrl+← / → | Move the octave the note keys write in |
| Tab / Shift+Tab | Write on the next / previous track's channel |

### Steps and tracker

| Keys | Action |
| --- | --- |
| Arrow keys | Move the step cursor |
| Shift/Ctrl+↑↓ | Transpose the chosen notes, or the step, by a semitone / an octave |
| Backspace or Delete | Remove the chosen clip or notes, or clear the row |
| Insert / Shift+Backspace | Push later rows down / pull them up |
| Alt+↑↓ | Make the chosen notes, or the step, a step longer / shorter |
| Alt+← / → | Nudge the chosen notes or the step a tick, or move the chosen clip a bar |
| Ctrl+C / Ctrl+V | Copy / paste what was chosen last: a clip, notes or the step |
| Ctrl+D | Repeat what was chosen last after itself: the step, the notes or the clip |
| Ctrl+1..0, Ctrl+Shift+1..6 | Toggle steps 1 to 16 |

### Chosen notes

| Keys | Action |
| --- | --- |
| Ctrl+A / Ctrl+Shift+A | Choose every note / the rest |
| Escape | Let go of the chosen clip or notes, or stop MIDI learn |

### Clips

| Keys | Action |
| --- | --- |
| Ctrl+E | Split the chosen clip, or the one under the playhead, at the playhead |
| Ctrl+J | Join the chosen clip to the piece it continues or that continues it |
| Ctrl+Shift+L | Loop the chosen clip, or the playhead's bar; again to stop |

### Tracks

| Keys | Action |
| --- | --- |
| Ctrl+T | New instrument track |
| Ctrl+M | Mute the selected track |
| Ctrl+L | Solo the selected track |

### Track name

After a click on a track's name:

| Keys | Action |
| --- | --- |
| M | Mute that track |
| S | Solo that track |
| A | Arm that track to record |
| ↑ / ↓ | Walk to the track above / below, keeping these keys |
| F2 | Rename that track |
| Escape | Give these keys back to the notes |

### Views

| Keys | Action |
| --- | --- |
| Alt+1..9 | 1 everything, 2 step grid, 3 tracker, 4 piano roll, 5 score, 6 keyboards, 7 scene launcher, 8 versions, 9 song notes |
| Ctrl+, | SETTINGS; again to go back |

### Mouse

| Keys | Action |
| --- | --- |
| Click or drag steps | Paint them; from a lit step, clear them |
| Right-drag steps | Erase them |
| Shift-click a note | Choose it in the piano roll, or let it go |
| Shift-click a key | Choose every note of that pitch |
| Click an empty bar | Place the open pattern on every track; Ctrl-click on one |
| Drag a clip | Move it; with Ctrl, copy it |
| Double-click a name | Rename the track or pattern |
| Right-click a name | Open the track's or pattern's menu |

### Dials and faders

| Keys | Action |
| --- | --- |
| Drag the handle | Move it from where it is, without a jump |
| Shift-drag | Move it finely, at a tenth; Shift may come and go mid-drag |
| Double-click | Put it back to its default (0 dB, centre, send off) |
| Double-click a readout | Type a value: Return applies it, Escape lets it go |

### File

| Keys | Action |
| --- | --- |
| Ctrl+S / Ctrl+Shift+S | Save / save to a new file |
| Ctrl+N / Ctrl+O | New session / open a project |
| Ctrl+Shift+N / Ctrl+Shift+O | New window / open in a new window |
| Ctrl+Shift+R | Bounce the arrangement to disk (it was Ctrl+E, which now splits) |
| Ctrl+Z / Ctrl+Shift+Z or Ctrl+Y | Undo / redo |
| Ctrl+H | Every step of history, branches too |

### Window

| Keys | Action |
| --- | --- |
| Ctrl+[ / Ctrl+] | Bring the left / right bar out, or send it back |
| Ctrl+F | Search the plugin browser |
| Ctrl+K | Ask the assistant |
| Escape in a field | Hand the keyboard back to the editors |
| F1 | Start the guided tour; during it, ask a question |
| Ctrl+/ | Show or hide these keys |

## Composition assistant

The prompt bar above the editors asks an LLM to write into the open pattern.
For example, try "a minor pentatonic ascending" or "offbeat hats". The default
backend is a local Ollama model. Gemini, MiniMax, ChatGPT, OpenRouter and
Claude are also available with their API keys.

Replies are parsed and clamped like other input and shown as proposals. Nothing
changes in the song until you click Apply. Each generation is one undo step.
The assistant runs on the GUI thread only; it never calls an LLM from the audio
thread.

See the [assistant reference](llm-assistant.md) for the wire dialect, backends
and the network-free `bdd_llm_assistant` verification gate.

## Screenshot session

The [README screenshot](../README.md) is the rendered `bdd_session_everything`
session. Its song includes a tempo ramp, a 7/8 bar, keyed and sliced samplers,
CLAP, VST3 and SoundFont instruments, a warped audio clip, built-in and
CLAP/VST3 effects, a return/send bus, gain and effect automation, a count-in,
and two armed tracks receiving deterministic MIDI input. See
[verification](verification.md) for the scenario and its artifacts.

## Scores and lyrics

The SCORE view draws a playhead on the staff where the song is in the open
part, and keeps it in view as the song plays or when the playhead jumps.

The SCORE view (the SCORE chip in the view switcher) draws the open part as
staff notation in its clef, key and meter, which the view's pickers and CHANT
set for the song. FULL shows the full score instead: every track's part of
the open section on a staff of its own, named and in its own clef, lined up
so what sounds together is drawn together; the selected track's staff is the
one you write on (in the accent colour), and pressing another staff selects
its track. Type the part's lyrics in its LYRICS field the way they are
sung - `A-ma-zing grace`, one syllable per note in time order, `_` to hold a
syllable over another note - in any script, Hebrew included; ENTER lays them
on the notes as one step of undo.

Write notes on the staff itself. Pick a value in the NOTE row (whole to
sixteenth, DOT for dotted) and click where the note goes: its line or space
gives the pitch, with the key signature's sharp or flat, and the click's
place in the bar gives the time, to the nearest sixteenth. A click
where a note already sounds adds a chord tone. A click on a notehead selects
it, drawn in the accent colour: Up and Down move it a line or space, Shift
an octave, the sharp and flat chips raise or lower it a semitone, Delete or
DEL removes it, Escape lets it go. Each is one step of undo, and the notes
are the pattern's own, so the step grid, tracker and piano roll show them.

SCORE IN, in the SCORE view's header, brings a MusicXML score (`.musicxml` or `.xml`, from MuseScore,
Dorico, Sibelius or Finale) into the song as a section of its own, with a track
per staff named after its part, its notes, lyrics, clefs, key and meter, placed
after the arrangement. A song with no notes in it yet also takes the score's
meter and tempo. The new tracks play on the song's first instrument, or the
default sound. SCORE OUT, beside it, writes the whole song as a MusicXML score, a part per
track, and reads the file back: the export status says whether it plays back
the same (it differs only where a part holds what notation cannot say, such as
timing off the 128th-note grid), and names what a score cannot hold: tempo
changes after the first tempo, and recorded audio. A song that already has
recorded audio keeps its tracks when a score comes in; the score gets new ones
after the recording.
