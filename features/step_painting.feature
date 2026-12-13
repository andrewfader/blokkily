Feature: Steps are painted by dragging and erased with the right button
  Sixteen hats should not take sixteen clicks. In the step grid and in the
  track list above it, the press decides what a stroke does: on a dark step
  it lights steps, on a lit one it clears them, and the right button always
  clears, as it erases in the arrangement, the roll and the tracker. Every
  step the pointer then crosses takes that state, so a click without a drag
  still toggles one step. Only the first step a stroke lights is heard, and
  the whole stroke is one step of history. Shift and Ctrl keep their meanings:
  Shift puts the cursor on a step, Ctrl takes the song there.

  # bdd_step_painting
  Scenario: A drag across empty steps lights each one
    Given an empty 16-step pattern on a track with an instrument
    When the pointer presses step 1 in the rendered step grid and drags to step 4
    Then steps 1 to 4 are lit in the step grid, hold notes in the tracker and show in the piano roll
    And the render through the production callback has four hits, one per step
    And one undo takes all four away

  # bdd_step_painting
  Scenario: A drag that starts on a lit step clears what it crosses
    Given steps 1 to 8 lit
    When the pointer drags from step 3 to step 6
    Then steps 3 to 6 are dark and the rest still lit

  # bdd_step_painting
  Scenario: A click still toggles one step
    When an empty step is clicked and released without moving
    Then only that step is lit, and clicking it again clears it

  # bdd_step_painting
  Scenario: The right button erases
    Given step 5 lit
    When step 5 is right-clicked, and a right drag crosses steps 6 to 8 that were lit
    Then steps 5 to 8 are dark

  # bdd_step_painting
  Scenario: The track list paints too
    Given two tracks in the track list
    When the pointer drags along the second track's row from step 1 to step 4
    Then the second track's part has steps 1 to 4 and the first track's part is unchanged
    And a right-click on the second track's step 2 clears it

  # bdd_step_painting
  Scenario: Modifier clicks keep their meaning
    When a step is Shift-clicked
    Then the cursor is on it and no step changed
    When a step is Ctrl-clicked
    Then the playhead is on that step and no step changed
    When a lit step is right-clicked with Ctrl held
    Then it is dark and the playhead has not moved
    When a step of the second track's row in the track list is Shift-clicked
    Then that track is selected, the cursor is on the step and no step changed
    When a step of the first track's row is Ctrl-clicked
    Then that track is selected, the playhead is on the step and no step changed

  # bdd_step_painting
  Scenario: A stroke stays on the pattern it began on
    Given a stroke has lit steps 1 and 2 of the open pattern
    When the song moves on to another pattern before the pointer is let go, as FOLLOW does while playing
    And the pointer drags on to step 4
    Then the first pattern keeps only steps 1 and 2 and the other pattern is untouched
    And one undo takes the stroke back

  # bdd_step_painting
  Scenario: A scrolled grid paints the steps in view
    Given an eight-bar pattern with the step grid scrolled to its end
    When the pointer drags across steps 121 to 124 in the grid
    And across steps 125 to 128 on the second track's row of the track list
    Then exactly those steps are lit, each on its own track's part
