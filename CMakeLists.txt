cmake_minimum_required(VERSION 3.22)
# Universal macOS binaries unless the caller chose otherwise. Must be set before project().
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
project(Atrium90 VERSION 1.1.0 LANGUAGES C CXX)

option(A90_BUILD_PLUGIN "Build VST3 / AU / Standalone with JUCE" OFF)
option(A90_BUILD_TESTS  "Build tests and tools" ON)
set(A90_JUCE_PATH "" CACHE PATH "Existing JUCE checkout (empty = download)")
set(A90_JUCE_TAG "8.0.4" CACHE STRING "JUCE tag to download")

# Static MSVC runtime: users need no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# --- independent engine: standard library only ------------------------------------------------
add_library(a90core STATIC
  Source/DSP/Tank.cpp Source/DSP/FdnTank.cpp Source/DSP/RingTank.cpp Source/DSP/InverseTank.cpp
  Source/DSP/Machine.cpp Source/DSP/Modulation.cpp Source/DSP/Engine.cpp
  Source/Core/Parameters.cpp Source/Core/Preset.cpp Source/Core/FactoryPresets.cpp)
target_include_directories(a90core PUBLIC Source)
if(MSVC)
  target_compile_options(a90core PRIVATE /W4 /utf-8 /fp:precise)
else()
  # -ffast-math is deliberately not used: it would break the NaN protection.
  target_compile_options(a90core PRIVATE -Wall -Wextra -Wpedantic $<$<CONFIG:Release>:-O3>)
endif()

# --- plain C interface for any other language or host ------------------------------------------
add_library(atrium90 SHARED Source/CApi/atrium90.cpp)
target_link_libraries(atrium90 PRIVATE a90core)
target_include_directories(atrium90 PUBLIC Source/CApi)
target_compile_definitions(atrium90 PRIVATE A90_EXPORTS)

if(A90_BUILD_TESTS)
  enable_testing()
  find_package(Threads REQUIRED)
  add_executable(a90tests Tests/Tests.cpp)
  target_link_libraries(a90tests PRIVATE a90core Threads::Threads)
  target_compile_definitions(a90tests PRIVATE A90_DOC_TABLE="${CMAKE_SOURCE_DIR}/Tests/midi_table.txt")
  add_test(NAME a90tests COMMAND a90tests)
  add_executable(a90render Tools/render.cpp)
  target_link_libraries(a90render PRIVATE a90core)
endif()

if(A90_BUILD_PLUGIN)
  if(A90_JUCE_PATH)
    add_subdirectory("${A90_JUCE_PATH}" JUCE)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG ${A90_JUCE_TAG} GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
  endif()
  set(A90_FORMATS VST3 Standalone)
  if(APPLE)
    list(APPEND A90_FORMATS AU)
  endif()
  juce_add_plugin(Atrium90Plugin
    PRODUCT_NAME "Atrium 90" COMPANY_NAME "Atrium Audio" BUNDLE_ID com.atriumaudio.atrium90
    PLUGIN_MANUFACTURER_CODE Atrm PLUGIN_CODE At90 FORMATS ${A90_FORMATS}
    NEEDS_MIDI_INPUT TRUE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Reverb AU_MAIN_TYPE kAudioUnitType_MusicEffect)
  target_sources(Atrium90Plugin PRIVATE Source/Plugin/PluginProcessor.cpp Source/Plugin/PluginEditor.cpp Source/Plugin/LookAndFeel.cpp)
  target_compile_definitions(Atrium90Plugin PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(Atrium90Plugin PRIVATE a90core juce::juce_audio_utils juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endif()
