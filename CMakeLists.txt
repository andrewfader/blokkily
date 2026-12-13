cmake_minimum_required(VERSION 3.25)
project(blokkily VERSION 0.4.2 LANGUAGES C CXX)

# Rebuilds across many worktrees are dominated by JUCE and Qt, so use ccache
# whenever it is installed; it is never required. An explicit launcher given
# on the command line wins.
find_program(BLOKKILY_CCACHE ccache)
if(BLOKKILY_CCACHE)
    if(NOT CMAKE_C_COMPILER_LAUNCHER)
        set(CMAKE_C_COMPILER_LAUNCHER "${BLOKKILY_CCACHE}")
    endif()
    if(NOT CMAKE_CXX_COMPILER_LAUNCHER)
        set(CMAKE_CXX_COMPILER_LAUNCHER "${BLOKKILY_CCACHE}")
    endif()
endif()

add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth)
# The audio output is written for RtAudio 6 (errors returned, not thrown;
# devices by id). Older ones - Ubuntu 24.04 packages 5.2 - are refused here
# rather than failing to compile playback.cpp.
pkg_check_modules(RTAUDIO REQUIRED IMPORTED_TARGET rtaudio>=6)
pkg_check_modules(RTMIDI REQUIRED IMPORTED_TARGET rtmidi)
# RtMidi's Windows backend is WinMM, which its .pc file leaves to the
# static-only Libs.private.
if(WIN32)
    set_property(TARGET PkgConfig::RTMIDI APPEND PROPERTY INTERFACE_LINK_LIBRARIES winmm)
endif()

# windows.h otherwise defines min and max as macros, which break std::min
# and std::max everywhere it is included.
if(WIN32)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# A SongEngine holds its event queues inline (about 800 KB), and the tests
# keep engines on the stack. MSVC gives the main thread 1 MB, where Linux and
# macOS give 8 MB, so two engines in one frame overflowed it; match the others.
if(MSVC)
    add_link_options($<$<STREQUAL:$<TARGET_PROPERTY:TYPE>,EXECUTABLE>:/STACK:8388608>)
    # Sources are UTF-8, and so are the strings the interface shows ("vii°");
    # MSVC otherwise reads and encodes them in the system code page.
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BLOKKILY_BUILD_TESTS "Build unit tests" ON)
option(BLOKKILY_BUILD_GUI "Build the Qt Quick prototype" ON)
option(BLOKKILY_COVERAGE "Instrument application sources for gcov coverage" OFF)

add_library(blokkily_core
    src/model/pattern.cpp
    src/model/song.cpp
    src/model/tuning.cpp
    src/model/scale.cpp
    src/model/keyboard.cpp
    src/project/midi_file.cpp
    src/project/project.cpp
    src/project/paths.cpp
    src/project/record_io.cpp
    src/project/records_core.cpp
    src/plugins/clap_catalog.cpp
    src/plugins/clap_instance.cpp
    src/plugins/dynamic_library.cpp
    src/plugins/plugin_scan.cpp
    src/instruments/soundfont_catalog.cpp
    src/instruments/soundfont_synth.cpp
    src/audio/playback.cpp
    src/audio/event_timeline.cpp
    src/audio/mixer.cpp
    src/audio/song_engine.cpp
    src/audio/wave_file.cpp
    src/audio/bounce.cpp
    src/plugins/vst3_instance.cpp
    src/sequencer/scheduler.cpp
    src/sequencer/take.cpp
    src/midi/midi_input.cpp
    src/midi/midi_output.cpp
    src/midi/midi_out_instrument.cpp
    src/notation/duration.cpp
    src/notation/lyrics.cpp
    src/notation/pattern_bridge.cpp
    src/notation/signature.cpp
    src/notation/spelling.cpp
)
target_include_directories(blokkily_core PUBLIC include PRIVATE third_party/clap/include)
target_link_libraries(blokkily_core PRIVATE ${CMAKE_DL_LIBS})
target_link_libraries(blokkily_core PUBLIC PkgConfig::FLUIDSYNTH)
target_link_libraries(blokkily_core PUBLIC PkgConfig::RTAUDIO)
# JACK is played through directly (playback.cpp): RtAudio cannot follow a
# server that changes its block size, which PipeWire's JACK does. RtAudio
# already needs libjack on Linux, so it is required there.
if(UNIX AND NOT APPLE)
    pkg_check_modules(JACK REQUIRED IMPORTED_TARGET jack)
    target_link_libraries(blokkily_core PRIVATE PkgConfig::JACK)
    target_compile_definitions(blokkily_core PRIVATE BLOKKILY_HAVE_JACK=1)
endif()
target_link_libraries(blokkily_core PRIVATE PkgConfig::RTMIDI)

# Floating guide (feature/staff-notation): continuous narration of user/MCP
# actions, the mascot overlay, interactive lessons, Q&A, guide-performed
# actions. Qt-free core (event bus, narrator, dispatcher, lessons, LLM
# client); the QObject bridge joins the GUI target below.
target_sources(blokkily_core PRIVATE
    src/guide/event_bus.cpp
    src/guide/narrator.cpp
    src/guide/action_dispatcher.cpp
    src/guide/lesson.cpp
    src/guide/llm_client.cpp)

# Staff notation (feature/staff-notation): MusicXML import/export.
# pugixml is vendored (MIT); silence warnings for the third-party source so
# the core target's -Werror stays meaningful for first-party code.
target_sources(blokkily_core PRIVATE
    src/notation/musicxml.cpp
    third_party/pugixml/pugixml.cpp)
set_source_files_properties(third_party/pugixml/pugixml.cpp PROPERTIES COMPILE_OPTIONS "-w")
target_include_directories(blokkily_core PRIVATE third_party/pugixml)
# JUCE is compiled once, GUI-capable, here and nowhere else in the host
# (docs/plans/spike-1.7-juce-gui.md, "core links GUI"). Everything that needs
# JUCE links this target; nothing else links juce:: module targets (the VST3
# test fixtures keep their own copies, as a plugin must). A VST3 editor can
# only be made by an instance the GUI-capable VST3PluginFormat created, which
# is why the adapter in core is compiled against it. JUCE's C sources compile
# here, so blokkily_core keeps -Werror unchanged.
add_library(blokkily_juce STATIC)
target_link_libraries(blokkily_juce
    PRIVATE juce::juce_audio_processors juce::juce_gui_basics
    PUBLIC  juce::juce_recommended_config_flags)
target_compile_definitions(blokkily_juce PUBLIC
    JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=0 JUCE_PLUGINHOST_LV2=1
    JUCE_PLUGINHOST_VST=0 JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
# Consumers must see JUCE's module-availability macros and include paths.
target_compile_definitions(blokkily_juce INTERFACE
    $<TARGET_PROPERTY:blokkily_juce,COMPILE_DEFINITIONS>)
target_include_directories(blokkily_juce INTERFACE
    $<TARGET_PROPERTY:blokkily_juce,INCLUDE_DIRECTORIES>)
target_link_libraries(blokkily_core PRIVATE blokkily_juce)
target_compile_options(blokkily_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic;-Werror>
)

add_executable(blokkily_cli src/app/main.cpp)
target_link_libraries(blokkily_cli PRIVATE blokkily_core)

# Describing a plugin means running its code, so the application never does it
# itself: this helper scans one plugin per process, under the host's deadline.
add_executable(blokkily_scan src/app/scan_main.cpp)
target_link_libraries(blokkily_scan PRIVATE blokkily_core)

# The command-line tool and the scan helper install with or without the GUI.
# DESTDIR is honoured, so the same rules serve packaging and
# `cmake --install` into a prefix.
include(GNUInstallDirs)
install(TARGETS blokkily_cli blokkily_scan RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")

if(BLOKKILY_BUILD_GUI)
    # QtQuick.Shapes is a QML import every Qt 6 has; only newer releases also
    # ship it as a public C++ package, which is linked where there is one.
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick QuickControls2 QuickDialogs2 Network
        OPTIONAL_COMPONENTS QuickShapes)
    qt_standard_project_setup(REQUIRES 6.5)
    # QTP0004 only exists in Qt 6.8+; older Qt keeps its default behavior.
    if(Qt6_VERSION VERSION_GREATER_EQUAL "6.8")
        qt_policy(SET QTP0004 NEW)
    endif()
    qt_add_executable(blokkily
        src/app/gui_main.cpp
        src/app/pattern_model.cpp
        src/app/pattern_model.hpp
        src/app/score_model.cpp
        src/app/score_model.hpp
        src/app/transport.cpp
        src/app/transport.hpp
        src/app/app_controller.cpp
        src/app/app_controller_scan.cpp
        src/app/app_controller_take.cpp
        src/app/app_controller.hpp
        src/app/app_controller_internal.hpp
        src/app/song_model.cpp
        src/app/song_model_arrangement.cpp
        src/app/song_model_history.cpp
        src/app/song_model_mixer.cpp
        src/app/song_model_tuning.cpp
        src/app/song_model.hpp
        src/app/keyboard_model.cpp
        src/app/keyboard_model.hpp
        src/app/verify/harness.cpp
        src/app/verify/harness.hpp
        src/app/verify/scenario_default.cpp
        src/app/verify/scenario_midi.cpp
        src/app/verify/scenario_guide.cpp
        src/app/verify/scenario_score.cpp
        src/guide/guide_controller.cpp
        src/guide/guide_controller.hpp
    )
    target_include_directories(blokkily PRIVATE src/app)
    # The window and the panels it is built from. They are served from the
    # module's own directory, beside its qmldir, so the files find one another
    # and the Theme singleton without importing their own module.
    set(BLOKKILY_QML_FILES
        ui/Main.qml
        ui/Theme.qml
        ui/Format.js
        ui/SectionLabel.qml
        ui/Chip.qml
        ui/Picker.qml
        ui/ValueDial.qml
        ui/DialSlider.qml
        ui/TransportBar.qml
        ui/InstrumentPanel.qml
        ui/ProjectPanel.qml
        ui/ArrangementView.qml
        ui/TrackNameMouseArea.qml
        ui/StepPaintArea.qml
        ui/StepEditors.qml
        ui/KeyboardPanel.qml
        ui/NoteFx.qml
        ui/Inspector.qml
        ui/MixerPanel.qml
        ui/MixerStrip.qml
        ui/Blokkily.qml
        ui/Tutorial.qml
        ui/guide/GuideOverlay.qml
        ui/ScoreView.qml
        ui/Smufl.js
    )
    foreach(qml_file IN LISTS BLOKKILY_QML_FILES)
        get_filename_component(qml_name "${qml_file}" NAME)
        set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
    endforeach()
    set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    # The module's build-tree copy goes under qml/: by default it would be a
    # directory named Blokkily beside the executable blokkily, which on a
    # case-insensitive filesystem (macOS, Windows) are the same path. The
    # application loads the module from its resources, not from this copy.
    qt_add_qml_module(blokkily
        URI Blokkily
        VERSION 1.0
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/Blokkily"
        QML_FILES ${BLOKKILY_QML_FILES}
        RESOURCES
            ui/guide/lessons/first-beat.json
            ui/guide/lessons/triads.json
            ui/guide/lessons/bass-lines.json
            ui/guide/lessons/lead-sheet.json
            ui/guide/lessons/call-response.json
    )
    # The UI's own typefaces (both SIL OFL 1.1, licences beside them). The
    # layout is drawn for their metrics, so it looks - and the gates measure
    # - the same on every machine rather than depending on whichever font
    # the system calls "sans-serif".
    qt_add_resources(blokkily "blokkily_fonts"
        PREFIX "/fonts"
        BASE resources/fonts
        FILES
            resources/fonts/IBMPlexSans-Regular.ttf
            resources/fonts/IBMPlexSans-Bold.ttf
            resources/fonts/JetBrainsMono-Regular.ttf
            resources/fonts/JetBrainsMono-Bold.ttf
            resources/fonts/Bravura.otf
            resources/fonts/NotoSansHebrew-Regular.ttf)
    set_source_files_properties(ui/guide/lessons/first-beat.json
        PROPERTIES QT_RESOURCE_ALIAS "guide/lessons/first-beat.json")
    set_source_files_properties(ui/guide/lessons/triads.json
        PROPERTIES QT_RESOURCE_ALIAS "guide/lessons/triads.json")
    set_source_files_properties(ui/guide/lessons/bass-lines.json
        PROPERTIES QT_RESOURCE_ALIAS "guide/lessons/bass-lines.json")
    set_source_files_properties(ui/guide/lessons/lead-sheet.json
        PROPERTIES QT_RESOURCE_ALIAS "guide/lessons/lead-sheet.json")
    set_source_files_properties(ui/guide/lessons/call-response.json
        PROPERTIES QT_RESOURCE_ALIAS "guide/lessons/call-response.json")
    target_link_libraries(blokkily PRIVATE blokkily_core
        Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Network)
    if(TARGET Qt6::QuickShapes)
        target_link_libraries(blokkily PRIVATE Qt6::QuickShapes)
    endif()
    # The application looks for the scan helper beside itself.
    add_dependencies(blokkily blokkily_scan)

    # The GUI app and its desktop integration (icon + .desktop entry).
    install(TARGETS blokkily RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES resources/blokkily.svg
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps")
    install(FILES resources/blokkily.desktop
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")
    # The .blok type the desktop entry claims. A package's post-install runs
    # update-mime-database and update-desktop-database, as for any MIME type.
    install(FILES resources/blokkily-mime.xml
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/mime/packages" RENAME blokkily.xml)
    # What software centres show (packaging/, features/packaging.feature):
    # the release is this version, dated by the commit it is built from.
    execute_process(COMMAND git log -1 --format=%cs
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE BLOKKILY_RELEASE_DATE
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT BLOKKILY_RELEASE_DATE)
        string(TIMESTAMP BLOKKILY_RELEASE_DATE "%Y-%m-%d" UTC)
    endif()
    configure_file(resources/dev.blokkily.Blokkily.metainfo.xml.in
        "${CMAKE_BINARY_DIR}/dev.blokkily.Blokkily.metainfo.xml" @ONLY)
    install(FILES "${CMAKE_BINARY_DIR}/dev.blokkily.Blokkily.metainfo.xml"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/metainfo")
endif()

# Headless tests and offscreen gates must not reach whatever display the
# developer's session has: once JUCE GUI code is linked in, a stray DISPLAY
# would make them depend on it. The device checks keep the real environment.
# DISPLAY is a socket path that does not exist rather than empty: JUCE (the
# host's copy and every JUCE plugin's) replaces an empty DISPLAY with ":0.0",
# which on a machine with another user's X server can take ~29 s per VST3
# instantiation to fail (docs/plans/spike-1.7-juce-gui.md, "The DISPLAY= trap").
set(BLOKKILY_HEADLESS_TEST_ENV
    "ALSA_CONFIG_PATH=/dev/null;DISPLAY=/nonexistent/blokkily-no-x11:0;WAYLAND_DISPLAY=")
set(BLOKKILY_OFFSCREEN_GATE_ENV
    "QT_QPA_PLATFORM=offscreen;QSG_RHI_BACKEND=software;${BLOKKILY_HEADLESS_TEST_ENV}")

if(BLOKKILY_BUILD_TESTS)
    enable_testing()
    # Both CLAP fixtures share one directory so that a scan of it meets a
    # working plugin and a hanging one, the way an installation directory does.
    set(BLOKKILY_CLAP_FIXTURE_DIR "${CMAKE_BINARY_DIR}/clap-fixtures")
    add_library(blokkily_test_clap MODULE tests/fixtures/test_clap.cpp)
    target_include_directories(blokkily_test_clap PRIVATE third_party/clap/include)
    # On macOS and Windows its editor is a real child view of the host's
    # window, so a host window can be checked by its pixels.
    if(APPLE)
        enable_language(OBJCXX)
        target_sources(blokkily_test_clap PRIVATE tests/fixtures/test_clap_native_mac.mm)
        target_link_libraries(blokkily_test_clap PRIVATE "-framework Cocoa")
    elseif(WIN32)
        target_sources(blokkily_test_clap PRIVATE tests/fixtures/test_clap_native_win.cpp)
        target_link_libraries(blokkily_test_clap PRIVATE user32 gdi32)
    endif()
    set_target_properties(blokkily_test_clap PROPERTIES
        PREFIX "" SUFFIX ".clap" OUTPUT_NAME "blokkily-test"
        LIBRARY_OUTPUT_DIRECTORY "${BLOKKILY_CLAP_FIXTURE_DIR}"
    )
    # A plugin whose entry point never returns, standing in for the bridged
    # plugins that leave a host waiting on a handshake that never completes.
    add_library(blokkily_hang_clap MODULE tests/fixtures/hang_clap.cpp)
    target_include_directories(blokkily_hang_clap PRIVATE third_party/clap/include)
    set_target_properties(blokkily_hang_clap PROPERTIES
        PREFIX "" SUFFIX ".clap" OUTPUT_NAME "blokkily-hang"
        LIBRARY_OUTPUT_DIRECTORY "${BLOKKILY_CLAP_FIXTURE_DIR}"
    )
    juce_add_plugin(blokkily_test_vst3
        COMPANY_NAME Blokkily
        PLUGIN_MANUFACTURER_CODE Blok
        PLUGIN_CODE Btst
        FORMATS VST3
        PRODUCT_NAME "Blokkily Test VST3"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES Instrument Synth)
    target_sources(blokkily_test_vst3 PRIVATE tests/fixtures/test_vst3.cpp)
    target_compile_definitions(blokkily_test_vst3 PRIVATE JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(blokkily_test_vst3 PRIVATE
        juce::juce_audio_utils juce::juce_recommended_config_flags)
    add_executable(blokkily_tests tests/core_tests.cpp)
    target_link_libraries(blokkily_tests PRIVATE blokkily_core)
    target_compile_definitions(blokkily_tests PRIVATE
        BLOKKILY_TEST_CLAP_PATH="$<TARGET_FILE:blokkily_test_clap>"
        BLOKKILY_TEST_VST3_PATH="$<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../.."
        BLOKKILY_TEST_ARTIFACTS="${CMAKE_BINARY_DIR}/artifacts"
    )
    # The core suite checks with assert(): a Release build's NDEBUG would
    # compile every check away and leave a test that cannot fail.
    target_compile_options(blokkily_tests PRIVATE -UNDEBUG)
    add_dependencies(blokkily_tests blokkily_test_clap blokkily_test_vst3_VST3)
    add_test(NAME blokkily_core COMMAND blokkily_tests)
    set_tests_properties(blokkily_core PROPERTIES
        LABELS "unit;integration;soundfont;clap;vst3;audio;realtime;project;parameters;mixer;song;export"
        ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 60)

    # The project file policy (plan F-F): old formats open, saves are stable,
    # and paths inside the project folder are stored relative to it.
    add_executable(blokkily_project_format_tests tests/project_format_tests.cpp)
    target_include_directories(blokkily_project_format_tests PRIVATE tests)
    target_link_libraries(blokkily_project_format_tests PRIVATE blokkily_core)
    add_test(NAME project_format COMMAND blokkily_project_format_tests)
    set_tests_properties(project_format PROPERTIES
        LABELS "unit;bdd;project"
        ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 30)

    # Staff notation model: clefs, spelling, durations, and the pattern bridge.
    # Proves features/notation.feature's model scenarios (the GUI scenarios are
    # task C's, proved by the screenshot gate).
    add_executable(blokkily_notation_tests tests/notation_tests.cpp)
    target_link_libraries(blokkily_notation_tests PRIVATE blokkily_core)
    add_test(NAME notation COMMAND blokkily_notation_tests)
    set_tests_properties(notation PROPERTIES
        LABELS "unit;bdd;notation"
        ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 60)

    # MusicXML import/export (feature/staff-notation, task B). Proves
    # features/musicxml.feature: clef roster, key signatures, ties, lyrics,
    # parts/staves, unmetered chant, and the export rule — the written document
    # is read back and the re-imported score is played through the pattern
    # bridge and compared with what the engine renders.
    add_executable(blokkily_musicxml_tests tests/musicxml_tests.cpp)
    target_link_libraries(blokkily_musicxml_tests PRIVATE blokkily_core)
    add_test(NAME musicxml COMMAND blokkily_musicxml_tests)
    set_tests_properties(musicxml PROPERTIES
        LABELS "unit;bdd;notation;export"
        ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 60)

    # Floating guide: event bus, narrator, action dispatcher, lesson engine,
    # LLM client. Proves features/guide.feature's non-GUI scenarios (the
    # overlay scenarios are task C's screenshot gate, bdd_guide).
    add_executable(blokkily_guide_tests tests/guide_tests.cpp)
    target_link_libraries(blokkily_guide_tests PRIVATE blokkily_core)
    # The checks are asserts: they must run in every build type.
    target_compile_options(blokkily_guide_tests PRIVATE -UNDEBUG)
    add_test(NAME guide COMMAND blokkily_guide_tests)
    set_tests_properties(guide PROPERTIES
        LABELS "unit;bdd;guide"
        ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 60)

    add_executable(blokkily_audio_regressions tests/audio_regressions.cpp)
    target_link_libraries(blokkily_audio_regressions PRIVATE blokkily_core)
    target_compile_definitions(blokkily_audio_regressions PRIVATE
        BLOKKILY_TEST_CLAP_PATH="$<TARGET_FILE:blokkily_test_clap>"
        BLOKKILY_TEST_VST3_PATH="$<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..")
    add_dependencies(blokkily_audio_regressions blokkily_test_clap blokkily_test_vst3_VST3)
    foreach(regression live_order dense_song dense_preview large_preview invalid_timing density_limit)
        add_test(NAME audio_${regression} COMMAND blokkily_audio_regressions ${regression})
        set_tests_properties(audio_${regression} PROPERTIES
            LABELS "bdd;integration;audio;realtime;regression"
            ENVIRONMENT "${BLOKKILY_HEADLESS_TEST_ENV}" TIMEOUT 30)
    endforeach()

    # Plays through whatever audio server is actually running — PipeWire, plain
    # ALSA, PulseAudio, JACK — rather than through the deterministic pump every
    # other audio test uses. It skips itself where there is no server, so the
    # suite stays runnable without sound hardware; it does not get
    # ALSA_CONFIG_PATH=/dev/null, because finding a real device is the point.
    add_executable(blokkily_audio_device_check tests/audio_device_check.cpp)
    target_link_libraries(blokkily_audio_device_check PRIVATE blokkily_core)
    add_dependencies(blokkily_audio_device_check blokkily_test_clap)
    add_test(NAME audio_device_playback
        COMMAND blokkily_audio_device_check
            --clap-fixture $<TARGET_FILE:blokkily_test_clap> --seconds 1.5)
    set_tests_properties(audio_device_playback PROPERTIES
        LABELS "audio;device;realtime;clap"
        SKIP_RETURN_CODE 77
        TIMEOUT 30)

    # A note sent through the system's MIDI layer — a virtual port, the way a
    # controller's driver presents one — must be heard and recorded. The audio
    # side is the deterministic pump; the MIDI side is real, so the check skips
    # itself where there is no MIDI server rather than failing.
    add_executable(blokkily_midi_device_check tests/midi_device_check.cpp)
    target_include_directories(blokkily_midi_device_check PRIVATE tests)
    target_link_libraries(blokkily_midi_device_check PRIVATE blokkily_core PkgConfig::RTMIDI)
    add_dependencies(blokkily_midi_device_check blokkily_test_clap)
    add_test(NAME midi_device_input
        COMMAND blokkily_midi_device_check --clap-fixture $<TARGET_FILE:blokkily_test_clap>)
    set_tests_properties(midi_device_input PROPERTIES
        LABELS "midi;device;integration;realtime;clap;recording"
        SKIP_RETURN_CODE 77
        TIMEOUT 30)

    if(BLOKKILY_BUILD_GUI)
        find_file(BLOKKILY_TEST_SF2
            NAMES basic.sf2 TimGM6mb.sf2 FluidR3_GM.sf2
            PATHS /usr/share/fweelin /usr/share/sounds/sf2 /usr/share/soundfonts
            NO_DEFAULT_PATH)
        if(NOT BLOKKILY_TEST_SF2)
            message(FATAL_ERROR "BDD integration requires a test SoundFont; set BLOKKILY_TEST_SF2")
        endif()
        target_compile_definitions(blokkily_tests PRIVATE
            BLOKKILY_TEST_SF2_PATH="${BLOKKILY_TEST_SF2}")
        add_dependencies(blokkily blokkily_test_clap blokkily_hang_clap blokkily_test_vst3_VST3)
        add_test(NAME bdd_edit_once_see_everywhere
            COMMAND blokkily --verify
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --project ${CMAKE_BINARY_DIR}/artifacts/verification.blok
                --export ${CMAKE_BINARY_DIR}/artifacts/arrangement-bounce.wav
                --screenshot ${CMAKE_BINARY_DIR}/artifacts/edit-once-see-everywhere.png)
        set_tests_properties(bdd_edit_once_see_everywhere PROPERTIES
            LABELS "bdd;e2e;integration;screenshot;clap;vst3;soundfont;project;parameters;mixer;song;export"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}"
            TIMEOUT 120)

        # The playable surfaces, in a tuning that is not twelve tones and on the
        # chord pads, so the screenshot shows what the scenarios claim.
        add_test(NAME bdd_playable_keyboards
            COMMAND blokkily --verify
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --project ${CMAKE_BINARY_DIR}/artifacts/keyboard-verification.blok
                --view KEYS --tuning "19-EDO" --scale Major --surface GRID
                --screenshot ${CMAKE_BINARY_DIR}/artifacts/playable-keyboards.png)
        set_tests_properties(bdd_playable_keyboards PROPERTIES
            LABELS "bdd;e2e;integration;screenshot;keyboard;tuning;scale;clap;vst3;soundfont;project"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}"
            TIMEOUT 120)

        add_test(NAME bdd_chord_pads
            COMMAND blokkily --verify
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --project ${CMAKE_BINARY_DIR}/artifacts/chord-verification.blok
                --view KEYS --tuning "24-EDO quarter tones" --scale "Maqam Rast"
                --surface CHORDS
                --screenshot ${CMAKE_BINARY_DIR}/artifacts/chord-pads.png)
        set_tests_properties(bdd_chord_pads PROPERTIES
            LABELS "bdd;e2e;integration;screenshot;keyboard;tuning;scale;clap;vst3;soundfont;project"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}"
            TIMEOUT 120)

        # The honeycomb, turned on its side, in a tuning that is not twelve
        # tones: the layouts the scenarios claim, rendered.
        add_test(NAME bdd_hex_keyboard
            COMMAND blokkily --verify
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --project ${CMAKE_BINARY_DIR}/artifacts/hex-verification.blok
                --view KEYS --tuning "31-EDO" --scale Major --surface GRID
                --layout "Wicki-Hayden" --orientation DOWN
                --screenshot ${CMAKE_BINARY_DIR}/artifacts/hex-keyboard.png)
        set_tests_properties(bdd_hex_keyboard PROPERTIES
            LABELS "bdd;e2e;integration;screenshot;keyboard;tuning;scale;clap;vst3;soundfont;project"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}"
            TIMEOUT 120)

        # A MIDI keyboard played into the real application: chosen from the
        # rendered panel, heard through the production callback, and recorded
        # into the pattern under the playhead, where every editor shows it.
        add_test(NAME bdd_midi_recording
            COMMAND blokkily --verify --scenario midi
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --screenshot ${CMAKE_BINARY_DIR}/artifacts/midi-recording.png)
        set_tests_properties(bdd_midi_recording PROPERTIES
            LABELS "bdd;e2e;integration;screenshot;midi;recording;clap;vst3"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}"
            TIMEOUT 120)

        add_test(NAME bdd_plugin_scan_survives_hang
            COMMAND blokkily --verify
                --clap-fixture $<TARGET_FILE:blokkily_test_clap>
                --vst3-fixture $<TARGET_FILE_DIR:blokkily_test_vst3_VST3>/../..
                --soundfont-fixture ${BLOKKILY_TEST_SF2}
                --project ${CMAKE_BINARY_DIR}/artifacts/scan-verification.blok
                --scan-fixture ${BLOKKILY_CLAP_FIXTURE_DIR})
        set_tests_properties(bdd_plugin_scan_survives_hang PROPERTIES
            LABELS "bdd;e2e;integration;clap;plugins;project;scan"
            ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV};BLOKKILY_SCAN_TIMEOUT_MS=1500;BLOKKILY_SCAN_CACHE=${CMAKE_BINARY_DIR}/artifacts/scan-cache.txt"
            TIMEOUT 120)
    endif()
endif()

# Each foundation and feature owns one fragment holding its sources, tests,
# labels and gates, so adding one means adding a file rather than editing this
# one. The order is fixed; the test support comes first, because later
# fragments register real-time cases with it, then the foundations.
foreach(blokkily_feature
        test_support
        timebase
        audio_assets
        plugin_boundary
        engine_seams
        schema
        chord_velocity
        builtin_effects
        sampler
        tempo_meter_ui
        audio_clips
        disk_streaming
        effects
        record
        continuous_midi
        midi_timing
        midi_output
        plugin_windows
        clap_bundles
        automation
        dynamic_modulation
        audio_input
        output_recording
        clip_warp
        metronome
        arrangement_loop
        pattern_swing
        render_analysis
        sidechain
        scene_launcher
        wave2_fixes
        llm_assistant
        cross_feature
        per_stem_editing
        sequencer_workflow
        sequencer_fidelity
        insert_locks
        tutorial
        guide
        mcp
        score
        long_song
        versions
        loading_progress
        export_formats
        open_from_desktop
        autosave
        open_in_running_window
        multiple_windows
        quantize_humanize
        arpeggiator
        midi_learn
        comping_and_punch
        note_expression_editing
        sampler_editing
        track_freeze
        midi_clock_input
        lv2_hosting
        audio_systems
        packaging
        scene_tempo
        dawproject
        window_layout
        plugin_isolation
        roll_zoom
        language
        notices
        track_colours
        note_selection
        undo_history
        clip_keys
        clip_split
        dials
        hint_line)
    include(cmake/feature_${blokkily_feature}.cmake)
endforeach()

if(BLOKKILY_COVERAGE)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "BLOKKILY_COVERAGE requires GCC and gcov")
    endif()
    # Measure our sources, excluding vendored frameworks and generated QML.
    # This runs after the feature fragments so their sources are measured too.
    foreach(target blokkily_core blokkily blokkily_scan)
        if(TARGET ${target})
            get_target_property(sources ${target} SOURCES)
            foreach(source IN LISTS sources)
                if(source MATCHES "^src/.*\\.cpp$")
                    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS --coverage)
                endif()
            endforeach()
        endif()
    endforeach()
    target_link_options(blokkily_core INTERFACE --coverage)
endif()

# A package's .pc file may ask for -lpthread, which MSVC has no library for;
# its threads are the C++ runtime's own.
if(MSVC)
    foreach(package FLUIDSYNTH RTAUDIO RTMIDI SNDFILE SAMPLERATE RUBBERBAND)
        if(NOT TARGET PkgConfig::${package})
            continue()
        endif()
        get_target_property(libraries PkgConfig::${package} INTERFACE_LINK_LIBRARIES)
        if(libraries)
            list(FILTER libraries EXCLUDE REGEX "(^|[/\\])(-l)?pthread(\\.lib)?$")
            set_target_properties(PkgConfig::${package} PROPERTIES
                INTERFACE_LINK_LIBRARIES "${libraries}")
        endif()
    endforeach()
endif()

# Binary and source packaging with CPack
set(CPACK_PACKAGE_NAME "blokkily")
set(CPACK_PACKAGE_VENDOR "Blokkily")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "An experimental pattern-first DAW")
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_GENERATOR "TGZ;TXZ")
set(CPACK_SOURCE_GENERATOR "TGZ;TXZ")
# Every local build tree (build, build-asan, build_dbg ...), ctest output and
# agent worktrees stay out of the source package.
set(CPACK_SOURCE_IGNORE_FILES
    "/\\\\.git/"
    "^${CMAKE_SOURCE_DIR}/build[^/]*/"
    "^${CMAKE_SOURCE_DIR}/Testing/"
    "^${CMAKE_SOURCE_DIR}/\\\\.claude/"
    "^${CMAKE_SOURCE_DIR}/\\\\.cache/"
    "\\\\.DS_Store$"
)
include(CPack)
