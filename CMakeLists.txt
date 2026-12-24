cmake_minimum_required(VERSION 3.22)

# macOS: run on macOS 10.13 and newer (set before project()). Universal build via
# -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"  (see build_mac.sh)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(RKost VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: static Visual C++ runtime, so R-Kost runs on any PC
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE 8 — downloaded automatically on first configure (same version as R-Squelch).
# To use a local copy instead:  cmake -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE ...
include(FetchContent)
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

set(RKOST_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RKOST_FORMATS AU)
endif()

juce_add_plugin(RKost
    PRODUCT_NAME "R-Kost"
    COMPANY_NAME "RBell"
    BUNDLE_ID "com.rbell.rkost"
    PLUGIN_MANUFACTURER_CODE Rbel
    PLUGIN_CODE RKos
    ICON_BIG assets/icon.png
    FORMATS ${RKOST_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(RKostAssets SOURCES assets/face.png assets/rbell_logo.png)

target_sources(RKost PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(RKost PRIVATE Source)

target_compile_definitions(RKost PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RKost
    PRIVATE
        RKostAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Gate engine unit tests (plain C++, no JUCE)
enable_testing()
add_executable(RKostTests tests/GateTests.cpp)
target_include_directories(RKostTests PRIVATE Source)
add_test(NAME GateTests COMMAND RKostTests)

# Dev tool (off by default): renders the UI to PNG files.  cmake -DRKOST_SNAPSHOT=ON
option(RKOST_SNAPSHOT "Build the UI snapshot tool" OFF)
set(RKOST_SNAPSHOT_SRC "tools/Snapshot.cpp" CACHE STRING "")
if(RKOST_SNAPSHOT)
    juce_add_console_app(RKostSnapshot PRODUCT_NAME "RKostSnapshot")
    target_sources(RKostSnapshot PRIVATE ${RKOST_SNAPSHOT_SRC} Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(RKostSnapshot PRIVATE Source)
    target_compile_definitions(RKostSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="R-Kost" JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(RKostSnapshot PRIVATE RKostAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()

add_executable(RKostFxTests tests/FxTests.cpp)
target_include_directories(RKostFxTests PRIVATE Source)
add_test(NAME FxTests COMMAND RKostFxTests)
