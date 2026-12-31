cmake_minimum_required(VERSION 3.22...3.31)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target macOS architectures (Universal Binary)")
endif()

project(CHONKBOX VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CHONKBOX_BUILD_TESTS "Build automated unit and integration tests" ON)
option(CHONKBOX_ENABLE_SANITIZERS "Enable AddressSanitizer and UBSan" OFF)

# Helper: strict warnings on CHONKBOX targets only
add_library(chonkbox_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(chonkbox_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wno-unused-parameter)
endif()

if(CHONKBOX_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# External dependencies (vendored locally in external/)
add_subdirectory(external/JUCE)

# ---------------------------------------------------------------------------
# Pure C++20 DSP library (zero GUI dependencies)
# ---------------------------------------------------------------------------
add_library(chonkbox_dsp STATIC
    src/dsp/engine/PassThroughEngine.cpp
    src/dsp/engine/ChonkboxEngine.cpp
    src/dsp/modules/tape/TapeModule.cpp
    src/dsp/modules/sampler/SP1200Engine.cpp
    src/dsp/modules/sampler/MPC60Engine.cpp
    src/dsp/modules/sampler/S950Engine.cpp
    src/dsp/modules/sampler/SamplerModule.cpp
    src/dsp/modules/saturation/SaturationModule.cpp
    src/dsp/modules/tone/ToneModule.cpp
    src/dsp/modules/dynamics/DynamicsModule.cpp
    src/dsp/modules/movement/MovementModule.cpp
    src/dsp/modules/post/GlobalPostStage.cpp
)

target_include_directories(chonkbox_dsp PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(chonkbox_dsp PRIVATE chonkbox_warnings)

# ---------------------------------------------------------------------------
# Shared plugin sources (used by both the plugin target and integration tests)
# ---------------------------------------------------------------------------
set(CHONKBOX_PLUGIN_SOURCES
    src/plugin/PluginProcessor.cpp
    src/plugin/PresetManager.cpp
    src/ui/CratewarmerLookAndFeel.cpp
    src/ui/HardwareDisplays.cpp
    src/ui/PresetBrowserOverlay.cpp
    src/ui/PluginEditor.cpp
)

# ---------------------------------------------------------------------------
# JUCE Audio Plugin target (VST3 + AU + Standalone)
# ---------------------------------------------------------------------------
juce_add_plugin(CHONKBOX
    COMPANY_NAME "Crates"
    BUNDLE_ID "com.crates.audio.cratewarmer"
    PLUGIN_MANUFACTURER_CODE Crts
    PLUGIN_CODE Crwm
    PRODUCT_NAME "CRATEWARMER"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx
    FORMATS VST3 AU Standalone
)

target_sources(CHONKBOX PRIVATE
    ${CHONKBOX_PLUGIN_SOURCES}
    src/plugin/PluginEntry.cpp
)

target_include_directories(CHONKBOX PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_definitions(CHONKBOX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(CHONKBOX
    PRIVATE
        chonkbox_dsp
        chonkbox_warnings
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
    PUBLIC
        juce::juce_recommended_warning_flags
)

# Ensure AU and VST3 bundles get clean ad-hoc signatures (after manifest generation)
if(APPLE)
    foreach(bundle_target CHONKBOX_AU CHONKBOX_VST3)
        if(TARGET ${bundle_target})
            add_custom_command(TARGET ${bundle_target} POST_BUILD
                COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:${bundle_target}>"
                COMMENT "Ad-hoc signing ${bundle_target}"
                VERBATIM)
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Automated tests (Catch2 v3)
# ---------------------------------------------------------------------------
if(CHONKBOX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(external/Catch2)

    # Pure DSP unit tests (NO JUCE linkage)
    add_executable(chonkbox_unit_tests
        tests/unit/PassThroughTests.cpp
        tests/unit/SamplerTests.cpp
        tests/unit/AnalogModulesTests.cpp
    )
    target_link_libraries(chonkbox_unit_tests PRIVATE
        chonkbox_dsp
        chonkbox_warnings
        Catch2::Catch2WithMain
    )
    add_test(NAME chonkbox_unit_tests COMMAND chonkbox_unit_tests)

    # Headless plugin integration tests
    add_executable(chonkbox_integration_tests
        tests/integration/PluginIntegrationTests.cpp
        tests/unit/IntegrationEngineTests.cpp
        ${CHONKBOX_PLUGIN_SOURCES}
    )
    target_include_directories(chonkbox_integration_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_compile_definitions(chonkbox_integration_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STANDALONE_APPLICATION=0
    )
    target_link_libraries(chonkbox_integration_tests PRIVATE
        chonkbox_dsp
        chonkbox_warnings
        Catch2::Catch2WithMain
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    )
    add_test(NAME chonkbox_integration_tests COMMAND chonkbox_integration_tests)
endif()
