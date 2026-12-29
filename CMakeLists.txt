cmake_minimum_required(VERSION 3.22)

# Must be set before project(). Universal binary: Apple Silicon and Intel in one file.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest supported macOS")
if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()

project(KP3ControlCenter VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(KP3_BUILD_PLUGINS "Build VST3 (all systems) and AU (macOS)" ON)
option(KP3_BUILD_TESTS "Build the tests" ON)
option(KP3_COPY_PLUGINS "Copy finished plug-ins into the user's plug-in folders" OFF)
option(KP3_MINIMAL_LINUX "Linux only: build without ALSA, Xrandr, Xinerama and Xcursor (no MIDI ports!)" OFF)
set(KP3_JUCE_PATH "" CACHE PATH "Use this JUCE checkout instead of downloading it")
set(KP3_COMPANY_ID "org.kp3controlcenter" CACHE STRING "Reverse-domain prefix of the bundle identifiers")

# ---- JUCE, pinned to one exact commit (8.0.15) ----
if(KP3_JUCE_PATH)
    add_subdirectory("${KP3_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 91ad83ae34a81e0833b1a2b0866f54846370ae53)
    FetchContent_MakeAvailable(JUCE)
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

set(KP3_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
if(KP3_MINIMAL_LINUX)
    list(APPEND KP3_DEFINITIONS JUCE_ALSA=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
endif()

juce_add_binary_data(KP3Data SOURCES Resources/Effects/kp3_programs.json)
set_target_properties(KP3Data PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---- Core engine: no GUI code ----
set(KP3_CORE_SOURCES
    Source/Core/ApplicationCore.cpp
    Source/MIDI/MidiProtocolParser.cpp
    Source/MIDI/MidiMapper.cpp
    Source/MIDI/MidiLearnEngine.cpp
    Source/MIDI/MidiMessageScheduler.cpp
    Source/MIDI/MidiClockEngine.cpp
    Source/Device/DeviceManager.cpp
    Source/Automation/AutomationPattern.cpp
    Source/Automation/XYAutomationEngine.cpp
    Source/Programs/ProgramManager.cpp
    Source/Presets/PresetManager.cpp)

set(KP3_GUI_SOURCES
    Source/GUI/Theme.cpp
    Source/GUI/XYPadComponent.cpp
    Source/GUI/ControlPage.cpp
    Source/GUI/BrowserPage.cpp
    Source/GUI/MatrixPage.cpp
    Source/GUI/AutomationPage.cpp
    Source/GUI/SettingsPage.cpp
    Source/GUI/MainComponent.cpp)

function(kp3_configure target)
    target_compile_definitions(${target} PUBLIC ${KP3_DEFINITIONS})
    target_link_libraries(${target}
        PRIVATE KP3Data juce::juce_audio_devices ${ARGN}
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

# ---- Standalone application (primary product) ----
juce_add_gui_app(KP3Standalone
    PRODUCT_NAME "KP3 Control Center"
    COMPANY_NAME "KP3 Control Center"
    BUNDLE_ID "${KP3_COMPANY_ID}.app")
target_sources(KP3Standalone PRIVATE Source/Standalone/Main.cpp ${KP3_CORE_SOURCES} ${KP3_GUI_SOURCES})
target_compile_definitions(KP3Standalone PRIVATE JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")
kp3_configure(KP3Standalone juce::juce_gui_basics)

# ---- Plug-ins ----
if(KP3_BUILD_PLUGINS)
    set(KP3_FORMATS VST3)
    if(APPLE)
        list(APPEND KP3_FORMATS AU)
    endif()

    juce_add_plugin(KP3Plugin
        PRODUCT_NAME "KP3 Control Center"
        COMPANY_NAME "KP3 Control Center"
        BUNDLE_ID "${KP3_COMPANY_ID}.plugin"
        PLUGIN_MANUFACTURER_CODE Kp3c
        PLUGIN_CODE Kp3p
        FORMATS ${KP3_FORMATS}
        IS_MIDI_EFFECT TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        AU_MAIN_TYPE kAudioUnitType_MIDIProcessor
        VST3_CATEGORIES Fx Tools
        COPY_PLUGIN_AFTER_BUILD ${KP3_COPY_PLUGINS})
    target_sources(KP3Plugin PRIVATE Source/Plugin/PluginProcessor.cpp ${KP3_CORE_SOURCES} ${KP3_GUI_SOURCES})
    kp3_configure(KP3Plugin juce::juce_gui_basics juce::juce_audio_processors)
endif()

# ---- Tests ----
if(KP3_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(KP3Tests PRODUCT_NAME "KP3Tests")
    target_sources(KP3Tests PRIVATE
        Tests/Main.cpp Tests/MIDI/ProtocolTests.cpp Tests/Unit/EngineTests.cpp Tests/Integration/LoopbackTests.cpp
        ${KP3_CORE_SOURCES})
    kp3_configure(KP3Tests juce::juce_graphics)
    add_test(NAME KP3Tests COMMAND KP3Tests)

    juce_add_gui_app(KP3GuiSnapshot PRODUCT_NAME "KP3GuiSnapshot")
    target_sources(KP3GuiSnapshot PRIVATE Tests/Host/GuiSnapshot.cpp ${KP3_CORE_SOURCES} ${KP3_GUI_SOURCES})
    kp3_configure(KP3GuiSnapshot juce::juce_gui_basics)
    set_target_properties(KP3GuiSnapshot PROPERTIES EXCLUDE_FROM_ALL ON)

    if(KP3_BUILD_PLUGINS)
        juce_add_console_app(KP3HostTest PRODUCT_NAME "KP3HostTest")
        target_sources(KP3HostTest PRIVATE Tests/Host/Vst3HostTest.cpp)
        kp3_configure(KP3HostTest juce::juce_audio_processors)
        target_compile_definitions(KP3HostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
        add_test(NAME KP3HostTest COMMAND KP3HostTest "$<TARGET_FILE:KP3Plugin_VST3>")
    endif()
endif()
