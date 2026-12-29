cmake_minimum_required(VERSION 3.22)
project(FR1VocalRack VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Fondo del rack (assets/rack_bg.png) embebido como BinaryData.
# Si el archivo no existe, el build sigue funcionando y el editor
# dibuja el fondo procedural (franjas, madera y tornillos).
# ---------------------------------------------------------------------------
set(FR1_RACK_BG_PNG "${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_bg.png")

if(EXISTS "${FR1_RACK_BG_PNG}")
    juce_add_binary_data(RackAssets
        HEADER_NAME "RackAssets.h"
        NAMESPACE   RackAssets
        SOURCES     assets/rack_bg.png)
    set(FR1_HAS_RACK_BG 1)
else()
    message(STATUS "FR1: assets/rack_bg.png no encontrado; se usa fondo procedural")
    set(FR1_HAS_RACK_BG 0)
endif()

# VST3 (plugin para DAW) y Standalone (.exe independiente con audio/MIDI del sistema).
# Genera los targets FR1VocalRack_VST3 y FR1VocalRack_Standalone.
juce_add_plugin(FR1VocalRack
    COMPANY_NAME                "FR1 Audio"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     TRUE
    PLUGIN_MANUFACTURER_CODE    Fr1A
    PLUGIN_CODE                 Fr1V
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "FR1-VOCAL RACK")

juce_generate_juce_header(FR1VocalRack)

target_sources(FR1VocalRack PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

# Fuentes en UTF-8 (evita mojibake en MSVC con caracteres no ASCII)
target_compile_options(FR1VocalRack PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_compile_definitions(FR1VocalRack PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_compile_definitions(FR1VocalRack PRIVATE FR1_HAS_RACK_BG=${FR1_HAS_RACK_BG})

target_link_libraries(FR1VocalRack PRIVATE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(FR1_HAS_RACK_BG)
    target_link_libraries(FR1VocalRack PRIVATE RackAssets)
endif()
