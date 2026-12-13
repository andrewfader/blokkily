Feature: The hint line says what is under the pointer
  A strip along the foot of the window says what the pointer rests on: a
  button's job and its key, or the gestures of the editor under it, as
  "SHIFT+CLICK lengthens". Holding Shift, Ctrl or Alt lights the gestures that
  modifier unlocks and dims the rest, so a producer sees what a held key will
  do before the click. While a fader or dial is dragged the line reads its
  value, in the very words the strip shows. The editors' headers no longer
  squeeze their help into a line too small to read. The line can be turned
  off in SETTINGS, which gives the editors its room and brings the buttons'
  tooltips back.

  # bdd_hint_line
  Scenario: Resting on a button says what it does and its key
    Given the default 1280x1080 window with the hint line on
    When the pointer rests on the SAVE chip
    Then the hint line reads its hint naming Ctrl+S, not cut short, and the line has usable width and height
    When the pointer rests on the play button, which is not a chip
    Then the hint line reads "Play / pause (Space)"

  # bdd_hint_line
  Scenario: Each editor lists its gestures where the pointer is
    When the pointer moves over an empty bar of the arrangement
    Then the hint line names the arrangement and lists click, Ctrl+click, Shift+click and right-click, none cut short
    When it moves over the piano roll
    Then it lists drawing, moving, lengthening, right-click erasing and Shift choosing
    When it moves over the tracker
    Then it lists the note keys, Ctrl+arrows for the octave and Tab for the next channel, none cut short
    When it moves over the roll's keys
    Then it lists every wheel gesture: scrolling, by octave with Shift, zooming keys with Alt and steps with Ctrl
    When it moves over the ruler, the step grid and a fader
    Then each names itself and lists its own gestures
    When it moves over the fader's readout
    Then it lists a double-click typing a value
    When the view changes from the keyboard and the piano roll is put away under the still pointer
    Then the line no longer speaks for the roll

  # bdd_hint_line
  Scenario: Holding a modifier lights the gesture it unlocks
    Given the pointer over the arrangement
    When Shift is held
    Then the Shift+click entry is lit and the others are dimmed
    When Shift is let go
    Then every entry reads at normal weight
    And a modifier held when the window loses the keyboard is let go with it
    And a modifier held when the producer switches to another application is let go too

  # bdd_hint_line
  Scenario: Dragging a fader shows its value as it moves
    When the first strip's gain is dragged
    Then the hint line's value reads the same dB text as the strip's readout, at every step of the drag
    And once it is let go, with the pointer still on the fader, the value is gone and its gestures remain

  # bdd_hint_line
  Scenario: The editors' headers carry no elided hints
    Then no hint label remains in the editor, arrangement, tracker, roll or step-grid headers, and the header controls have the room

  # bdd_hint_line
  Scenario: The hint line can be turned off and tooltips come back
    When HINT LINE is turned off in SETTINGS
    Then the strip is gone, the editors are 22 px taller, the choice is remembered, and resting on a chip shows its tooltip
    And resting on the play button shows its tooltip too
