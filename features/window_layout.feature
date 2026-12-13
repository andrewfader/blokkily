Feature: The window's bars auto-hide, and its panels move and size
  The left bar (devices, plugins, project) and the right bar (the mixer)
  auto-hide as they ship: each tucks into a strip at the window's edge while
  the editors are worked, and slides out over them when wanted. Intelligently:
  resting on the strip brings it out, passing over it does not; it stays while
  the pointer is over it, while something in it has the keyboard, while a
  press that began in it is held, and while a menu is open. At first they auto-hide at
  any width; DOCK · WHEN WIDE in SETTINGS lets a window with room
  for both bars beside the editors dock them. The editors' panels move
  by the grip in the margin to their left, the keyboard is sized by the gap
  under it, and a bar is widened by its inner edge. All of it is remembered,
  and RESET in SETTINGS puts it back. Alt and a number pick a view, in the
  order of the chips; Ctrl+, opens SETTINGS and goes back; Ctrl+T adds a
  track. The window is dark as it ships, light when THEME says so, or as the
  desktop is.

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
    When the edge under the step grid's track list is dragged up
    Then the pointer over it shows the up-and-down arrows, the track list alone is shorter by as much and scrolls, and the height is remembered
    When it is dragged down past its rows
    Then the track list is bigger by as much, every row taller and none scrolled, the detailed grid keeps its height, and the height is remembered
    And the rows stop at 48 px each, and a double-click gives back 16 px rows
    When the gap under the step grid is dragged down
    Then the step grid is taller by as much and the tracker and roll have the rest, and the height is remembered
    When the step grid's grip is dragged under the tracker and the roll
    Then the tracker and the roll are laid out first, the step grid under them, and the order is remembered
    And the step grid is still sized, by the gap above it now: dragging it down makes the grid shorter
    When the docked mixer's inner edge is dragged
    Then the mixer is wider by as much and the width is remembered
    When RESET is pressed in SETTINGS
    Then the panels are in their shipped order and the bars auto-hide again

  # bdd_window_layout
  Scenario: Alt and a number pick a view
    Given the ALL view
    When Alt+4 is pressed
    Then PIANO is lit, the piano roll fills the editors at a usable size, and no note was written
    When Alt+7 is pressed
    Then the scene launcher is shown
    When the assistant's prompt has the keyboard and Alt+3 is pressed
    Then the view does not change
    When Ctrl+, is pressed twice
    Then SETTINGS opens and then the launcher is back

  # bdd_window_layout
  Scenario: A view chip says its full name and key
    Given the default 1280-pixel window where the chips are short
    Then the LAUNCH chip's hint names the scene launcher and Alt+7

  # bdd_window_layout
  Scenario: Ctrl+T adds a track
    When Ctrl+T is pressed
    Then the song has one more track, selected, with a strip in the mixer, and one undo removes it

  # bdd_theme
  Scenario: The window can be light
    Given the window as it ships, dark
    When LIGHT is chosen under THEME in SETTINGS
    Then the window, the bars and the editors are light, and their text and accents keep a readable contrast
    And the choice is remembered, RESET under LAYOUT leaves it, and DARK puts the dark window back
