# Feature fragment: the chosen clip answers the editing keys. A clip clicked
# on the arrangement is outlined, and Delete, Ctrl+D, Alt+Left/Right and
# Escape act on it (features/clip_drag_and_copy.feature, # bdd_clip_keys).

if(BLOKKILY_BUILD_GUI AND BLOKKILY_BUILD_TESTS)
    target_sources(blokkily PRIVATE src/app/verify/scenario_clip_keys.cpp)
    # Keys typed at the real window, the run Ctrl+D builds read back from a
    # bounce through the CLAP fixture.
    add_test(NAME bdd_clip_keys
        COMMAND blokkily --verify --scenario clip_keys
            --clap-fixture $<TARGET_FILE:blokkily_test_clap>
            --export ${CMAKE_BINARY_DIR}/artifacts/clip-keys.wav
            --screenshot ${CMAKE_BINARY_DIR}/artifacts/clip-keys.png)
    set_tests_properties(bdd_clip_keys PROPERTIES
        LABELS "bdd;e2e;integration;screenshot;clap;export"
        ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}" TIMEOUT 120)
endif()
