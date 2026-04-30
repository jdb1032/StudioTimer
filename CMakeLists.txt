cmake_minimum_required(VERSION 3.22)

project(StudioTimer VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================
#  JUCE – clone or point to a local copy
#  Set JUCE_PATH via CMake cache or environment variable.
# ============================================================
if(DEFINED ENV{JUCE_PATH})
    set(JUCE_PATH "$ENV{JUCE_PATH}")
else()
    set(JUCE_PATH "${CMAKE_SOURCE_DIR}/JUCE" CACHE PATH "Path to JUCE SDK")
endif()

add_subdirectory(${JUCE_PATH} JUCE EXCLUDE_FROM_ALL)

# ============================================================
#  Platform-specific settings
# ============================================================
if(WIN32)
    add_compile_definitions(STUDIO_TIMER_WINDOWS=1)
    # VST3 SDK path – set via environment or CMake cache
    if(DEFINED ENV{VST3_SDK_PATH})
        set(VST3_SDK_PATH "$ENV{VST3_SDK_PATH}")
    endif()
elseif(APPLE)
    add_compile_definitions(STUDIO_TIMER_MACOS=1)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Universal binary")
endif()

# ============================================================
#  Shared timer/session library (no JUCE dependency)
# ============================================================
add_library(StudioTimerCore STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/TimerEngine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/ActivityDetector.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/SessionLogger.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/ExportManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/PersistenceManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/MultiInstanceGuard.cpp"
)

target_include_directories(StudioTimerCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core"
)
target_compile_features(StudioTimerCore PUBLIC cxx_std_17)

# ============================================================
#  JUCE plugin target
# ============================================================
juce_add_plugin(StudioTimer
    VERSION                     "1.0.1"
    COMPANY_NAME                "1032 Studios"
    COMPANY_COPYRIGHT           "Copyright 2025 1032 Studios"
    PLUGIN_MANUFACTURER_CODE    "Ycmp"
    PLUGIN_CODE                 "StTm"
    FORMATS                     VST3 Standalone   # Add AAX once SDK is licensed
    PRODUCT_NAME                "Studio Timer"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             "Tools"
    COPY_PLUGIN_AFTER_BUILD     FALSE             # Set TRUE to auto-deploy
)

juce_generate_juce_header(StudioTimer)

target_sources(StudioTimer PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin/PluginProcessor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin/PluginProcessor.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin/PluginEditor.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin/PluginEditor.h"
)

target_compile_definitions(StudioTimer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_include_directories(StudioTimer PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core"
)

target_link_libraries(StudioTimer
    PRIVATE
        StudioTimerCore
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ============================================================
#  Unit tests
# ============================================================
option(STUDIO_TIMER_BUILD_TESTS "Build unit tests" OFF)
if(STUDIO_TIMER_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
