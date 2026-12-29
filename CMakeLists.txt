# Japan Time. Builds VST3, CLAP, LV2, AU (macOS only) and a standalone app.
#
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build --config Release --parallel
cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "")   # no redistributable needed

project(JapanTime VERSION 1.1.2 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
FetchContent_Declare(clap_juce_extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da)
FetchContent_MakeAvailable(JUCE clap_juce_extensions)
set_target_properties(clap_juce_extensions PROPERTIES CXX_STANDARD 17)

option(JT_BUILD_LV2 "Build the LV2 plugin" ON)
option(JT_VST3_MANIFEST "Write moduleinfo.json; turn off when cross-compiling" ON)
set(JT_FORMATS VST3 Standalone AU)
if(JT_BUILD_LV2)
    list(APPEND JT_FORMATS LV2)
endif()

juce_add_plugin(JapanTime
    PRODUCT_NAME "Japan Time"
    COMPANY_NAME "wavRely"
    # Hosts match saved sessions by the IDs and codes below, so they stay as they were in 1.0.
    BUNDLE_ID "audio.boone.japantime"
    PLUGIN_MANUFACTURER_CODE Boon
    PLUGIN_CODE Jptm
    FORMATS ${JT_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Mastering Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_AUTO_MANIFEST ${JT_VST3_MANIFEST}
    LV2URI "urn:boone:japantime"
    COPY_PLUGIN_AFTER_BUILD FALSE)

clap_juce_extensions_plugin(TARGET JapanTime
    CLAP_ID "audio.boone.japantime"
    CLAP_FEATURES audio-effect mastering stereo)

file(GLOB JT_IMAGES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*.png)
juce_add_binary_data(JapanTimeAssets SOURCES
    ${JT_IMAGES}
    ${CMAKE_CURRENT_SOURCE_DIR}/Resources/ShipporiMincho-Subset.ttf)

target_sources(JapanTime PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(JapanTime PRIVATE Source Resources)
target_compile_definitions(JapanTime PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(JapanTime
    PRIVATE JapanTimeAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
