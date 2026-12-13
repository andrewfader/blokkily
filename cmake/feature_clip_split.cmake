# Feature fragment: clips split, joined and looped from the keyboard
# (features/clip_split_and_join.feature). Ctrl+E splits the clip at the
# playhead, Ctrl+J joins it to the piece that continues it, Ctrl+Shift+L
# loops its bars, and BOUNCE has moved to Ctrl+Shift+R.

if(BLOKKILY_BUILD_TESTS)
    # The cut and the join on the song, and a split clip in the project file.
    add_executable(blokkily_clip_split_tests tests/clip_split_tests.cpp)
    target_link_libraries(blokkily_clip_split_tests PRIVATE blokkily_core)
    target_compile_options(blokkily_clip_split_tests PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic;-Werror>)
    foreach(clip_split_case round_trip join_rules project seams)
        add_test(NAME clip_split_${clip_split_case}
            COMMAND blokkily_clip_split_tests ${clip_split_case})
        set_tests_properties(clip_split_${clip_split_case} PROPERTIES
            LABELS "unit;song;project;clip_split"
            ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 60)
    endforeach()
endif()

if(BLOKKILY_BUILD_GUI AND BLOKKILY_BUILD_TESTS)
    target_sources(blokkily PRIVATE src/app/verify/scenario_clip_split.cpp)
    # Keys typed at the real window; every bounce read back from its file and
    # compared sample for sample, the loop heard through the buffer pump.
    add_test(NAME bdd_clip_split
        COMMAND blokkily --verify --scenario clip_split
            --clap-fixture $<TARGET_FILE:blokkily_test_clap>
            --project ${CMAKE_BINARY_DIR}/artifacts/clip-split.blok
            --export ${CMAKE_BINARY_DIR}/artifacts/clip-split.wav
            --screenshot ${CMAKE_BINARY_DIR}/artifacts/clip-split.png)
    set_tests_properties(bdd_clip_split PROPERTIES
        LABELS "bdd;e2e;integration;screenshot;clap;export;project"
        ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}" TIMEOUT 180)
endif()
