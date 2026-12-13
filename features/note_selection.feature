Feature: Several notes are chosen in the piano roll and edited together
  Shift-click adds a note to the notes chosen, or takes it away; Shift-drag
  from an empty place draws a band that chooses the notes inside it; Ctrl+A
  chooses every note of the part, Ctrl+Shift+A the ones not chosen, and a
  Shift-click on a key of the roll's keyboard every note of that pitch.
  Chosen notes are amber and outlined, and a key whose notes are all chosen
  is washed amber. While notes are chosen the cursor's step is not lit, since
  the keys change only what is chosen.
  Escape lets them go.

  What is chosen is what every note key changes. Dragging one of them moves
  them all, by steps and by keys; Delete removes them; Shift+Up and
  Shift+Down (Ctrl for octaves) transpose them; Alt+Left and Alt+Right nudge
  them a tick earlier or later; Alt+Up and Alt+Down make each a step longer
  or shorter; Ctrl+C copies them and Ctrl+V pastes them with the earliest on
  the cursor's step; Ctrl+D repeats them straight after themselves, on the
  next beat. The pasted or repeated notes are the ones chosen. Notes that
  start together on a step sound as one chord, so a nudge moves the chord in
  time as one. Each edit is one step of history. Moving the cursor to a step
  none of them is on lets them go, so a key meant for that step never edits
  them.

  # bdd_note_selection
  Scenario: Shift-clicks choose notes
    Given four notes in the roll
    When two of them are Shift-clicked
    Then those two are chosen and no note has changed

  # bdd_note_selection
  Scenario: Dragging a chosen note moves them all
    When one of the two is dragged a step right and two keys up
    Then both have moved a step right and two keys up, and are still chosen
    And one undo puts them back

  # bdd_note_selection
  Scenario: A band chooses, Delete removes
    When a band is Shift-dragged across the first three notes
    Then those three are chosen and the fourth is not
    When Delete is pressed
    Then only the fourth note is left, and undo brings the others back

  # bdd_note_selection
  Scenario: Every note is copied, pasted and transposed
    When Ctrl+A, Ctrl+C, the cursor on step 3 and Ctrl+V
    Then a copy of the four notes starts on step 3, chosen
    When Shift+Up is pressed
    Then the pasted notes are a semitone higher and the first four are not

  # bdd_note_selection
  Scenario: Moving the cursor elsewhere lets the notes go
    Given every note chosen
    When the cursor is put on a step none of them is on
    Then no note is chosen

  # bdd_note_selection
  Scenario: Alt+Up lengthens every chosen note, Alt+Down shortens them
    Given four quarter-step notes in the roll, two of them chosen with Shift-clicks
    When Alt+Up is pressed
    Then both chosen notes are a step longer, the other two are unchanged, and the tracker shows the new lengths
    And one undo puts both back
    When Alt+Down is pressed
    Then both chosen notes are as short as a note gets, 30 ticks, and the other two are unchanged

  # bdd_note_selection
  Scenario: Alt+Right nudges the chosen notes late together
    Given every note chosen with Ctrl+A
    When Alt+Right is pressed three times
    Then every note plays 3 ticks after its step, and the inspector's MICRO reads +3 on each of them
    When Alt+Left is pressed
    Then every note plays 2 ticks after its step

  # bdd_note_selection
  Scenario: Ctrl+D repeats a phrase after itself, on the beat
    Given notes chosen at steps 0 and 2, each a step long, in a 32-step part
    When Ctrl+D is pressed
    Then notes also start at steps 4 and 6, those are the ones chosen, and the clipboard still holds what was last copied
    And one undo removes the copy alone

  # bdd_note_selection
  Scenario: A repeat that would run past the end of the part is left out
    Given a note chosen on each of the last two steps of the part
    When Ctrl+D is pressed
    Then nothing is added and there is no step of history to undo
    And a warning says there is no room to repeat the chosen notes

  # bdd_note_selection
  Scenario: Shift-clicking a key chooses every note of that pitch
    Given C4 on steps 0, 4 and 8 and E4 on steps 2 and 6
    And the cursor on the E4 at step 6
    When the C4 key of the roll's keyboard is Shift-clicked
    Then the three C4 notes are chosen and neither E4 is, the key is marked, nothing sounded and the pattern did not change
    And only the chosen notes are amber: the E4 under the cursor looks like the E4 left alone
    When the C4 key is Shift-clicked again
    Then no note is chosen

  # bdd_note_selection
  Scenario: Ctrl+Shift+A chooses the rest, Escape lets go
    Given the three C4 notes chosen
    When Ctrl+Shift+A is pressed
    Then only the two E4 notes are chosen
    When the keys sheet is open, or the tour is running, and Escape is pressed
    Then the sheet closes, or the tour ends, and the two E4 notes stay chosen
    When Escape is pressed
    Then no note is chosen and the pattern is unchanged

  # bdd_note_selection
  Scenario: Without notes chosen the keys still edit the step
    Given nothing chosen and the cursor on a written step
    When Alt+Up and Ctrl+D are pressed
    Then that step is a step longer and the next row holds a copy, as before
