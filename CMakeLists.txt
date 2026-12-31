cmake_minimum_required(VERSION 3.22...3.31)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target macOS architectures (Universal Binary)")
endif()

project(CRATEWARMER VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(CRATEWARMER_BUILD_TESTS "Build automated unit and integration tests" ON)
option(CRATEWARMER_ENABLE_SANITIZERS "Enable AddressSanitizer and UBSan" OFF)

# Helper: strict warnings on CRATEWARMER targets only
add_library(cratewarmer_warnings INTERFACE)
if(MSVC)
    target_compile_options(cratewarmer_warnings INTERFACE
        /W4 /permissive- /Zc:__cplusplus /wd4100)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(cratewarmer_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wno-unused-parameter)
endif()

if(CRATEWARMER_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# External dependencies: use local vendored checkouts in external/ when present,
# otherwise automatically fetch pinned release tags via FetchContent.
include(FetchContent)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    add_subdirectory(external/JUCE)
else()
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Pure C++20 DSP library (zero GUI dependencies)
# ---------------------------------------------------------------------------
add_library(cratewarmer_dsp STATIC
    src/dsp/engine/PassThroughEngine.cpp
    src/dsp/engine/CratewarmerEngine.cpp
    src/dsp/modules/tape/TapeModule.cpp
    src/dsp/modules/sampler/SP1200Engine.cpp
    src/dsp/modules/sampler/MPC60Engine.cpp
    src/dsp/modules/sampler/S950Engine.cpp
    src/dsp/modules/sampler/SamplerModule.cpp
    src/dsp/modules/saturation/SaturationModule.cpp
    src/dsp/modules/tone/ToneModule.cpp
    src/dsp/modules/dynamics/DynamicsModule.cpp
    src/dsp/modules/movement/MovementModule.cpp
    src/dsp/modules/pitch/PitchTuneModule.cpp
    src/dsp/modules/post/GlobalPostStage.cpp
)

target_include_directories(cratewarmer_dsp PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(cratewarmer_dsp PRIVATE cratewarmer_warnings)

# ---------------------------------------------------------------------------
# Shared plugin sources (used by both the plugin target and integration tests)
# ---------------------------------------------------------------------------
set(CRATEWARMER_PLUGIN_SOURCES
    src/plugin/PluginProcessor.cpp
    src/plugin/PresetManager.cpp
    src/ui/CratewarmerLookAndFeel.cpp
    src/ui/HardwareDisplays.cpp
    src/ui/AboutOverlay.cpp
    src/ui/PresetBrowserOverlay.cpp
    src/ui/SavePresetOverlay.cpp
    src/ui/PluginEditor.cpp
)

# ---------------------------------------------------------------------------
# Platform-appropriate JUCE plugin formats
# ---------------------------------------------------------------------------
if(APPLE)
    set(CRATEWARMER_PLUGIN_FORMATS VST3 AU Standalone)
elseif(UNIX)
    set(CRATEWARMER_PLUGIN_FORMATS VST3 LV2 Standalone)
else()
    set(CRATEWARMER_PLUGIN_FORMATS VST3 Standalone)
endif()

# ---------------------------------------------------------------------------
# JUCE Audio Plugin target (macOS VST3/AU, Windows VST3, Linux VST3/LV2)
# ---------------------------------------------------------------------------
juce_add_plugin(CRATEWARMER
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
    LV2URI "https://github.com/bcampbell1/cratewarmer"
    VST3_CATEGORIES Fx
    FORMATS ${CRATEWARMER_PLUGIN_FORMATS}
)

target_sources(CRATEWARMER PRIVATE
    ${CRATEWARMER_PLUGIN_SOURCES}
    src/plugin/PluginEntry.cpp
)

target_include_directories(CRATEWARMER PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_definitions(CRATEWARMER PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(CRATEWARMER
    PRIVATE
        cratewarmer_dsp
        cratewarmer_warnings
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
    PUBLIC
        juce::juce_recommended_warning_flags
)

# Ensure macOS AU and VST3 bundles get clean ad-hoc signatures (after manifest generation)
if(APPLE)
    foreach(bundle_target CRATEWARMER_AU CRATEWARMER_VST3)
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
if(CRATEWARMER_BUILD_TESTS)
    enable_testing()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/CMakeLists.txt")
        add_subdirectory(external/Catch2)
    else()
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.16.1
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(Catch2)
    endif()

    # Pure DSP unit tests (NO JUCE linkage)
    add_executable(cratewarmer_unit_tests
        tests/unit/PassThroughTests.cpp
        tests/unit/SamplerTests.cpp
        tests/unit/AnalogModulesTests.cpp
    )
    target_link_libraries(cratewarmer_unit_tests PRIVATE
        cratewarmer_dsp
        cratewarmer_warnings
        Catch2::Catch2WithMain
    )
    add_test(NAME cratewarmer_unit_tests COMMAND cratewarmer_unit_tests)

    # Headless plugin integration tests
    add_executable(cratewarmer_integration_tests
        tests/integration/PluginIntegrationTests.cpp
        tests/unit/IntegrationEngineTests.cpp
        ${CRATEWARMER_PLUGIN_SOURCES}
    )
    target_include_directories(cratewarmer_integration_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
    )
    target_compile_definitions(cratewarmer_integration_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STANDALONE_APPLICATION=0
    )
    target_link_libraries(cratewarmer_integration_tests PRIVATE
        cratewarmer_dsp
        cratewarmer_warnings
        Catch2::Catch2WithMain
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    )
    add_test(NAME cratewarmer_integration_tests COMMAND cratewarmer_integration_tests)
endif()
