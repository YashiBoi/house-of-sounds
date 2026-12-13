cmake_minimum_required(VERSION 3.22)
file(STRINGS VERSION HOS_VERSION)
project(HouseOfSounds VERSION ${HOS_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS" FORCE)
endif()

# JUCE: use a local checkout if JUCE_DIR is given, else download it (pinned version).
if(DEFINED JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

set(HOS_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND HOS_FORMATS AU)
endif()

juce_add_plugin(HouseOfSounds
  COMPANY_NAME "yb"
  BUNDLE_ID "com.yb.houseofsounds"
  PLUGIN_MANUFACTURER_CODE Ybst
  PLUGIN_CODE Hosd
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  FORMATS ${HOS_FORMATS}
  PRODUCT_NAME "House of Sounds")

juce_add_binary_data(HosAssets SOURCES
  assets/fonts/Archivo-Medium.ttf
  assets/fonts/Archivo-SemiBold.ttf
  assets/fonts/BigShouldersDisplay-Bold.ttf
  assets/fonts/DMMono-Medium.ttf)

set(HOS_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_sources(HouseOfSounds PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(HouseOfSounds PRIVATE Source)
target_compile_definitions(HouseOfSounds PUBLIC ${HOS_DEFS})
target_link_libraries(HouseOfSounds PRIVATE HosAssets juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Piano samples ship inside each plugin bundle (Contents/Resources/Samples): no separate installer step.
if(APPLE)
  foreach(fmt VST3 AU Standalone)
    if(TARGET HouseOfSounds_${fmt})
      add_custom_command(TARGET HouseOfSounds_${fmt} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/samples"
                "$<TARGET_BUNDLE_DIR:HouseOfSounds_${fmt}>/Contents/Resources/Samples"
        VERBATIM)
    endif()
  endforeach()
endif()

# Test suite: engine, samples, processor (state, presets, MIDI stress), editor, chord MIDI export.
juce_add_console_app(hos_tests PRODUCT_NAME "hos_tests")
target_sources(hos_tests PRIVATE tests/hos_tests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(hos_tests PRIVATE Source)
target_compile_definitions(hos_tests PRIVATE ${HOS_DEFS} JucePlugin_Name="House of Sounds" JucePlugin_IsSynth=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(hos_tests PRIVATE HosAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
