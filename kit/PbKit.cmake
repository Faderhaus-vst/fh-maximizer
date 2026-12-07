# PB Kit: gemeinsames Grundgerüst aller PB-Plugins.
#
#   include(design/DesignSystem.cmake)
#   include(kit/PbKit.cmake)
#   pb_add_plugin(PbGain
#       NAME        "FH Gain"
#       CODE        Gain                      # 4 Zeichen, einmal vergeben nie ändern
#       CATEGORIES  Fx Tools                  # VST3-Kategorien
#       SOURCES     Source/GainDsp.cpp Source/Plugin.cpp
#       DSP_SOURCES Source/GainDsp.cpp        # was der Test braucht (ohne Processor/Editor)
#       TEST        Tests/GainTest.cpp
#       STRINGS     Source/Strings.cpp)       # Wörterbuch Englisch/Deutsch (I18N.md); ohne: leer
#
# FH Profi-Linie (23 Profi-Plugins, FhPro.h): zusätzlich PRO angeben, z.B.
#   pb_add_plugin(PbCompressor2 NAME "FH Compressor 2" CODE Cmp2 PRO ...)
# Das Plugin überschreibt dann createEditor() mit einem pb::pro::Editor (ROLLOUT.md im profi-linie-handoff).
#
# Instrumente (MIDI rein, Audio raus, in FL ein Generator): zusätzlich SYNTH angeben, z.B.
#   pb_add_plugin(PbMixer NAME "FH Mixer" CODE Pmix SYNTH CATEGORIES Instrument Sampler ...)
# Der Processor setzt dann selbst acceptsMidi() = true und hat nur einen Ausgangsbus (pb::Processor ist
# für Effekte gedacht; Instrumente leiten direkt von juce::AudioProcessor ab und nutzen das Designsystem).
#
# Ergebnis: Plugin "<NAME>.vst3", Test "<Target>Test.exe", Editor-Bild "<Target>EditorSnapshot.exe".
# Hersteller "Faderhaus", Hersteller-Code Pbay (bleibt, damit gespeicherte Projekte die Plugins finden). Kopiert nach dem Bauen nur auf Wunsch
# (-DPB_INSTALL_AFTER_BUILD=ON) in den VST3-Ordner von Faderhaus.

set(PB_KIT_DIR ${CMAKE_CURRENT_LIST_DIR})
enable_testing()   # ctest -C Release (Datei wird im Hauptverzeichnis eingebunden)

option(PB_INSTALL_AFTER_BUILD "Plugin nach dem Bauen nach Common Files/VST3/Faderhaus kopieren" OFF)

# Test-Build zum Ausprobieren in der DAW vor dem Release (eigener Build-Ordner, z.B. build-test):
#   cmake -S . -B build-test -A x64 -DPB_TEST_BUILD=ON
# Name "<NAME> (test)", eigener Hersteller-Code Pbts -> eigene Plugin-ID: die DAW zeigt Test- und Release-Version
# getrennt. Projekte mit der Test-Version laden später nicht automatisch die Release-Version.
# Releases (CI und lokal) bauen ohne diesen Schalter - Namen und Codes bleiben unverändert.
option(PB_TEST_BUILD "Test-Build: Name mit (test), eigene Plugin-ID" OFF)

function(pb_add_plugin target)
    cmake_parse_arguments(PB "SYNTH;PRO" "NAME;CODE;FRAME" "CATEGORIES;SOURCES;DSP_SOURCES;TEST;STRINGS" ${ARGN})

    # Wörterbuch des Plugins (Source/Strings.cpp); nicht umgestellte Plugins bekommen ein leeres
    if(PB_STRINGS)
        set(pb_strings ${PB_STRINGS})
    else()
        set(pb_strings ${PB_KIT_DIR}/PbStringsNone.cpp)
    endif()

    file(TO_CMAKE_PATH "$ENV{CommonProgramFiles}/VST3/Faderhaus" pb_vst3_dir)

    set(pb_manufacturer_code Pbay)
    set(pb_install ${PB_INSTALL_AFTER_BUILD})
    if(PB_TEST_BUILD)
        set(PB_NAME "${PB_NAME} (test)")
        set(pb_manufacturer_code Pbts)
        set(pb_install OFF)   # Test-Builds nie in den Faderhaus-Ordner
    endif()

    juce_add_plugin(${target}
        COMPANY_NAME "Faderhaus"
        PLUGIN_MANUFACTURER_CODE ${pb_manufacturer_code}
        PLUGIN_CODE ${PB_CODE}
        FORMATS VST3
        PRODUCT_NAME "${PB_NAME}"
        PLUGIN_NAME "${PB_NAME}"
        VST3_CATEGORIES ${PB_CATEGORIES}
        IS_SYNTH ${PB_SYNTH}
        NEEDS_MIDI_INPUT ${PB_SYNTH}
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD ${pb_install}
        VST3_COPY_DIR "${pb_vst3_dir}"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE)

    target_sources(${target} PRIVATE ${PB_SOURCES} ${pb_strings}
        ${PB_KIT_DIR}/PbPlugin.cpp ${PB_KIT_DIR}/PbPresets.cpp ${PB_KIT_DIR}/PbI18n.cpp)
    target_include_directories(${target} PRIVATE ${PB_KIT_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Source)

    design_system_add(${target})
    design_system_add_editor_snapshot(${target})

    target_compile_definitions(${target}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0)

    # FH Profi-Linie (FhPro.h): eigener Editor pb::pro::Editor, Plugin überschreibt createEditor()
    if(PB_PRO)
        target_sources(${target} PRIVATE ${PB_KIT_DIR}/FhPro.cpp)
        target_compile_definitions(${target} PRIVATE PB_PRO=1)
    endif()

    # Rahmen um den Editor (PbFrame.h): FRAME wood (Vintage), metal (Essentials), gold (Vocal)
    if(PB_FRAME STREQUAL "wood")
        target_compile_definitions(${target} PRIVATE PB_FRAME=1)
    elseif(PB_FRAME STREQUAL "metal")
        target_compile_definitions(${target} PRIVATE PB_FRAME=2)
    elseif(PB_FRAME STREQUAL "gold")
        target_compile_definitions(${target} PRIVATE PB_FRAME=3)
    elseif(PB_FRAME)
        message(FATAL_ERROR "pb_add_plugin: FRAME muss wood, metal oder gold sein (ist: ${PB_FRAME})")
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    # Messprogramm: prüft die DSP-Klasse direkt, läuft im Release-CI
    if(PB_TEST)
        juce_add_console_app(${target}Test PRODUCT_NAME "${target}Test")
        target_sources(${target}Test PRIVATE ${PB_DSP_SOURCES} ${PB_TEST})
        target_include_directories(${target}Test PRIVATE ${PB_KIT_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Source)
        target_compile_definitions(${target}Test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        if(MSVC)
            target_compile_options(${target}Test PRIVATE /utf-8)
        endif()
        target_link_libraries(${target}Test
            PRIVATE
                juce::juce_audio_basics
                juce::juce_dsp
            PUBLIC
                juce::juce_recommended_config_flags
                juce::juce_recommended_warning_flags)
    endif()

    pb_add_i18n_test(${target} STRINGS ${PB_STRINGS})

    # ctest -C Release: Messprogramm und Uebersetzungs-Pruefung
    if(PB_TEST)
        add_test(NAME ${target}Test COMMAND ${target}Test)
    endif()
    add_test(NAME ${target}I18nTest COMMAND ${target}I18nTest)
endfunction()

# Prüfung "keine fehlende Übersetzung" (kit/PbI18nTest.cpp): Wörterbuch vollständig, keine deutschen Reststrings
# und keine unbekannten Schlüssel im Quelltext (Source/). Bei nicht umgestellten Plugins rot - zeigt, was zu tun ist.
function(pb_add_i18n_test target)
    cmake_parse_arguments(PB "" "" "STRINGS" ${ARGN})
    if(PB_STRINGS)
        set(pb_strings ${PB_STRINGS})
    else()
        set(pb_strings ${PB_KIT_DIR}/PbStringsNone.cpp)
    endif()
    set(pb_skip "")
    foreach(f ${PB_STRINGS})
        get_filename_component(abs "${f}" ABSOLUTE)
        list(APPEND pb_skip "${abs}")
    endforeach()
    string(REPLACE ";" "|" pb_skip_escaped "${pb_skip}")

    juce_add_console_app(${target}I18nTest PRODUCT_NAME "${target}I18nTest")
    target_sources(${target}I18nTest PRIVATE ${pb_strings} ${PB_KIT_DIR}/PbI18n.cpp ${PB_KIT_DIR}/PbI18nTest.cpp)
    target_include_directories(${target}I18nTest PRIVATE ${PB_KIT_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(${target}I18nTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        PB_I18N_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Source"
        PB_I18N_STRINGS_FILES="${pb_skip_escaped}")
    if(MSVC)
        target_compile_options(${target}I18nTest PRIVATE /utf-8)
    endif()
    target_link_libraries(${target}I18nTest
        PRIVATE
            juce::juce_gui_basics
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endfunction()
