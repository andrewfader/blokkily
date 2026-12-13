#!/usr/bin/env python3
"""Writes the German translation into i18n/blokkily_de.ts.

lupdate gathers the window's strings into the .ts file (`cmake --build build
--target update_translations`); this fills each one it knows. A string with
no entry here stays unfinished and reads in English. Labels on chips stay
about as long as the English, so they fit where the English fits.
"""
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

DE = {
    "Mute %1": "%1 stummschalten",
    # What a step of history changed (UNDO, REDO and the HISTORY panel)
    "Start": "Start", "Song cleared": "Song geleert",
    "Undid · %1": "Zurückgenommen · %1", "Redid · %1": "Wiederholt · %1",
    "Clip split": "Clip geteilt", "Clip placed": "Clip gesetzt", "Clips joined": "Clips verbunden",
    "Clip removed": "Clip entfernt", "Clip moved": "Clip verschoben",
    "Clip lengthened": "Clip verlängert", "Clip shortened": "Clip gekürzt",
    "%1 instrument changed": "Instrument von %1 geändert",
    "%1 effect added": "Effekt auf %1 hinzugefügt", "%1 effect removed": "Effekt von %1 entfernt",
    "%1 effect changed": "Effekt von %1 geändert", "%1 mix changed": "Mix von %1 geändert",
    "%1 send changed": "Send von %1 geändert", "%1 arpeggiator changed": "Arpeggiator von %1 geändert",
    "%1 colour changed": "Farbe von %1 geändert", "%1 automation edited": "Automation von %1 bearbeitet",
    "%1 automation mode changed": "Automationsmodus von %1 geändert",
    "%1 frozen": "%1 eingefroren", "%1 unfrozen": "%1 aufgetaut", "%1 output changed": "Ausgang von %1 geändert",
    "Track added": "Spur hinzugefügt", "Track deleted": "Spur gelöscht", "Tracks reordered": "Spuren umsortiert",
    "Track renamed %1": "Spur umbenannt in %1",
    "Pattern added": "Pattern hinzugefügt", "Pattern deleted": "Pattern gelöscht",
    "Pattern renamed %1": "Pattern umbenannt in %1", "Pattern length changed": "Patternlänge geändert",
    "Note added": "Note hinzugefügt", "%1 notes added": "%1 Noten hinzugefügt",
    "Note removed": "Note entfernt", "%1 notes removed": "%1 Noten entfernt", "Notes edited": "Noten bearbeitet",
    "Meter changed": "Taktart geändert", "Tempo changed": "Tempo geändert", "Swing changed": "Swing geändert",
    "Audio clip edited": "Audioclip bearbeitet", "Master level changed": "Master-Pegel geändert",
    "Return tracks changed": "Return-Spuren geändert", "Master effects changed": "Master-Effekte geändert",
    "Key or meter of %1 changed": "Tonart oder Taktart von %1 geändert",
    "Tuning or scale changed": "Stimmung oder Skala geändert", "Modulation changed": "Modulation geändert",
    "Scenes changed": "Szenen geändert", "Controller mapping changed": "Controller-Zuordnung geändert",
    "Song notes edited": "Songnotizen bearbeitet",
    "says what the pointer rests on, and lights what Shift, Ctrl or Alt does there; off, Ctrl+/ lists every gesture":
        "sagt, worauf der Zeiger ruht, und zeigt, was Umschalt, Strg oder Alt dort tun; aus: Strg+/ listet jede Geste",
    # Arrangement and clips
    "ARRANGEMENT": "ARRANGEMENT",
    "No room after this clip on %1": "Kein Platz hinter diesem Clip auf %1",
    "No room to repeat the chosen notes in this part":
        "In diesem Part ist kein Platz, die gewählten Noten zu wiederholen",
    "The playhead is not inside a clip on %1": "Die Abspielposition liegt in keinem Clip auf %1",
    "The playhead is not inside the chosen clip": "Die Abspielposition liegt nicht im gewählten Clip",
    "A clip splits after its first bar: move the playhead later":
        "Ein Clip teilt sich erst nach seinem ersten Takt: die Abspielposition weiter nach hinten setzen",
    "Only clips of the same pattern, end to end, join":
        "Nur Clips desselben Patterns, die lückenlos aneinander stoßen, lassen sich verbinden",
    "Bounce the arrangement to disk (Ctrl+Shift+R)": "Das Arrangement auf die Platte bouncen (Strg+Umschalt+R)",
    "Split the chosen clip, or the one under the playhead, at the playhead":
        "Den gewählten Clip oder den unter der Abspielposition an der Abspielposition teilen",
    "Join the chosen clip to the piece it continues or that continues it":
        "Den gewählten Clip mit dem Stück verbinden, das er fortsetzt oder das ihn fortsetzt",
    "A one-bar clip has no bar line inside it to split at":
        "Ein eintaktiger Clip hat keinen Taktstrich, an dem er sich teilen ließe",
    "Loop from IN to OUT (Ctrl+Shift+L loops the chosen clip)":
        "Von EIN bis AUS loopen (Strg+Umschalt+L loopt den gewählten Clip)",
    "Split the selected track's takes at the playhead (Ctrl+E splits a clip)":
        "Die Takes der gewählten Spur an der Abspielposition teilen (Strg+E teilt einen Clip)",
    "Loop the chosen clip, or the playhead's bar; again to stop":
        "Den gewählten Clip oder den Takt der Abspielposition loopen; erneut zum Beenden",
    "+PAT": "+PAT", "DUP": "DUP", "+TRK": "+SPR", "+AUD": "+AUD",
    "TEMPO": "TEMPO", "AUTO": "AUTO",
    "Import audio": "Audio importieren",
    "MISSING ": "FEHLT ", "RENDERING…": "RENDERT…", "TAKE ": "TAKE ",
    "no lane: move a control in TOUCH, LATCH or WRITE while playing, or double-click":
        "keine Spur: einen Regler in TOUCH, LATCH oder WRITE beim Abspielen bewegen, oder doppelklicken",
    "double-click adds a tempo point": "Doppelklick setzt einen Tempopunkt",
    # Warp
    "WARP": "WARP", "FOLLOW TEMPO": "TEMPO FOLGEN", "READY": "BEREIT", "OFF": "AUS",
    "SOURCE BPM": "QUELL-BPM", "DETECT": "ERKENNEN", "STRETCH ×": "DEHNUNG ×",
    "PITCH": "TONHÖHE", "ST": "HT", "CT": "CT", "RESET": "ZURÜCKSETZEN",
    # Effects
    "INSERTS": "INSERTS", "+ FX": "+ FX", "RESAMPLE": "RESAMPLE", "STEM": "STEM",
    "Bounce to new track": "Auf neue Spur bouncen",
    "Bounce and mute source": "Bouncen und Quelle stummschalten",
    "BYP": "BYP", "SIDECHAIN": "SIDECHAIN", "NONE": "KEINE",
    "No key": "Kein Key", "Key from ": "Key von ",
    "No inserts. Choose + FX, then an effect.": "Keine Inserts. + FX wählen, dann einen Effekt.",
    # Inspector
    "STEP ": "SCHRITT ", " IS EMPTY": " IST LEER",
    "Click the step to place a note, then shape it here":
        "Schritt anklicken, um eine Note zu setzen, dann hier formen",
    "LEN": "LÄNGE", "VELOCITY": "ANSCHLAG", "MICRO": "MIKRO", "STRUM": "STRUM",
    " TK": " TK", "chords": "Akkorde", "PROBABILITY": "WAHRSCHEINLICHKEIT",
    "RATCHET": "RATCHET", "INVERSION": "UMKEHRUNG", "▼ INV": "▼ UMK", "INV ▲": "UMK ▲",
    "PARAMETER LOCK": "PARAMETER-LOCK", "MOD": "MOD", "CLEAR": "LEEREN", "track": "Spur",
    "ON": "AN", "VALUE": "WERT", "none": "keiner", "EVERY": "JEDES", "LOOP": "LOOP",
    "VOICE VELOCITY": "STIMMEN-ANSCHLAG", "DRAG ↕": "ZIEHEN ↕",
    # Devices
    "DEVICES": "GERÄTE", "NO TRACK": "KEINE SPUR", "MIDI IN": "MIDI EIN", "UPPER": "OBEN",
    "MPE": "MPE", "No MIDI input": "Kein MIDI-Eingang", "None": "Keiner",
    "MIDI OUT": "MIDI AUS", "OFFSET": "VERSATZ", "SMP": "SMP", "ARP": "ARP",
    "LATCH": "HALTEN", "PLUGINS": "PLUGINS", "INSTR": "INSTR", "FX": "FX",
    "Find effect": "Effekt suchen", "Find instrument": "Instrument suchen",
    "No effect matches “%1”": "Kein Effekt passt zu „%1“",
    "No instrument matches “%1”": "Kein Instrument passt zu „%1“",
    "INT": "INT",
    # Keyboard
    "TUNING": "STIMMUNG", " STEPS": " STUFEN", "SCALE": "SKALA", "ROOT": "GRUNDTON",
    "AUTO-SCALE": "AUTO-SKALA", "PLAYED ": "GESPIELT ", "SURFACE": "FLÄCHE",
    "RUNS ": "LÄUFT ", "WRITING STEP ": "SCHREIBT SCHRITT ",
    # Launcher
    "SCENE LAUNCHER": "SZENEN-LAUNCHER", "SCENE QUANT": "SZENEN-QUANT",
    "REC ARRANGEMENT": "ARRANGEMENT AUFN.", "+ SCENE": "+ SZENE", "STOP ALL": "ALLE STOPP",
    "No scenes. Add one, then click a cell to put the open pattern in it.":
        "Keine Szenen. Eine hinzufügen, dann eine Zelle anklicken, um das offene Pattern hineinzulegen.",
    "■ STOP": "■ STOPP", "LOOPS": "LOOPS", "THEN": "DANN", "QUANT": "QUANT", "SONG": "SONG",
    # Loop controls
    "IN": "EIN", "OUT": "AUS", "PUNCH": "PUNCH", "TAKES": "TAKES", "SPLIT": "TEILEN",
    # Window and dialogs
    " — Blokkily": " — Blokkily",
    "Discard unsaved changes?": "Ungesicherte Änderungen verwerfen?",
    "“%1” has changes that are not saved.": "„%1“ hat Änderungen, die nicht gesichert sind.",
    "RECOVER UNSAVED WORK": "UNGESICHERTE ARBEIT WIEDERHERSTELLEN",
    "“%1” was not saved when Blokkily last closed. It was autosaved %2.":
        "„%1“ war beim letzten Schließen von Blokkily nicht gesichert. Automatisch gesichert: %2.",
    "Untitled": "Unbenannt", "DISCARD": "VERWERFEN", "RECOVER": "WIEDERHERSTELLEN",
    "Rename…": "Umbenennen…", "Duplicate": "Duplizieren",
    "Clear steps": "Schritte leeren", "Delete": "Löschen", "Mute": "Stumm", "Solo": "Solo",
    "MIDI learn gain": "MIDI-Learn Pegel", "MIDI learn pan": "MIDI-Learn Pan",
    "MIDI learn mute": "MIDI-Learn Stumm", "MIDI learn solo": "MIDI-Learn Solo",
    "Forget MIDI controls": "MIDI-Zuweisungen vergessen",
    "Open Blokkily project in a new window": "Blokkily-Projekt in neuem Fenster öffnen",
    "Open Blokkily project": "Blokkily-Projekt öffnen",
    "Save Blokkily project": "Blokkily-Projekt sichern",
    "Bounce the arrangement": "Arrangement bouncen",
    "Wave audio (*.wav)": "Wave-Audio (*.wav)",
    "Export every track as a file of its own": "Jede Spur als eigene Datei exportieren",
    "Render an oscilloscope video of the tracks and the master":
        "Ein Oszilloskop-Video der Spuren und des Masters rendern",
    "Import MIDI after the arrangement (keep song tempo)":
        "MIDI hinter dem Arrangement importieren (Songtempo behalten)",
    "Export arrangement notes and controllers": "Noten und Controller des Arrangements exportieren",
    "Open a song from another DAW": "Einen Song aus einer anderen DAW öffnen",
    "Export the song for another DAW": "Den Song für eine andere DAW exportieren",
    "HELP": "HILFE", "GUIDE": "GUIDE",
    "%1 has stopped and is silenced. The song and everything else play on.":
        "%1 ist ausgefallen und stummgeschaltet. Der Song und alles andere spielen weiter.",
    "%1 have stopped and are silenced. The song and everything else play on.":
        "%1 sind ausgefallen und stummgeschaltet. Der Song und alles andere spielen weiter.",
    "RELOAD": "NEU LADEN",
    # Hints on hover
    "Arm recording (Ctrl+R)": "Aufnahme scharf schalten (Strg+R)",
    "Automation: READ plays lanes, TOUCH / LATCH / WRITE record moves, OFF ignores them. Click: next, right-click: back":
        "Automation: READ spielt Spuren ab, TOUCH / LATCH / WRITE nehmen Bewegungen auf, OFF ignoriert sie. Klick: weiter, Rechtsklick: zurück",
    "Back to the start (Home)": "Zurück zum Anfang (Pos1)",
    "Bypass: pass the sound through this effect untouched": "Bypass: der Klang geht unverändert durch diesen Effekt",
    "Clear the whole song. UNDO brings it back": "Den ganzen Song leeren. RÜCK holt ihn zurück",
    "Count-in bars before recording. Click: more, right-click: fewer": "Vorzähltakte vor der Aufnahme. Klick: mehr, Rechtsklick: weniger",
    "Duplicate the open pattern as a variation": "Das offene Pattern als Variation duplizieren",
    "Freeze: render the instrument and inserts to audio to save CPU; again to unfreeze":
        "Einfrieren: Instrument und Inserts zu Audio rendern, um CPU zu sparen; erneut zum Auftauen",
    "Import an audio file onto a new track": "Eine Audiodatei auf eine neue Spur importieren",
    "Metronome click while playing and recording": "Metronom-Klick beim Abspielen und Aufnehmen",
    "Mute (Ctrl+M on the selected track)": "Stumm (Strg+M auf der gewählten Spur)",
    "New instrument track": "Neue Instrumentenspur",
    "New pattern, as long as the bar under the playhead": "Neues Pattern, so lang wie der Takt unter dem Abspielkopf",
    "Open the instrument's own window": "Das eigene Fenster des Instruments öffnen",
    "Play / pause (Space)": "Abspielen / Pause (Leertaste)",
    "Record this rack's output to a new audio track while the song plays":
        "Den Ausgang dieses Racks beim Abspielen auf eine neue Audiospur aufnehmen",
    "Redo · %1 (Ctrl+Shift+Z)": "Wiederholen · %1 (Strg+Umschalt+Z)",
    "Nothing to redo": "Nichts zu wiederholen",
    "Render this rack to audio on a new track": "Dieses Rack zu Audio auf einer neuen Spur rendern",
    "Show effects in the browser: a click there inserts it here": "Effekte im Browser zeigen: ein Klick dort fügt ihn hier ein",
    "Solo: hear only soloed tracks (Ctrl+L on the selected track)": "Solo: nur Solo-Spuren hören (Strg+L auf der gewählten Spur)",
    "The master went over 0 dB. Click to clear": "Der Master lag über 0 dB. Klicken zum Löschen",
    "Zoom the arrangement in": "Arrangement vergrößern",
    "Zoom the arrangement out": "Arrangement verkleinern",
    "Dismiss": "Schließen",
    "HISTORY": "VERLAUF", "Every step of history, branches too": "Jeder Schritt des Verlaufs, auch Zweige",
    "Click a step to go back or forward to it. An edit after an undo starts a branch; the steps undone stay here.":
        "Einen Schritt anklicken, um zu ihm zu gehen. Eine Änderung nach einem Rückgängig beginnt einen Zweig; die rückgängig gemachten Schritte bleiben hier.",
    "Undo · %1 (Ctrl+Z). Right-click: every step (Ctrl+H)": "Rückgängig · %1 (Strg+Z). Rechtsklick: jeder Schritt (Strg+H)",
    "Nothing to undo": "Nichts rückgängig zu machen",
    "Move up": "Nach oben", "Move down": "Nach unten",
    "Stop the export; nothing is written (Escape)": "Den Export anhalten; nichts wird geschrieben (Esc)",
    "DSP %1%": "DSP %1%", " · %1 DROP": " · %1 AUSF.",
    "The share of each audio block's time the mix takes to render, at its recent worst. Past 100% the device runs dry and drops out; a larger buffer in SETTINGS gives it more time.":
        "Der Anteil der Zeit jedes Audioblocks, den der Mix zum Rendern braucht, zuletzt im schlechtesten Fall. Über 100% läuft das Gerät leer und setzt aus; ein größerer Puffer in EINSTELLUNGEN gibt ihm mehr Zeit.",
    "RENAME PATTERN": "PATTERN UMBENENNEN", "RENAME TRACK": "SPUR UMBENENNEN",
    "Keep the name (Escape)": "Den Namen behalten (Esc)", "Use the new name (Return)": "Den neuen Namen nehmen (Eingabe)",
    "Colour": "Farbe", "Automatic": "Automatisch", "Red": "Rot", "Orange": "Orange", "Amber": "Bernstein",
    "Green": "Grün", "Teal": "Petrol", "Blue": "Blau", "Violet": "Violett", "Pink": "Pink",
    "Swing for every track of the pattern. Ctrl: this track only. Shift: steps of 25%":
        "Swing für jede Spur des Patterns. Strg: nur diese Spur. Umschalt: in Schritten von 25%",
    # The keys sheet
    "TRANSPORT": "TRANSPORT", "Close": "Schließen", "Keyboard shortcuts": "Tastenkürzel",
    "Keyboard shortcuts (Ctrl+/)": "Tastenkürzel (Strg+/)",
    "WRITING NOTES": "NOTEN SCHREIBEN", "STEPS AND TRACKER": "SCHRITTE UND TRACKER",
    "CHOSEN NOTES": "GEWÄHLTE NOTEN", "CLIPS": "CLIPS", "TRACKS": "SPUREN", "TRACK NAME": "SPURNAME",
    "VIEWS": "ANSICHTEN", "MOUSE": "MAUS", "FILE": "DATEI",
    "Find a key or what it does": "Eine Taste suchen oder was sie tut",
    "No key does that": "Keine Taste tut das",
    "Play or stop": "Abspielen oder anhalten",
    "Return or Home": "Eingabe oder Pos1",
    "Go to the start of the song": "Zum Anfang des Songs",
    "Record: arm and play; again to disarm": "Aufnehmen: scharf schalten und abspielen; erneut zum Entschärfen",
    "Write a note of the lower octave on the step, and move down":
        "Eine Note der unteren Oktave auf den Schritt schreiben und eine Zeile weiter",
    "Write a note of the upper octave on the step, and move down":
        "Eine Note der oberen Oktave auf den Schritt schreiben und eine Zeile weiter",
    "Move the octave the note keys write in": "Die Oktave verschieben, in die die Notentasten schreiben",
    "Write on the next / previous track's channel": "Auf den Kanal der nächsten / vorherigen Spur schreiben",
    "Arrow keys": "Pfeiltasten",
    "Move the step cursor": "Den Schrittcursor bewegen",
    "Transpose the chosen notes, or the step, by a semitone / an octave":
        "Die gewählten Noten oder den Schritt um einen Halbton / eine Oktave transponieren",
    "Backspace or Delete": "Rücktaste oder Entf",
    "Remove the chosen clip or notes, or clear the row":
        "Den gewählten Clip oder die gewählten Noten entfernen oder die Zeile leeren",
    "Push later rows down / pull them up": "Spätere Zeilen nach unten schieben / hochziehen",
    "Make the chosen notes, or the step, a step longer / shorter":
        "Die gewählten Noten oder den Schritt um einen Schritt verlängern / verkürzen",
    "Nudge the chosen notes or the step a tick, or move the chosen clip a bar":
        "Die gewählten Noten oder den Schritt um einen Tick verschieben, oder den gewählten Clip um einen Takt",
    "Copy / paste what was chosen last: a clip, notes or the step":
        "Kopieren / einfügen, was zuletzt gewählt wurde: einen Clip, Noten oder den Schritt",
    "Repeat what was chosen last after itself: the step, the notes or the clip":
        "Das zuletzt Gewählte hinter sich wiederholen: den Schritt, die Noten oder den Clip",
    "Toggle steps 1 to 16": "Schritte 1 bis 16 umschalten",
    "Choose every note / the rest": "Jede Note / die übrigen wählen",
    "Let go of the chosen clip or notes, or stop MIDI learn":
        "Den gewählten Clip oder die gewählten Noten loslassen, oder MIDI-Learn beenden",
    "Mute the selected track": "Die gewählte Spur stummschalten",
    "Solo the selected track": "Die gewählte Spur solo schalten",
    "After a click on a track's name": "Nach einem Klick auf den Namen einer Spur",
    "Mute that track": "Diese Spur stummschalten",
    "Solo that track": "Diese Spur solo schalten",
    "Arm that track to record": "Diese Spur zur Aufnahme scharf schalten",
    "Walk to the track above / below, keeping these keys":
        "Zur Spur darüber / darunter gehen, mit diesen Tasten",
    "Rename that track": "Diese Spur umbenennen",
    "1 everything, 2 step grid, 3 tracker, 4 piano roll, 5 score, 6 keyboards, 7 scene launcher, 8 versions, 9 song notes":
        "1 alles, 2 Schrittraster, 3 Tracker, 4 Pianorolle, 5 Noten, 6 Tastaturen, 7 Szenen-Launcher, 8 Versionen, 9 Notizen zum Song",
    "Give these keys back to the notes": "Diese Tasten den Noten zurückgeben",
    "SETTINGS; again to go back": "EINSTELLUNGEN; erneut zurück",
    "Shift-click a note": "Umschalt-Klick auf eine Note",
    "Choose it in the piano roll, or let it go": "Sie in der Pianorolle wählen oder loslassen",
    "Shift-click a key": "Umschalt-Klick auf eine Taste",
    "Choose every note of that pitch": "Jede Note dieser Tonhöhe wählen",
    "Click an empty bar": "Klick auf einen leeren Takt",
    "Place the open pattern on every track; Ctrl-click on one":
        "Das offene Pattern auf jede Spur setzen; Strg-Klick auf eine",
    "Drag a clip": "Einen Clip ziehen",
    "Move it; with Ctrl, copy it": "Ihn verschieben; mit Strg kopieren",
    "Double-click a name": "Doppelklick auf einen Namen",
    "Rename the track or pattern": "Die Spur oder das Pattern umbenennen",
    "Right-click a name": "Rechtsklick auf einen Namen",
    "Open the track's or pattern's menu": "Das Menü der Spur oder des Patterns öffnen",
    "Save / save to a new file": "Sichern / in eine neue Datei sichern",
    "New session / open a project": "Neue Session / ein Projekt öffnen",
    "New window / open in a new window": "Neues Fenster / in neuem Fenster öffnen",
    "Bounce the arrangement to disk (it was Ctrl+E, which now splits)":
        "Das Arrangement auf die Platte bouncen (früher Strg+E, das jetzt teilt)",
    "Undo / redo": "Rückgängig / wiederholen",
    "Bring the left / right bar out, or send it back": "Die linke / rechte Leiste hervorholen oder zurückschicken",
    "Search the plugin browser": "Im Plugin-Browser suchen",
    "Ask the assistant": "Den Assistenten fragen",
    "Escape in a field": "Esc in einem Feld",
    "Hand the keyboard back to the editors": "Die Tastatur an die Editoren zurückgeben",
    "Start the guided tour; during it, ask a question": "Die Tour starten; währenddessen eine Frage stellen",
    "Show or hide these keys": "Diese Tasten zeigen oder verbergen",
    # Keys for the views, new tracks and the project
    "%1 (Alt+%2)": "%1 (Alt+%2)",
    "Everything at once": "Alles auf einmal", "Step grid": "Schrittraster", "Tracker": "Tracker",
    "Piano roll": "Pianorolle", "Score": "Noten", "Playable keyboards": "Spielbare Tastaturen",
    "Scene launcher": "Szenen-Launcher", "Saved versions": "Gesicherte Versionen", "Song notes": "Notizen zum Song",
    "Settings (Ctrl+,)": "Einstellungen (Strg+,)",
    "New instrument track (Ctrl+T)": "Neue Instrumentenspur (Strg+T)",
    "Start a new session (Ctrl+N)": "Eine neue Session beginnen (Strg+N)",
    "Open a project (Ctrl+O)": "Ein Projekt öffnen (Strg+O)",
    "Save (Ctrl+S)": "Sichern (Strg+S)",
    "Save to a new file (Ctrl+Shift+S)": "In eine neue Datei sichern (Strg+Umschalt+S)",
    "AUTOSAVE": "AUTOSPEICH.", "10 S": "10 S", "30 S": "30 S", "2 MIN": "2 MIN",
    "unsaved work is not copied aside: a crash loses what was not saved":
        "Ungesichertes wird nicht beiseitegelegt: ein Absturz verliert, was nicht gesichert war",
    "unsaved work is copied aside this often, and offered back after a crash":
        "Ungesichertes wird so oft beiseitegelegt und nach einem Absturz wieder angeboten",
    "WHOLE SONG": "GANZER SONG", "LOOP ONLY": "NUR LOOP",
    "Export only the loop's bars, from IN to OUT": "Nur die Takte des Loops exportieren, von EIN bis AUS",
    "Double-click to reset · Shift-drag for fine": "Doppelklick setzt zurück · Umschalt-Ziehen für fein",
    "Shift-drag for fine": "Umschalt-Ziehen für fein",
    "Double-click to type a value": "Doppelklick, um einen Wert einzutippen",
    # Dials and faders, in the keys sheet
    "DIALS AND FADERS": "REGLER UND FADER",
    "Drag the handle": "Am Griff ziehen",
    "Move it from where it is, without a jump": "Von seiner Stelle aus bewegen, ohne Sprung",
    "Shift-drag": "Umschalt-Ziehen",
    "Move it finely, at a tenth; Shift may come and go mid-drag":
        "Fein bewegen, mit einem Zehntel; Umschalt darf mitten im Ziehen kommen und gehen",
    "Double-click": "Doppelklick",
    "Put it back to its default (0 dB, centre, send off)":
        "Auf den Grundwert zurücksetzen (0 dB, Mitte, Send aus)",
    "Double-click a readout": "Doppelklick auf eine Anzeige",
    "Type a value: Return applies it, Escape lets it go":
        "Einen Wert eintippen: Eingabe übernimmt ihn, Esc verwirft ihn",
    "Click level %1 dB": "Klick-Pegel %1 dB",
    # Mixer
    "MIXER": "MIXER", "CLICK": "KLICK", "NO CI": "VZ –", "CI ": "VZ ",
    " TRACK": " SPUR", " TRACKS": " SPUREN", "+ RETURN": "+ RETURN", "MASTER": "MASTER",
    "CLIP": "CLIP", "OK": "OK", "LEVEL": "PEGEL", "FROZEN · ": "EINGEFROREN · ",
    "FRZ": "FRZ", "+ OUT": "+ AUS", "AUX ": "AUX ", "GAIN": "PEGEL", "PAN": "PAN",
    "RETURN": "RETURN", " insert": " Insert", " inserts": " Inserts",
    "SEND ": "SEND ", "PRE": "PRE", "off": "aus",
    # Modulation
    "MODULATION": "MODULATION", "+ LFO": "+ LFO", "+ MACRO": "+ MAKRO", "+ FOLLOW": "+ FOLGER",
    "No modulators. Add an LFO, a macro or a follower, then aim it at a parameter.":
        "Keine Modulatoren. Einen LFO, ein Makro oder einen Folger hinzufügen, dann auf einen Parameter richten.",
    "LEARN": "LERNEN", "+ TARGET": "+ ZIEL", "SYNC": "SYNC",
    "PER CYCLE · FOLLOWS THE TEMPO": "PRO ZYKLUS · FOLGT DEM TEMPO", "RATE": "RATE",
    "Not aimed yet: + TARGET picks a parameter of this track.":
        "Noch kein Ziel: + ZIEL wählt einen Parameter dieser Spur.",
    # Notes
    "NOTES": "NOTIZEN",
    "saved with the song · Escape returns to the editors": "wird mit dem Song gesichert · Esc kehrt zu den Editoren zurück",
    "Lyrics, ideas, what to try next…": "Texte, Ideen, was als Nächstes zu probieren ist…",
    # Pattern header
    "QUANT ": "QUANT ",
    "Move every step onto the grid. Right-click: grid. Shift: halfway.":
        "Jeden Schritt aufs Raster setzen. Rechtsklick: Raster. Umschalt: zur Hälfte.",
    "HUMAN": "HUMAN",
    "Loosen every step's timing (±8 ticks) and velocity (±0.08).":
        "Timing (±8 Ticks) und Anschlag (±0,08) jedes Schritts lockern.",
    " ST": " SCH", "SWING": "SWING", "EDITOR": "EDITOR",
    # Project
    "PROJECT": "PROJEKT", "COLLECT": "PACKEN", "NEW": "NEU", "OPEN": "ÖFFNEN",
    "SAVE": "SICHERN", "SAVE AS": "SICHERN ALS", "+ WINDOW": "+ FENSTER", "OPEN NEW": "NEU ÖFFNEN",
    "EXPORT": "EXPORT", "DITHER": "DITHER", "+ CLICK": "+ KLICK", "BOUNCE": "BOUNCE",
    "STEMS": "STEMS", "SCOPE VIDEO": "SCOPE-VIDEO", "DAWPROJ IN": "DAWPROJ IN",
    "DAWPROJ OUT": "DAWPROJ OUT",
    # Assistant
    "ASSISTANT": "ASSISTENT",
    "Where the prompt is answered: Ollama on this machine, or a cloud model you have keyed":
        "Wo die Anfrage beantwortet wird: Ollama auf diesem Rechner oder ein Cloud-Modell mit Schlüssel",
    "Apply or discard the proposal below.": "Den Vorschlag unten übernehmen oder verwerfen.",
    "Ask for a pattern — “a minor pentatonic ascending”, “offbeat hats”, “make this jazzier”…":
        "Pattern erfragen — „Moll-Pentatonik aufwärts“, „Offbeat-Hats“…",
    "ASK": "LOS", "APPLY": "ÜBERNEHMEN",
    "Ctrl+K to focus · Return to send · Escape to leave": "Strg+K fokussiert · Eingabe sendet · Esc verlässt",
    # Sampler
    "Load a sample": "Ein Sample laden",
    "Import a multi-sampled instrument (key and layer from each file's name)":
        "Ein Multisample-Instrument importieren (Taste und Schicht aus jedem Dateinamen)",
    "KEYS": "TASTEN", "KIT": "KIT", "no sample": "kein Sample", "LOAD": "LADEN",
    "MULTI": "MULTI", "EDIT": "BEARB.", "File missing — load it again": "Datei fehlt — erneut laden",
    "LOW": "TIEF", "HIGH": "HOCH", "VEL": "ANS", "FWD": "VOR", "P-P": "P-P",
    "SLICES": "SLICES", "CHOP": "SCHNEIDEN",
    # Score
    "Import a MusicXML score as a new section": "Eine MusicXML-Partitur als neuen Teil importieren",
    "Export the song as a MusicXML score": "Den Song als MusicXML-Partitur exportieren",
    "SCORE": "NOTEN", "SCORE IN": "NOTEN EIN", "SCORE OUT": "NOTEN AUS", "FULL": "ALLE",
    "CHANT": "GESANG", "LYRICS": "TEXT", "A-ma-zing grace how sweet the sound": "Stil-le Nacht, hei-li-ge Nacht",
    "NOTE": "NOTE", "DOT": "PUNKT", "DEL": "ENTF",
    "click the staff to write · ↑↓ move · shift octave · del": "Notensystem anklicken zum Schreiben · ↑↓ bewegt · Umschalt Oktave · Entf",
    # Settings
    "SETTINGS": "EINSTELLUNGEN",
    "this machine's · remembered between launches, not saved with the song":
        "für diesen Rechner · bleibt zwischen Starts erhalten, wird nicht mit dem Song gesichert",
    "AUDIO": "AUDIO", "SYSTEM": "SYSTEM",
    "PipeWire: JACK (through pipewire-jack) or PULSE. Windows: WASAPI, DirectSound or ASIO. Mac: Core Audio. Only what this build can open is listed.":
        "PipeWire: JACK (über pipewire-jack) oder PULSE. Windows: WASAPI, DirectSound oder ASIO. Mac: Core Audio. Aufgeführt ist nur, was dieser Build öffnen kann.",
    "OUTPUT": "AUSGANG", "REFRESH": "AKTUALISIEREN", "INPUT": "EINGANG",
    "opened only while a track records audio input": "nur geöffnet, solange eine Spur Audio aufnimmt",
    "SAMPLE RATE": "SAMPLERATE", "set by the JACK server": "vom JACK-Server bestimmt",
    "asked for; the device may run at another": "erbeten; das Gerät kann mit einer anderen laufen",
    "BUFFER": "PUFFER",
    "smaller answers sooner, larger is safer against dropouts (":
        "kleiner reagiert schneller, größer schützt besser vor Aussetzern (",
    "RUNNING": "LÄUFT", "MIDI": "MIDI", "CLOCK OUT": "CLOCK AUS",
    "drum machines and sequencers on this port follow the song":
        "Drumcomputer und Sequenzer an diesem Port folgen dem Song",
    "EXT": "EXT", "ISOLATE": "ISOLIEREN",
    "each plugin runs in a process of its own: one that crashes or hangs goes silent and can be reloaded, and Blokkily keeps running. Costs one block of latency, which is compensated":
        "jedes Plugin läuft in einem eigenen Prozess: stürzt eines ab oder hängt, verstummt es und kann neu geladen werden, und Blokkily läuft weiter. Kostet einen Block Latenz, der ausgeglichen wird",
    "not available in this build: plugins run inside Blokkily": "in diesem Build nicht verfügbar: Plugins laufen in Blokkily",
    "WINDOW": "FENSTER", "AUTO-HIDE": "AUTO-AUSBL.", "LEFT BAR": "LINKS", "RIGHT BAR": "RECHTS",
    "a hidden bar comes back when the pointer rests on its edge, and stays while it is used":
        "eine ausgeblendete Leiste kommt zurück, wenn der Zeiger an ihrem Rand ruht, und bleibt, solange sie benutzt wird",
    "DOCK": "ANDOCKEN", "WHEN WIDE": "WENN BREIT",
    "on, a window with room for both bars beside the editors docks them; off, they auto-hide at any width":
        "an: ein Fenster mit Platz für beide Leisten neben den Editoren dockt sie an; aus: sie blenden sich bei jeder Breite aus",
    "THEME": "DESIGN", "DARK": "DUNKEL", "LIGHT": "HELL",
    "SYSTEM follows the desktop's light or dark setting": "SYSTEM folgt der hellen oder dunklen Einstellung des Desktops",
    "LANGUAGE": "SPRACHE",
    "SYSTEM follows the desktop's language, in English where there is no translation":
        "SYSTEM folgt der Sprache des Desktops, auf Englisch, wo es keine Übersetzung gibt",
    "LAYOUT": "LAYOUT",
    "drag a panel's grip in the left margin to move it, the gap under it to size it, and a bar's inner edge to widen it":
        "den Griff eines Bereichs am linken Rand ziehen, um ihn zu verschieben, die Lücke darunter, um seine Größe zu ändern, und die Innenkante einer Leiste, um sie zu verbreitern",
    # Step editors
    "STEP GRID": "SCHRITTRASTER", "FOLLOW": "FOLGEN",
    "Click or drag steps": "Schritte klicken oder ziehen",
    "Paint them; from a lit step, clear them": "Malen; ab einem gesetzten Schritt löschen",
    "Right-drag steps": "Schritte mit rechts ziehen",
    "Erase them": "Löschen",
    "TRACKER": "TRACKER", "OCT-": "OKT-", "OCT+": "OKT+",
    "ROW": "ZEILE", "PIANO ROLL": "PIANOROLLE",
    " KEYS": " TASTEN", "CTRL": "CTRL", "CC ": "CC ",
    "select a note to draw its own expression": "eine Note wählen, um ihren Ausdruck zu zeichnen",
    " PTS": " PKT", "ARMED": "SCHARF",
    # Transport
    "BAR": "TAKT", "BPM": "BPM", "UNDO": "RÜCK", "REDO": "VOR",
    "ALL": "ALLE", "STEP": "STEP", "PIANO": "PIANO", "LAUNCH": "LAUNCH", "VERSIONS": "VERSIONEN",
    "TRK": "TRK", "ROLL": "ROLLE", "LNCH": "LNCH", "VERS": "VERS",
    "STP": "SCH", "ROL": "ROL", "SCR": "NOT", "KEY": "TAS", "LNC": "LNC", "VER": "VER", "NTS": "NTZ",
    "SCANNING…": "SUCHT…", "SCAN": "SUCHE", "RESCAN": "SUCHEN", "RESCAN PLUGINS": "PLUGINS SUCHEN",
    # Tour
    "Half T-block, half broccoli, all groove. Let me show you around, or press ASK or F1 to skip straight to asking me. Esc or X sends me away.":
        "Halb T-Block, halb Brokkoli, ganz Groove. Ich zeige dir alles, oder du drückst FRAGEN oder F1 und fragst mich gleich. Esc oder X schickt mich weg.",
    "Play, record and rewind the song from here.": "Von hier spielst, nimmst auf und spulst den Song zurück.",
    "Drag it up or down, scroll it, or double-click to type a tempo.":
        "Nach oben oder unten ziehen, scrollen oder doppelklicken, um ein Tempo einzutippen.",
    "Step grid, tracker and piano roll are one pattern seen three ways. ALL shows them side by side.":
        "Schrittraster, Tracker und Pianorolle sind ein Pattern aus drei Blickwinkeln. ALLE zeigt sie nebeneinander.",
    "Patterns placed on bars make the song. Right-click a pattern or a track for its menu.":
        "Auf Takte gesetzte Patterns ergeben den Song. Rechtsklick auf ein Pattern oder eine Spur öffnet ihr Menü.",
    "LOOP wraps playback between IN and OUT. Shift-click a bar number for IN, Ctrl-click for OUT. Export still writes the whole song.":
        "LOOP wiederholt zwischen EIN und AUS. Umschalt-Klick auf eine Taktzahl für EIN, Strg-Klick für AUS. Der Export schreibt trotzdem den ganzen Song.",
    "Click a step to light it. Type notes like a tracker: Z to M is one octave, Q to I the next.":
        "Einen Schritt anklicken, um ihn zu setzen. Noten wie im Tracker tippen: Z bis M ist eine Oktave, Q bis I die nächste.",
    "What the selected track plays. Search the browser for a CLAP, VST3 or SoundFont.":
        "Was die gewählte Spur spielt. Im Browser nach einem CLAP, VST3 oder SoundFont suchen.",
    "Every track has a fader, pan, mute and solo. You hear moves straight away.":
        "Jede Spur hat Fader, Pan, Stumm und Solo. Änderungen hörst du sofort.",
    "Ask for a beat or a bassline in plain words and approve what comes back.":
        "In einfachen Worten nach einem Beat oder einer Basslinie fragen und das Ergebnis annehmen.",
    "Press HELP whenever you want me back. Next, ask me anything.":
        "Drück HILFE, wann immer du mich zurückwillst. Jetzt frag mich, was du willst.",
    "CANCEL": "ABBRECHEN", "BACK": "ZURÜCK", "DONE": "FERTIG", "NEXT": "WEITER",
    # Versions
    "differs: ": "anders: ", "none saved yet": "noch keine gesichert",
    " saved with this project": " mit diesem Projekt gesichert",
    "Name this version — “before the new chorus”, “mix 2”…": "Diese Version benennen — „vor dem neuen Refrain“, „Mix 2“…",
    "SAVE VERSION": "VERSION SICHERN",
    "Save a version before a big change. Restoring one later is a single step UNDO can take back, and the song it replaces is kept as a version too.":
        "Vor einer großen Änderung eine Version sichern. Eine spätere Wiederherstellung ist ein Schritt, den RÜCK rückgängig macht, und der ersetzte Song bleibt ebenfalls als Version erhalten.",
    "Double-click to rename": "Doppelklick zum Umbenennen",
    "RENAME": "UMBENENNEN", "RESTORE": "HOLEN", "SURE?": "SICHER?", "DELETE": "LÖSCHEN",
    # The hint line: the pointer's actions, the keys, and what each does in
    # two or three words, so an editor's gestures fit the line at 1280 px.
    "click": "Klick",
    "drag": "Ziehen",
    "right-click": "Rechtsklick",
    "double-click": "Doppelklick",
    "wheel": "Rad",
    "Shift": "Umschalt",
    "Ctrl": "Strg",
    "Alt": "Alt",
    "Ctrl+/ lists every key": "Strg+/ listet alle Tasten",
    "sets": "stellt",
    "fine": "fein",
    "resets": "setzt zurück",
    "DIAL": "REGLER",
    "CLICK LEVEL": "KLICKPEGEL",
    "mutes": "stumm",
    "solos": "solo",
    "arms": "scharf",
    "next track": "nächste Spur",
    "renames": "benennt um",
    "Esc": "Esc",
    "lets go": "lässt los",
    "repeats": "wiederholt",
    "splits": "teilt",
    "joins": "verbindet",
    "Del": "Entf",
    "removes": "entfernt",
    "moves": "verschiebt",
    "places pattern": "setzt Pattern",
    "one stem": "eine Spur",
    "lengthens": "verlängert",
    "moves here": "holt her",
    "moves clip": "verschiebt Clip",
    "copies clip": "kopiert Clip",
    "RULER": "LINEAL",
    "locates": "springt hin",
    "sets IN": "setzt EIN",
    "sets OUT": "setzt AUS",
    "meter": "Taktart",
    "adds point": "setzt Punkt",
    "drag a point": "Punkt ziehen",
    "sets tempo": "stellt Tempo",
    "removes point": "entfernt Punkt",
    "TRACK": "SPUR",
    "selects": "wählt",
    "reorders": "ordnet um",
    "menu": "Menü",
    "AUTOMATION": "AUTOMATION",
    "next lane": "nächste Kurve",
    "moves it": "verschiebt",
    "paints": "malt",
    "erases": "löscht",
    "puts cursor": "setzt Cursor",
    "plays from": "spielt ab hier",
    "TRACK LIST": "SPURLISTE",
    "writes or picks": "schreibt, wählt",
    "drag ↕": "↕ ziehen",
    "changes value": "ändert Wert",
    "clears": "leert",
    "next channel": "nächster Kanal",
    "types notes": "tippt Noten",
    "moves octave": "wechselt Oktave",
    "by octave": "oktavweise",
    "plays it": "spielt sie",
    "chooses its notes": "wählt ihre Noten",
    "scrolls": "scrollt",
    "zooms keys": "zoomt Tasten",
    "draws": "zeichnet",
    "drag a note": "Note ziehen",
    "drag its end": "Ende ziehen",
    "chooses": "wählt",
    "chooses a band": "wählt Bereich",
    "zooms steps": "zoomt Schritte",
    "sets velocity": "stellt Anschlag",
    "HINT LINE": "HINWEISZEILE",
    "SHOW": "ZEIGEN",
    "says what the pointer rests on, and lights what Shift, Ctrl or Alt does there": "sagt, worauf der Zeiger ruht, und hebt hervor, was Umschalt, Strg oder Alt dort tun",
    "types a value": "tippt einen Wert",
    "Record (Ctrl+R): arms and plays; again to disarm":
        "Aufnehmen (Strg+R): scharf schalten und abspielen; erneut zum Entschärfen",
    # SETTINGS · NOTE FX
    "NOTE FX": "NOTEN-FX", "STYLE": "STIL", "KNOBS": "REGLER", "INTENSITY": "STÄRKE",
    "SIZE": "GRÖSSE", "DECAY": "ABKLINGEN", "PULSE": "PULS", "BEAT FLASH": "BEAT-BLITZ",
    "fire, lightning, water, a tornado, or an 8-bit star over every key you play":
        "Feuer, Blitz, Wasser, ein Tornado oder ein 8-Bit-Stern über jeder gespielten Taste",
    "how many, how far, how long": "wie viele, wie weit, wie lange",
    "a faint flash over the keys on every beat while the song plays; off as it ships":
        "ein leichtes Aufblitzen über den Tasten auf jedem Schlag, während der Song spielt; ab Werk aus",
}


# The view tabs' abbreviations, for a transport bar short of room: German
# keeps them as short as the English so the bar fits the same window.
SHORT = {
    "ALL": "ALLE", "STEP": "STEP", "TRK": "TRK", "ROLL": "ROLL", "SCORE": "NOTEN",
    "KEYS": "TAST", "LNCH": "LNCH", "VERS": "VERS", "NOTE": "NTZ",
    "STP": "STP", "ROL": "ROL", "SCR": "NOT", "KEY": "TAS", "LNC": "LNC", "VER": "VER", "NTS": "NTZ",
}
BY_COMMENT = {"short view tab": SHORT, "empty the whole song": {"CLEAR": "LEER"},
              "skip the tour to the guide's question box": {"ASK": "FRAGEN"}}


def main(path: Path) -> int:
    tree = ET.parse(path)
    missing = []
    for message in tree.getroot().iter("message"):
        source = message.find("source").text or ""
        comment = message.find("comment")
        table = BY_COMMENT.get(comment.text, {}) if comment is not None else DE
        translation = message.find("translation")
        if source in table:
            translation.text = table[source]
            translation.attrib.pop("type", None)
        else:
            missing.append(source)
    body = ET.tostring(tree.getroot(), encoding="unicode")
    path.write_text('<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n' + body + "\n", encoding="utf-8")
    for source in sorted(set(missing)):
        print(f"untranslated: {source!r}")
    return 0


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).with_name("blokkily_de.ts")))
