Feature: Every key the window answers is listed in it
  The keys are many, more than the hint line can say at once. Ctrl+/ or
  the ? beside HELP opens a sheet over the window that
  lists them by what they act on - transport, writing notes, steps and
  tracker, chosen notes, clips, tracks, views, the mouse, file and window -
  each with what it does. A search at its top finds a key by its name or by
  what it does. Escape, Return, a click outside it, or the same key again
  closes it, and the editors have the keyboard back.

  The sheet is the window's one list of keys: a test walks every shortcut the
  window answers and holds the sheet to it both ways, and holds the guide's
  keyboard table to the sheet, so neither can drift from what the keys do.

  # bdd_window_layout
  Scenario: Ctrl+/ lists the keys
    When Ctrl+/ is pressed
    Then a sheet of the window's keys is open at a readable size, naming Ctrl+M and what it does
    And a scroll bar shows when its rows run past the window
    When Escape is pressed
    Then it is closed
    When the ? beside HELP is clicked
    Then it opens again, and the ? is lit

  # bdd_window_layout
  Scenario: The sheet lists the keys that write notes
    When Ctrl+/ is pressed
    Then the WRITING NOTES group names Z to M and Q to I at a readable size
    And its search has the keyboard

  # bdd_window_layout
  Scenario: The sheet finds a key by what it does
    Given the keys sheet is open
    When "solo" is typed
    Then only the solo rows are listed, the search field has not moved, and no note was written
    When Escape is pressed
    Then the sheet is closed and typing Z writes a note on the selected step

  # bdd_window_layout
  Scenario: No key goes unlisted
    Then every Shortcut the window answers has a row in the sheet with the same keys
    And every window-wide row in the sheet is answered by a Shortcut
    And the guide's keyboard table lists exactly the sheet's keys, each with the sheet's words for it
