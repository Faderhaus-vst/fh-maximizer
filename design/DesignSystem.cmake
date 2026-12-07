# Designsystem einbinden:
#
#   include(design/DesignSystem.cmake)
#   design_system_add(MeinTarget)          # Schrift (Source Sans 3) + DesignSystem.cpp
#   design_system_add_test()               # optional: Konsolen-Test DesignSystemTest (Kontraste, Schriftskala)

set(DESIGN_SYSTEM_DIR "${CMAKE_CURRENT_LIST_DIR}")
enable_testing()   # ctest -C Release (Datei wird im Hauptverzeichnis eingebunden)

function(design_system_add target)
    juce_add_binary_data(${target}_DesignFonts
        HEADER_NAME DesignFonts.h
        NAMESPACE DesignFonts
        SOURCES "${DESIGN_SYSTEM_DIR}/fonts/SourceSans3VF-Upright.ttf")
    set_target_properties(${target}_DesignFonts PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

    target_link_libraries(${target} PRIVATE ${target}_DesignFonts)
    target_include_directories(${target} PRIVATE "${DESIGN_SYSTEM_DIR}")
    target_compile_definitions(${target} PRIVATE DS_HAS_RUNTIME=1)
    target_sources(${target} PRIVATE "${DESIGN_SYSTEM_DIR}/DesignSystem.cpp" "${DESIGN_SYSTEM_DIR}/DesignIcons.cpp"
                                     "${DESIGN_SYSTEM_DIR}/DesignSystemWin.cpp" "${DESIGN_SYSTEM_DIR}/AluLookAndFeel.cpp"
                                     "${DESIGN_SYSTEM_DIR}/AluControls.cpp")
endfunction()

# Nur die Maße (Eckenrundungen, Icon-Raster, Schriftskala) - für Produkte mit eigener Farbe und Schrift
# (Microwave, ShuffleFX). Kein Laufzeit-Code, keine eingebettete Schrift.
function(design_system_add_tokens target)
    target_include_directories(${target} PRIVATE "${DESIGN_SYSTEM_DIR}")
    target_sources(${target} PRIVATE "${DESIGN_SYSTEM_DIR}/DesignIcons.cpp")
endfunction()

# Nur für Plugins: Werkzeug, das den Editor in ein PNG rendert (nicht Teil des ausgelieferten Plugins).
#   design_system_add_editor_snapshot(MeinPlugin)   ->  MeinPluginEditorSnapshot.exe bild.png light|dark
function(design_system_add_editor_snapshot shared_target)
    set(snap ${shared_target}EditorSnapshot)
    add_executable(${snap} "${DESIGN_SYSTEM_DIR}/tools/EditorSnapshot.cpp")
    target_link_libraries(${snap} PRIVATE ${shared_target})
    # exakt dieselben Defines/Includes wie der Plugin-Code, sonst passen die JUCE-Klassen nicht zusammen
    target_compile_definitions(${snap} PRIVATE $<TARGET_PROPERTY:${shared_target},COMPILE_DEFINITIONS>)
    target_include_directories(${snap} PRIVATE $<TARGET_PROPERTY:${shared_target},INCLUDE_DIRECTORIES>)
    target_compile_features(${snap} PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(${snap} PRIVATE /utf-8)
    endif()
endfunction()

function(design_system_add_test)
    if(TARGET DesignSystemTest)
        return()
    endif()

    juce_add_console_app(DesignSystemTest PRODUCT_NAME "DesignSystemTest")
    target_sources(DesignSystemTest PRIVATE "${DESIGN_SYSTEM_DIR}/test/DesignSystemTest.cpp")
    design_system_add(DesignSystemTest)
    target_compile_definitions(DesignSystemTest PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(DesignSystemTest
        PRIVATE juce::juce_gui_basics
        PUBLIC juce::juce_recommended_config_flags)

    if(MSVC)
        target_compile_options(DesignSystemTest PRIVATE /utf-8)
    endif()

    add_test(NAME DesignSystemTest COMMAND DesignSystemTest)   # ctest -C Release
endfunction()
