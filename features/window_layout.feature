Feature: The window's bars auto-hide, and its panels move and size
  The left bar (devices, plugins, project) and the right bar (the mixer)
  auto-hide as they ship: each tucks into a strip at the window's edge while
  the editors are worked, and slides out over them when wanted. Intelligently:
  resting on the strip brings it out, passing over it does not; it stays while
  the pointer is over it, while something in it has the keyboard, while a
  press that began in it is held, and while a menu is open. At first they auto-hide at
  any width; DOCK · WHEN WIDE in SETTINGS lets a window with room
  for both bars beside the editors dock them. The editors' panels move
  by the grip in the margin to their left, the arrangement, the editors and
  the keyboard are each sized by the gap under them, the step grid's track
  rows by the gap under those, and a bar is widened by its inner edge. All of it is remembered,
  and RESET in SETTINGS puts it back. The window is dark as it ships, light
  when THEME says so, or as the desktop is.

  # bdd_window_layout
  Scenario: The bars are tucked away at first
    Given a 1280 px window with the settings Blokkily ships with
    Then the left and right bars are strips at the window's edges, and the editors have the room between them

  # bdd_window_layout
  Scenario: Resting on the edge brings a bar out, and leaving sends it back
    When the pointer rests on the left strip
    Then the left bar slides out over the editors at a usable width, without moving them
    And it stays while the pointer is over it, and while its plugin search has the keyboard
    When the pointer has gone to the editors and nothing in the bar is in use
    Then it tucks away again
    And a pointer only passing over the strip does not bring it out

  # bdd_window_layout
  Scenario: Keys and the tour bring the bars out
    When Ctrl+] is pressed
    Then the mixer is out until the pointer has been in it and left
    And Ctrl+F brings the left bar out with its search
    And while the tour runs both bars are out for it to point at

  # bdd_window_layout
  Scenario: A wide window docks the bars only when asked, and auto-hide off docks one
    When the window is wide enough for both bars beside the editors
    Then both bars are still strips at its edges
    When DOCK · WHEN WIDE is switched on in SETTINGS
    Then both bars are docked, and the editors are narrower by their widths
    And at 1280 px they are strips again
    When the left bar's auto-hide is switched off in SETTINGS at 1280 px
    Then the left bar is docked and the right bar is still a strip

  # bdd_window_layout
  Scenario: Panels move and size
    When the keyboard's grip is dragged above the arrangement
    Then the keyboard is laid out first, the arrangement follows it, and the order is remembered
    When the gap under the keyboard is dragged down
    Then the keyboard is taller by as much, and a double-click gives it back the height its keys want
    When the gap under the step grid is dragged down
    Then the step grid is taller by as much and the tracker and roll have the rest, and the height is remembered
    When the step grid's grip is dragged under the tracker and the roll
    Then the tracker and the roll are laid out first, the step grid under them, and the order is remembered
    And the step grid is still sized, by the gap above it now: dragging it down makes the grid shorter
    Given a song of twelve tracks, with the step grid sized as above
    Then every track's row of the step grid is on screen, and the grid under the rows is still tall enough to press
    When the gap between the tracks' rows and the grid is dragged down
    Then every row is taller, the height is remembered, and a double-click gives back the rows as shipped
    When the gap under the editors is dragged down
    Then the editors are taller by as much, and a double-click lets them fill the window again
    When the gap under the arrangement is dragged up
    Then the arrangement is shorter by as much and its tracks scroll, and a double-click gives every track its lane again
    And each of these gaps, and the track list's edge, shows a sizing cursor under the pointer
    When STEP is chosen
    Then the step grid is shown without the tracker and the roll, with the arrangement and the keyboard
    And the editors sized here keep a height of their own for STEP
    When the docked mixer's inner edge is dragged
    Then the mixer is wider by as much and the width is remembered
    When RESET is pressed in SETTINGS
    Then the panels are in their shipped order and the bars auto-hide again

  # bdd_theme
  Scenario: The window can be light
    Given the window as it ships, dark
    When LIGHT is chosen under THEME in SETTINGS
    Then the window, the bars and the editors are light, and their text and accents keep a readable contrast
    And the choice is remembered, RESET under LAYOUT leaves it, and DARK puts the dark window back
