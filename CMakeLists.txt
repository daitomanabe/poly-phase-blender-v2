cmake_minimum_required(VERSION 3.20)

project(PolyPhaseBlender VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(PPB_BUILD_PLUGIN_FORMATS "Build AU/VST3 plugin formats in addition to Standalone" OFF)

if(PPB_BUILD_PLUGIN_FORMATS)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
endif()

set(PPB_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(PPB_BUILD_INFO_HEADER "${PPB_GENERATED_DIR}/PPBBuildInfo.h")
add_custom_command(
  OUTPUT "${PPB_BUILD_INFO_HEADER}"
  COMMAND ${CMAKE_COMMAND}
    -DOUTPUT_FILE:FILEPATH=${PPB_BUILD_INFO_HEADER}
    -DSOURCE_DIR:PATH=${CMAKE_CURRENT_SOURCE_DIR}
    -DVERSION:STRING=${PROJECT_VERSION}
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateBuildInfo.cmake"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateBuildInfo.cmake"
  VERBATIM
)
set_source_files_properties("${PPB_BUILD_INFO_HEADER}" PROPERTIES SYMBOLIC TRUE)
add_custom_target(PPB_GenerateBuildInfo ALL DEPENDS "${PPB_BUILD_INFO_HEADER}")

if(DEFINED JUCE_DIR)
  message(STATUS "Using JUCE from JUCE_DIR: ${JUCE_DIR}")
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
  )
  FetchContent_MakeAvailable(juce)
endif()

set(PPB_PLUGIN_FORMATS Standalone)
if(PPB_BUILD_PLUGIN_FORMATS)
  list(APPEND PPB_PLUGIN_FORMATS AU VST3)
endif()

set(PPB_WEB_UI_ENTRY "${CMAKE_CURRENT_SOURCE_DIR}/webpage/polyphase-blender/dist/index.html")
if(NOT EXISTS "${PPB_WEB_UI_ENTRY}")
  set(PPB_WEB_UI_ENTRY "${CMAKE_CURRENT_SOURCE_DIR}/ui-prototype.html")
endif()

set(PPB_COMMON_SOURCES
  Source/PluginProcessor.cpp
  Source/PluginProcessor.h
  Source/PluginEditor.cpp
  Source/PluginEditor.h
  Source/RuntimeDiagnostics.cpp
  Source/RuntimeDiagnostics.h
  Source/StepSequencerComponent.cpp
  Source/StepSequencerComponent.h
  Source/DrumStepSequencerComponent.cpp
  Source/DrumStepSequencerComponent.h
  Source/ConcentricRingsComponent.cpp
  Source/ConcentricRingsComponent.h
  Source/ModeToggleComponent.cpp
  Source/ModeToggleComponent.h
  Source/LabeledPillComponent.cpp
  Source/LabeledPillComponent.h
  Source/EditTabComponent.cpp
  Source/EditTabComponent.h
  Source/PerformanceTabComponent.cpp
  Source/PerformanceTabComponent.h
  Source/UiLookAndFeel.cpp
  Source/UiLookAndFeel.h
)

juce_add_plugin(PolyPhaseBlender
  COMPANY_NAME "Rhizomatiks"
  BUNDLE_ID "com.rhizomatiks.PolyPhaseBlender"
  PRODUCT_NAME "Poly-Phase Blender"
  PLUGIN_MANUFACTURER_CODE RZMK
  PLUGIN_CODE PPBL
  IS_SYNTH FALSE
  IS_MIDI_EFFECT FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT TRUE
  VST3_CATEGORIES Fx
  FORMATS ${PPB_PLUGIN_FORMATS}
)

juce_generate_juce_header(PolyPhaseBlender)
add_dependencies(PolyPhaseBlender PPB_GenerateBuildInfo)

target_sources(PolyPhaseBlender PRIVATE ${PPB_COMMON_SOURCES})

target_include_directories(PolyPhaseBlender
  PRIVATE
    Source
    "${PPB_GENERATED_DIR}"
)

target_compile_definitions(PolyPhaseBlender
  PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    PPB_WEB_UI_ENTRY="${PPB_WEB_UI_ENTRY}"
)

target_link_libraries(PolyPhaseBlender
  PRIVATE
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(PPB_BUILD_PLUGIN_FORMATS AND TARGET PolyPhaseBlender_VST3)
  add_custom_command(
    TARGET PolyPhaseBlender_VST3
    POST_BUILD
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FixupVST3Bundle.py"
      "$<TARGET_BUNDLE_DIR:PolyPhaseBlender_VST3>"
    VERBATIM
  )
endif()

add_executable(PolyPhaseBlender_SmokeTest
  Source/SmokeTest.cpp
  ${PPB_COMMON_SOURCES}
)

add_dependencies(PolyPhaseBlender_SmokeTest PPB_GenerateBuildInfo)

target_include_directories(PolyPhaseBlender_SmokeTest
  PRIVATE
    Source
    "${PPB_GENERATED_DIR}"
)

target_compile_definitions(PolyPhaseBlender_SmokeTest
  PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_CURL=0
    JucePlugin_Name="Poly-Phase Blender"
    PPB_WEB_UI_ENTRY="${PPB_WEB_UI_ENTRY}"
)

target_link_libraries(PolyPhaseBlender_SmokeTest
  PRIVATE
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
