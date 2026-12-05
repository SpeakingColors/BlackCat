cmake_minimum_required(VERSION 3.22)
project(BlackCat VERSION 1.0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Offline DSP tests (no JUCE needed): sh tests/run.sh
option(BLACKCAT_BUILD_PLUGIN "Build the VST3 plugin" ON)
if(BLACKCAT_BUILD_PLUGIN)
  # Pass -DBLACKCAT_JUCE_DIR=/path/to/JUCE to use a local JUCE, otherwise JUCE is fetched.
  if(BLACKCAT_JUCE_DIR)
    add_subdirectory(${BLACKCAT_JUCE_DIR} juce)
  else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.16-security GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
  endif()

  juce_add_binary_data(BlackCatAssets SOURCES
    assets/fonts/BarlowCondensed-Bold.ttf assets/fonts/BarlowCondensed-Medium.ttf
    assets/fonts/JetBrainsMono-Bold.ttf assets/fonts/JetBrainsMono-Medium.ttf
    logo/black-cat-logo.svg assets/wood/wood-left.jpg assets/wood/wood-right.jpg)

  juce_add_plugin(BlackCat
    COMPANY_NAME "Studio 87"
    BUNDLE_ID "com.studio87.blackcat"
    PLUGIN_MANUFACTURER_CODE Spkc
    PLUGIN_CODE BlkC
    FORMATS VST3 Standalone
    PRODUCT_NAME "Black Cat"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon512.png"
    COPY_PLUGIN_AFTER_BUILD FALSE)

  target_sources(BlackCat PRIVATE src/PluginProcessor.cpp src/PluginEditor.cpp)
  target_include_directories(BlackCat PRIVATE include src)
  target_compile_definitions(BlackCat PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_MODAL_LOOPS_PERMITTED=0)
  target_link_libraries(BlackCat PRIVATE BlackCatAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

  # Offscreen renderer used to compare the real window with the mockup. Off by default: -DBLACKCAT_BUILD_TOOLS=ON
  option(BLACKCAT_BUILD_TOOLS "Build the offscreen UI renderer" OFF)
  if(BLACKCAT_BUILD_TOOLS)
    juce_add_console_app(BlackCatRender PRODUCT_NAME "BlackCatRender")
    target_sources(BlackCatRender PRIVATE tools/render_ui.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_include_directories(BlackCatRender PRIVATE include src)
    target_compile_definitions(BlackCatRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(BlackCatRender PRIVATE BlackCatAssets juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(BlackCatProcTest PRODUCT_NAME "BlackCatProcTest")
    target_sources(BlackCatProcTest PRIVATE tools/proc_test.cpp src/PluginProcessor.cpp src/PluginEditor.cpp)
    target_include_directories(BlackCatProcTest PRIVATE include src)
    target_compile_definitions(BlackCatProcTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(BlackCatProcTest PRIVATE BlackCatAssets juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
  endif()
endif()
