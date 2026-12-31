cmake_minimum_required(VERSION 3.22)
# Must come BEFORE project(), or CMake ignores them: universal (Apple Silicon + Intel), macOS 11+
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(POSSESSED VERSION 2.0.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Possessed
    COMPANY_NAME "Castle Danger"
    PRODUCT_NAME "Possessed"
    BUNDLE_ID com.castledanger.possessed
    PLUGIN_MANUFACTURER_CODE Cdgr
    PLUGIN_CODE Pss1
    FORMATS VST3 AU
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Pitch Shift
    AU_MAIN_TYPE kAudioUnitType_Effect)

# lettering and the Castle Danger crest, built into the plugin
juce_add_binary_data(PossessedAssets SOURCES
    Assets/Cinzel-SemiBold.ttf
    Assets/Inter-Regular.ttf
    Assets/Inter-SemiBold.ttf
    Assets/JetBrainsMono-Regular.ttf
    Assets/crest.png)

target_sources(Possessed PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Possessed PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Possessed
    PRIVATE
        PossessedAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline DSP test (no JUCE): renders every preset to WAV files
add_executable(possessed_render test/render_presets.cpp)
target_include_directories(possessed_render PRIVATE Source)
add_executable(possessed_render_fx test/render_fx.cpp)
target_include_directories(possessed_render_fx PRIVATE Source)
add_executable(possessed_render_castrato test/render_castrato.cpp)
target_include_directories(possessed_render_castrato PRIVATE Source)
add_executable(possessed_render_warzone test/render_warzone.cpp)
target_include_directories(possessed_render_warzone PRIVATE Source)
add_executable(possessed_render_reverb test/render_reverb.cpp)
target_include_directories(possessed_render_reverb PRIVATE Source)
add_executable(possessed_check_blend test/check_blend.cpp)
target_include_directories(possessed_check_blend PRIVATE Source)

# Window check: preset menu and every control against every preset (Linux + Xvfb; not built in CI)
juce_add_console_app(PossessedWindowTest PRODUCT_NAME "PossessedWindowTest")
set_target_properties(PossessedWindowTest PROPERTIES EXCLUDE_FROM_ALL TRUE)
target_sources(PossessedWindowTest PRIVATE test/window_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(PossessedWindowTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
    "JucePlugin_VersionString=\"${PROJECT_VERSION}\"" JucePlugin_Name="Possessed")
target_link_libraries(PossessedWindowTest PRIVATE PossessedAssets juce::juce_audio_utils juce::juce_dsp ${CMAKE_DL_LIBS} PUBLIC juce::juce_recommended_config_flags)
