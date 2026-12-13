# Feature fragment: one feel for every dial and fader
# (features/song_and_mixer.feature, the scenarios tagged bdd_dials). A press
# on the handle takes hold without a jump, Shift-drag moves at a tenth,
# a double-click resets, and a ValueDial's readout takes a typed value.

if(BLOKKILY_BUILD_GUI AND BLOKKILY_BUILD_TESTS)
    target_sources(blokkily PRIVATE src/app/verify/scenario_dials.cpp)
    # The rendered mixer driven by pointer and keys; each move heard through
    # the production callback and counted in the history.
    add_test(NAME bdd_dials
        COMMAND blokkily --verify --scenario dials
            --clap-fixture $<TARGET_FILE:blokkily_test_clap>
            --screenshot ${CMAKE_BINARY_DIR}/artifacts/dials.png)
    set_tests_properties(bdd_dials PROPERTIES
        LABELS "bdd;e2e;integration;screenshot;clap;mixer;metronome"
        ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}" TIMEOUT 120)
endif()
