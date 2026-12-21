cmake_minimum_required(VERSION 3.22)

project(midi_mapping VERSION 0.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(MIDI_MAPPING_STATIC_RUNTIME "Statically link libstdc++ and libgcc into the plugin" ON)
option(MIDI_MAPPING_BUILD_TESTS "Build the headless test host" ON)

add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)

# ---------------------------------------------------------------------------
# Optional X11 extensions. JUCE loads these libraries at run time, but needs
# their headers at build time. Any header that is missing simply disables the
# corresponding (non-essential) feature, so the plugin builds either way.
# ---------------------------------------------------------------------------
include(CheckIncludeFileCXX)
check_include_file_cxx("X11/extensions/Xrandr.h"    HAVE_XRANDR_H)
check_include_file_cxx("X11/extensions/Xinerama.h"  HAVE_XINERAMA_H)
check_include_file_cxx("X11/Xcursor/Xcursor.h"      HAVE_XCURSOR_H)
check_include_file_cxx("X11/extensions/XInput2.h"   HAVE_XINPUT2_H)
check_include_file_cxx("X11/extensions/Xcomposite.h" HAVE_XCOMPOSITE_H)
check_include_file_cxx("X11/extensions/Xrender.h"   HAVE_XRENDER_H)

set(X11_FEATURE_DEFS "")
foreach(feature XRANDR XINERAMA XCURSOR)
    if(HAVE_${feature}_H)
        list(APPEND X11_FEATURE_DEFS JUCE_USE_${feature}=1)
    else()
        list(APPEND X11_FEATURE_DEFS JUCE_USE_${feature}=0)
        message(STATUS "midi_mapping: X11 ${feature} headers not found, feature disabled")
    endif()
endforeach()
if(HAVE_XINPUT2_H)
    list(APPEND X11_FEATURE_DEFS JUCE_USE_XINPUT=1)
else()
    list(APPEND X11_FEATURE_DEFS JUCE_USE_XINPUT=0)
    message(STATUS "midi_mapping: XInput2 headers not found, feature disabled")
endif()
if(HAVE_XRENDER_H AND HAVE_XCOMPOSITE_H)
    list(APPEND X11_FEATURE_DEFS JUCE_USE_XRENDER=1)
else()
    list(APPEND X11_FEATURE_DEFS JUCE_USE_XRENDER=0)
    message(STATUS "midi_mapping: Xrender/Xcomposite headers not found, feature disabled")
endif()

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(midi_mapping
    COMPANY_NAME "Finotti"
    PLUGIN_MANUFACTURER_CODE Fnti
    PLUGIN_CODE Mdmp
    FORMATS VST3
    PRODUCT_NAME "midi_mapping"
    DESCRIPTION "Remap and transpose MIDI notes"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx Tools
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(midi_mapping
    PRIVATE
        src/NoteNames.cpp
        src/MappingXml.cpp
        src/PluginProcessor.cpp
        src/PluginEditor.cpp)

target_include_directories(midi_mapping PRIVATE src)

target_compile_definitions(midi_mapping
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        ${X11_FEATURE_DEFS})

target_link_libraries(midi_mapping
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MIDI_MAPPING_STATIC_RUNTIME)
    target_link_options(midi_mapping_VST3 PRIVATE
        -static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL)
endif()

# Convenience install target: cmake --install build  ->  ~/.vst3
if(NOT DEFINED MIDI_MAPPING_VST3_DIR)
    set(MIDI_MAPPING_VST3_DIR "$ENV{HOME}/.vst3")
endif()
set(MIDI_MAPPING_BUNDLE "${CMAKE_CURRENT_BINARY_DIR}/midi_mapping_artefacts/$<CONFIG>/VST3/midi_mapping.vst3")
install(DIRECTORY "${MIDI_MAPPING_BUNDLE}"
        DESTINATION "${MIDI_MAPPING_VST3_DIR}"
        USE_SOURCE_PERMISSIONS)

# ---------------------------------------------------------------------------
# Tests: a small headless host that loads the built .vst3 and checks it.
# ---------------------------------------------------------------------------
if(MIDI_MAPPING_BUILD_TESTS)
    juce_add_console_app(midi_mapping_tests PRODUCT_NAME "midi_mapping_tests")
    target_sources(midi_mapping_tests PRIVATE
        tests/TestMain.cpp
        src/NoteNames.cpp
        src/MappingXml.cpp
        src/PluginProcessor.cpp
        src/PluginEditor.cpp)
    target_include_directories(midi_mapping_tests PRIVATE src)
    target_compile_definitions(midi_mapping_tests PRIVATE
        JucePlugin_Name="midi_mapping"
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        ${X11_FEATURE_DEFS}
        MIDI_MAPPING_VST3_PATH="${MIDI_MAPPING_BUNDLE}")
    target_link_libraries(midi_mapping_tests PRIVATE
        juce::juce_audio_processors
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    add_dependencies(midi_mapping_tests midi_mapping_VST3)
endif()
