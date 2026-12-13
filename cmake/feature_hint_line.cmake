# Feature fragment: the hint line (features/hint_line.feature). A strip at the
# foot of the window says what is under the pointer: a button's job and key,
# or the gestures of the editor there, lit for the modifier being held
# (src/app/held_modifiers.cpp), and a dial's value while it is dragged.

if(BLOKKILY_BUILD_GUI)
    target_sources(blokkily PRIVATE src/app/held_modifiers.cpp src/app/held_modifiers.hpp)
    foreach(hint_qml IN ITEMS ui/Hints.qml ui/HintLine.qml ui/GestureHints.qml)
        get_filename_component(hint_qml_name "${hint_qml}" NAME)
        set_source_files_properties("${hint_qml}" PROPERTIES QT_RESOURCE_ALIAS "${hint_qml_name}")
    endforeach()
    set_source_files_properties(ui/Hints.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    qt_target_qml_sources(blokkily QML_FILES ui/Hints.qml ui/HintLine.qml ui/GestureHints.qml)
endif()

if(BLOKKILY_BUILD_GUI AND BLOKKILY_BUILD_TESTS)
    target_sources(blokkily PRIVATE src/app/verify/scenario_hint_line.cpp)
    # The real window hovered, keyed and dragged; the screenshot is taken
    # with the pointer on the arrangement and Shift held.
    add_test(NAME bdd_hint_line
        COMMAND blokkily --verify --scenario hint_line
            --clap-fixture $<TARGET_FILE:blokkily_test_clap>
            --screenshot ${CMAKE_BINARY_DIR}/artifacts/hint-line.png)
    set_tests_properties(bdd_hint_line PROPERTIES
        LABELS "bdd;e2e;integration;screenshot;clap"
        ENVIRONMENT "${BLOKKILY_OFFSCREEN_GATE_ENV}" TIMEOUT 120)
endif()
