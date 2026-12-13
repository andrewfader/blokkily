Feature: Clips are split, joined and looped from the keyboard
  Arranging is mostly cutting. Ctrl+E splits a clip at the playhead's bar
  into two clips of the same pattern that play exactly what the one clip
  played, so a split changes nothing that is heard until a piece is moved,
  removed or changed. Ctrl+J joins a clip to the clip of the same pattern
  that continues it, the one after it or else the one it follows, which
  undoes a split and also merges a run laid out by Ctrl+D. Ctrl+Shift+L loops the clip's bars, and
  pressed again turns the loop off. Each acts on the chosen clip, or with no
  clip chosen on the clip under the playhead on the selected track.

  Bouncing moves from Ctrl+E to Ctrl+Shift+R, so hands used to splitting with
  Ctrl+E split here too. A stale Ctrl+E reaching for BOUNCE now makes a split,
  which sounds the same and undoes in one step. Ctrl+L stays solo.

  Split and join are each one step of history; the loop, as ever, is not.
  Where one clip ends and the next begins on the same lane, a seam marks the
  bar line, so back-to-back clips of one pattern read as two.

  Proved by the bdd_clip_split gate (`blokkily --verify --scenario
  clip_split`), which types the keys at the real window, reads every bounce
  back from the written file, plays the loop through the production render
  callback from the CLAP fixture, and saves build/artifacts/clip-split.png.
  The cut and the join themselves are proved on the song by the clip_split_*
  tests (tests/clip_split_tests.cpp).

  # bdd_clip_split
  Scenario: Ctrl+E splits a clip and the song sounds the same
    Given a one-bar pattern placed at bar 1 with 8 repeats on the first track
    When the clip is clicked in bar 5, which puts the playhead there, and Ctrl+E is pressed
    Then the lane holds a clip from bar 1 to 4 and one from bar 5 to 8, both of that pattern, and a seam marks bar 5
    And the piece from bar 5 is chosen
    And the bounce written after the split, read back, is sample-identical to the one written before it
    And one undo gives back the single clip of 8 repeats

  # bdd_clip_split
  Scenario: A split piece can be removed to leave a gap
    Given the clip split at bar 5
    When the piece from bar 5 is chosen and Delete is pressed
    Then bars 5 to 8 are silent in the bounce and bars 1 to 4 still sound

  # bdd_clip_split
  Scenario: Ctrl+J joins the pieces back
    Given the clip split at bar 5, the first piece chosen
    When Ctrl+J is pressed
    Then one clip covers bars 1 to 8 as 8 whole repeats, and it is chosen
    And Ctrl+D then Ctrl+J on a one-bar clip leaves one clip of two repeats

  # bdd_clip_split
  Scenario: Ctrl+J straight after Ctrl+E puts the clip back
    Given a clip just split with Ctrl+E, so the piece from the cut is chosen
    When Ctrl+J is pressed
    Then that piece joins the piece before it into the one clip it was, chosen, and the bounce is unchanged

  # bdd_clip_split
  Scenario: Clips of different patterns do not join
    Given VERSE at bar 1 and CHORUS at bar 2 on one track, VERSE chosen
    When Ctrl+J is pressed
    Then both clips remain and a notice says why

  # bdd_clip_split
  Scenario: A split mid-pattern keeps playing from where it was
    Given a two-bar pattern at bar 1 with 2 repeats and the playhead in bar 2
    When Ctrl+E is pressed with nothing chosen and that track selected
    Then the clips start at bars 1 and 2, and the bounce is unchanged

  # bdd_clip_split
  Scenario: Ctrl+E with the playhead outside every clip says so
    Given nothing chosen and the playhead in an empty bar of the selected track
    When Ctrl+E is pressed
    Then nothing is split and a notice names the track
    Given VERSE chosen at bar 10 and the playhead in HOOK, another clip of that lane
    When Ctrl+E is pressed
    Then nothing is split and a notice says the playhead is not inside the chosen clip

  # bdd_clip_split
  Scenario: Cuts fall on the bar lines inside a clip
    Given the playhead in the first bar of a two-bar clip
    When Ctrl+E is pressed
    Then nothing is split and a notice says a clip splits after its first bar
    Given the playhead in a one-bar clip
    When Ctrl+E is pressed
    Then nothing is split and a notice says a one-bar clip has no bar line inside it

  # bdd_clip_split
  Scenario: Ctrl+Shift+L loops the chosen clip
    Given a two-bar clip at bar 3 chosen and LOOP off
    When Ctrl+Shift+L is pressed
    Then LOOP is lit, IN is bar 3 and OUT is bar 5, and the ruler marks them
    And the transport, played from bar 3 through the deterministic buffer pump, wraps back to bar 3 and never reaches bar 5
    When Ctrl+Shift+L is pressed again
    Then LOOP is off
    And LOOP's hint names Ctrl+Shift+L, and the takes' SPLIT hint names Ctrl+E

  # bdd_clip_split
  Scenario: Ctrl+Shift+L with nothing chosen loops the playhead's bar
    Given nothing chosen and the playhead in bar 7
    When Ctrl+Shift+L is pressed
    Then LOOP is lit with IN at bar 7 and OUT at bar 8
    When Ctrl+Shift+L is pressed again
    Then LOOP is off

  # bdd_clip_split
  Scenario: Bouncing has moved to Ctrl+Shift+R
    When Ctrl+Shift+R is pressed
    Then the bounce dialog opens, and BOUNCE's hint names Ctrl+Shift+R
    When it is closed and Ctrl+E is pressed with the playhead in bar 5 of the first track
    Then the clip there is split, and the bounce dialog stays closed

  # bdd_clip_split
  Scenario: A split clip is saved and reopened split
    Given the clip split at bar 5 and the two-bar clip split at bar 2
    When the project is saved and reopened
    Then the lane still holds the two clips and the bounce is unchanged

  # clip_split_round_trip
  Scenario: Joining is the exact inverse of splitting
    Given a clip of 8 repeats, and a clip already trimmed at its front
    When each is split strictly inside it and the pieces are joined
    Then each is exactly the clip it was, and a split outside a clip is refused

  # clip_split_join_rules
  Scenario: Only pieces that continue each other join
    Then clips of different patterns or tracks, with a gap between them, that do not continue in the pattern, or that are takes, do not join
    And a join longer than 64 repeats is refused
    And a run of whole repeats laid end to end joins into one clip of whole repeats

  # clip_split_project
  Scenario: A split clip survives the project file
    Given a clip split mid-pattern
    When the project is saved and parsed again
    Then both pieces come back with their offset and length

  # clip_split_seams
  Scenario: A split plays what the clip played, whatever sounds at the seam
    Given a phrase with a note nudged ahead of the bar, a note held over the bar line and a note that plays every other loop
    And a clip of it that follows another placement of the same phrase
    When the clip is split on a bar line, or mid-bar, or split twice
    Then the track plays exactly the notes it played before, each as long as it was
    And on a bar line both pieces are whole repeats, with nothing cut
    When a piece is moved away from its other half
    Then it lets go of a note held at its cut, as a clip of its own does
