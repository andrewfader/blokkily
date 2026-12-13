Feature: Clips are dragged, copied and pasted on the arrangement
  A clip pressed and let go where it was opens, as it always did. Dragged
  along its lane it moves to where it is let go, an outline marking the bars
  it would cover; dragged with Ctrl held it is copied there, the original
  staying. A clip chosen by a click is copied by Ctrl+C, and Ctrl+V pastes
  it at the playhead's bar on the selected track, as that track's part of the
  same pattern, where the bars are free. Each is one step of history.

  A clicked clip is chosen, outlined in ink, and the editing keys act on it
  rather than on a step of its pattern that may not be on screen: Delete
  removes it, Ctrl+D lays it out again straight after itself and chooses the
  copy, so pressing again builds a run, and Alt+Left/Right move it a bar.
  A click on an empty bar chooses the clip it placed, lengthened or moved.
  Escape, or a press in an editor, lets it go and hands the keys back to the
  step; the playhead opening another part as it moves on does not. Choosing
  is not an edit: it is no step of history and is not saved.

  # bdd_edit_once_see_everywhere
  Scenario: A clip dragged along its lane moves there
    Given a clip at bar 3 and nothing at bars 6 and 7
    When it is dragged to bar 6, an outline marking where it would land
    Then it starts at bar 6 and bar 3 is empty
    And undo puts it back

  # bdd_edit_once_see_everywhere
  Scenario: A clip dragged with Ctrl is copied there
    When the clip at bar 3 is dragged to bar 6 with Ctrl held
    Then there is a clip of the same pattern at bar 3 and at bar 6

  # bdd_edit_once_see_everywhere
  Scenario: A clip copied and pasted onto another track
    Given the clip at bar 3 of the first track chosen by a click
    When Ctrl+C is pressed, the second track is selected, the playhead is put at bar 7 and Ctrl+V is pressed
    Then the second track has a clip at bar 7 playing its own part of the same pattern

  # bdd_clip_keys
  Scenario: A clicked clip is drawn as chosen
    Given a two-bar clip at bar 3 on the first track
    When it is clicked
    Then bars 3 and 4 of the first track are outlined as chosen, and no other bar is
    And with the pointer on the lanes the hint line names Ctrl+D, Delete and the Alt arrows, readable in full

  # bdd_clip_keys
  Scenario: Delete removes the chosen clip, not a step of its pattern
    Given that clip chosen, its pattern holding a note on step 1
    When Delete is pressed
    Then bar 3 is empty, the pattern still holds its note on step 1, and nothing is outlined
    And one undo brings the clip back

  # bdd_clip_keys
  Scenario: Ctrl+D lays the chosen clip out again after itself
    Given the two-bar clip at bar 3 chosen and bars 5 to 8 free
    When Ctrl+D is pressed twice
    Then clips of the same pattern start at bars 3, 5 and 7, and the one at bar 7 is chosen
    And the bounce, read back from the written file, has the pattern's note in bars 3, 5 and 7 and silence in bar 9
    And two undos leave only the clip at bar 3

  # bdd_clip_keys
  Scenario: Ctrl+D with no room says so
    Given clips at bars 1 and 2, the first one bar long and chosen
    When Ctrl+D is pressed
    Then nothing moved and a notice names the track

  # bdd_clip_keys
  Scenario: The choice follows its track, and undoing the move lets it go
    Given the drum clip at bar 1 chosen and a lead clip also at bar 1
    When the drum track is moved above the lead
    Then the drum clip is still the chosen one, now on the first track
    When the move is undone
    Then nothing is chosen, rather than the lead clip that now sits on the first track at bar 1

  # bdd_clip_keys
  Scenario: Alt+Right moves the chosen clip a bar
    When Alt+Right is pressed on the clip chosen at bar 3
    Then it starts at bar 4 and is still chosen
    And when the next bars are taken, Alt+Right leaves it where it is

  # bdd_clip_keys
  Scenario: A press in an editor hands the keys back to the step
    Given a chosen clip
    When a step-grid cell is clicked and Delete is pressed
    Then that step is cleared and the clip remains
    And Escape on a chosen clip lets it go without changing the song

  # bdd_clip_keys
  Scenario: The playhead moving into a shorter part keeps the choice
    Given the step cursor on step 21 of a two-bar part and its clip at bar 3 chosen
    When the playhead is put at bar 9, where a one-bar part of the same track opens and pulls the cursor back
    Then the clip at bar 3 is still outlined as chosen
    And Delete removes that clip, not a step of the part now open

  # bdd_clip_keys
  Scenario: A press that places a clip chooses that clip
    Given the clip at bar 3 chosen
    When an empty bar of the same track is Ctrl-clicked, placing a clip there
    Then the new clip is outlined as chosen and the clip at bar 3 is not
    And Delete removes the new clip

  # bdd_clip_keys
  Scenario: Notes chosen after a clip take the keys from it
    Given a chosen clip
    When Ctrl+A chooses the notes of the open part
    Then the clip is let go, and its outline is gone
    When Delete is pressed
    Then the notes are removed and the clip stays on its bars
