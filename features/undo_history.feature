Feature: History is a tree that can be gone back along to any step
  UNDO and REDO step along history as they always did. An edit made after an
  undo no longer throws the steps undone away: it starts a branch beside
  them, and they stay. HISTORY (Ctrl+H, or a right-click on UNDO) lists every
  step in the order it was made, each named by what it changed, a branch
  indented under the step it went on from; the step the song is at is lit.
  A click on any step puts the song as it was there, whichever branch it is
  on, and redo then follows the way it was reached.

  UNDO and REDO say what they will take back or bring again when the pointer
  rests on them, in the words the HISTORY panel uses, and an undo or a redo
  from the keys or the chips leaves a short notice naming the step. A run of
  undos leaves one notice, naming the last step taken back, so a producer
  pressing Ctrl+Z can see where the song has got to before pressing again.

  # bdd_undo_history
  Scenario: An edit after an undo starts a branch
    Given the first track renamed ONE, then TWO, then turned down to -6 dB
    When two steps are undone and the track is turned down to -12 dB
    Then the song is ONE at -12 dB with nothing to redo
    And the history lists five steps, TWO and -6 dB on the first line and -12 dB on a branch under ONE

  # bdd_undo_history
  Scenario: Any step can be gone back to
    When the step that renamed it TWO is chosen
    Then the track is TWO at 0 dB, and redo turns it down to -6 dB
    When it is undone back to ONE and redone
    Then redo follows the line last taken, to TWO

  # bdd_undo_history
  Scenario: The HISTORY panel goes to a step
    When Ctrl+H is pressed
    Then the HISTORY panel lists the steps
    When the branch's step is clicked
    Then the track is ONE at -12 dB
    And Ctrl+H closes the panel

  # bdd_undo_history
  Scenario: UNDO names the step it will take back
    Given a track renamed ONE and then TWO
    When the pointer rests on UNDO
    Then its hint names "Track renamed TWO" and Ctrl+Z

  # bdd_undo_history
  Scenario: An undo says what came back
    When Ctrl+Z is pressed
    Then the track is called ONE and a notice reads "Undid · Track renamed TWO"
    And REDO's hint names "Track renamed TWO"
    When Ctrl+Shift+Z is pressed
    Then the track is called TWO and the notice reads "Redid · Track renamed TWO"

  # bdd_undo_history
  Scenario: A run of undos shares one notice
    Given the track renamed RED, then GREEN, then BLUE
    When Ctrl+Z is pressed three times
    Then exactly one undo notice is shown, and it reads "Undid · Track renamed RED"

  # bdd_undo_history
  Scenario: Undo after CLEAR says the song came back
    Given a song with two tracks, cleared with CLEAR
    When UNDO is clicked
    Then both tracks are back and a notice reads "Undid · Song cleared"

  # bdd_undo_history
  Scenario: Deleting a track from an empty song is not a clear
    Given a cleared song with a second track added
    When the second track is deleted
    Then UNDO's hint names "Track deleted", not "Song cleared"

  # bdd_undo_history
  Scenario: A clip edit is named for what it did to the clip
    Given a cleared song with its one clip
    When the clip is lengthened, split, joined again, shortened and moved
    Then after each, UNDO's hint names "Clip lengthened", "Clip split",
      "Clips joined", "Clip shortened" and "Clip moved" in turn

  # bdd_undo_history
  Scenario: Nothing to undo says so
    Given a fresh song
    Then UNDO is dimmed and its hint says there is nothing to undo
    And REDO's hint says there is nothing to redo
    And either dimmed chip still listens for the pointer, so its hint can be seen
    And a click on UNDO changes nothing and leaves no notice

  # bdd_undo_history
  Scenario: A step is named for the notes and the pattern it changed
    Given a cleared song
    When a step is lit, a second voice is added to it, and the step is put out
    Then UNDO says a note was added, a note was added, and 2 notes were removed, never that the song was cleared
    When the pattern is made longer
    Then UNDO says the pattern's length changed, not that its clip was lengthened
