cmake_minimum_required(VERSION 3.22)
# Plugin version "X.YY": the plugin's version number (shown at the bottom left of the panel and in
# the host's plugin info) and the name of the release zips. From v1.00 the plugin name and ID no
# longer change with it: each new version installs over the previous one, and projects keep working.
# (Not called RudeAngel_VERSION: project(RudeAngel ...) defines that variable itself.)
set(RUDEANGEL_ITERATION "1.00")
string(REPLACE "." ";" _vparts "${RUDEANGEL_ITERATION}")
list(GET _vparts 0 _vmaj)
list(GET _vparts 1 _vmin)
project(RudeAngel VERSION ${_vmaj}.${_vmin}.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "" FORCE)
endif()

# JUCE: use ./JUCE if present, otherwise fetch it
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
  add_subdirectory(JUCE)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(RUDEANGEL_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)

# GUI artwork (gui/): panel with nothing selected / everything selected, the Preamp Out and DI Out
# output areas, the greyed Sag, the DI Level handle, the knob strips and the font
juce_add_binary_data(RAArt HEADER_NAME RAArt.h NAMESPACE RAArt SOURCES
  gui/Nothing_selected_all_switches_down.png
  gui/Everything_selected.png
  gui/Preamp_Out_area.png
  gui/DI_Out_area.png
  gui/Sag_greyed.png
  gui/DI_Out_Slider_overlay.png
  gui/amp_knob_strip.png
  gui/small_knob_strip.png
  gui/linkage_knob_strip.png
  gui/TeXGyreHerosCn_Bold.otf
  gui/TeXGyreHeros_Regular.otf)

# Display name in the host and bundle/file name: "Rude Angel" / "Rude Angel.vst3".
set(RUDEANGEL_NAME "Rude Angel")
set(RUDEANGEL_FILE "Rude Angel")
# Fixed 4-character plugin code. Up to v0.04 each version had its own (G001 ... G004); the code is now
# frozen at v0.04's, so projects made with v0.04 open with v1.00 and every later version.

juce_add_plugin(RudeAngel
  PLUGIN_NAME "${RUDEANGEL_NAME}"
  COMPANY_NAME "DIORAMAmp"
  PLUGIN_MANUFACTURER_CODE Dora
  PLUGIN_CODE G004
  FORMATS VST3
  PRODUCT_NAME "${RUDEANGEL_FILE}"
  VST3_CATEGORIES Fx Tools
  IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(RudeAngel PRIVATE ${RUDEANGEL_SOURCES})
target_compile_definitions(RudeAngel PUBLIC RUDEANGEL_VERSION_STRING="${RUDEANGEL_ITERATION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(RudeAngel PRIVATE RAArt juce::juce_audio_processors juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
# AVX2 + FMA build: needs an Intel processor from 2013 (Haswell) or later, or an AMD
# Ryzen; any Windows 11 PC qualifies. About 12-15 % less CPU on the tube circuits (measured
# with GCC; check the DSP tests' CPU line for MSVC). Fused multiply-adds change results at
# rounding level only (about -185 dB). Turn off with -DRUDEANGEL_AVX2=OFF for older processors.
# (macOS: unchanged. The arm64 slice fuses multiply-adds anyway; the Intel slice stays baseline.)
option(RUDEANGEL_AVX2 "Build for AVX2 / FMA processors" ON)
set(RUDEANGEL_SIMD_FLAGS "")
if(RUDEANGEL_AVX2 AND NOT APPLE)
  if(MSVC)
    set(RUDEANGEL_SIMD_FLAGS /arch:AVX2 /fp:contract)
  elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    set(RUDEANGEL_SIMD_FLAGS -mavx2 -mfma)
  endif()
endif()
if(MSVC)
  target_compile_options(RudeAngel PRIVATE /O2 ${RUDEANGEL_SIMD_FLAGS})
else()
  target_compile_options(RudeAngel PRIVATE -O3 ${RUDEANGEL_SIMD_FLAGS})
endif()

# offline DSP checks (no JUCE)
option(RUDEANGEL_BUILD_TESTS "Build DSP tests" ON)
if(RUDEANGEL_BUILD_TESTS)
  add_executable(ra_tests tests/tests.cpp)
  target_compile_options(ra_tests PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O3> ${RUDEANGEL_SIMD_FLAGS})
endif()

# VST3 hosting smoke test (loads the built plugin) + preset/MIDI and editor-snapshot tools; off by default
option(RUDEANGEL_BUILD_HOST_TEST "Build VST3 host smoke test" OFF)
if(RUDEANGEL_BUILD_HOST_TEST)
  juce_add_console_app(ra_host PRODUCT_NAME "ra_host")
  target_sources(ra_host PRIVATE tests/host.cpp)
  target_compile_definitions(ra_host PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(ra_host PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  foreach(t snapshot presets)
    juce_add_console_app(ra_${t} PRODUCT_NAME "ra_${t}")
    target_sources(ra_${t} PRIVATE tests/${t}.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(ra_${t} PRIVATE RUDEANGEL_VERSION_STRING="${RUDEANGEL_ITERATION}" JucePlugin_Name="${RUDEANGEL_NAME}" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(ra_${t} PRIVATE RAArt juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
  endforeach()
endif()
