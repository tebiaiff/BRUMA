cmake_minimum_required(VERSION 3.22)
project(BRUMA VERSION 1.3.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

# JUCE: usa una copia local (-DJUCE_DIR=/ruta/a/JUCE) o la descarga sola
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(BRUMA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BRUMA_FORMATS AU)
endif()

# --- BRUMA: el sinte (instrumento MIDI) -------------------------------------
juce_add_plugin(BRUMA
    COMPANY_NAME "Bruma Audio"
    PLUGIN_MANUFACTURER_CODE Brma
    PLUGIN_CODE Brm1
    FORMATS ${BRUMA_FORMATS}
    PRODUCT_NAME "BRUMA"
    BUNDLE_ID com.brumaaudio.bruma
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

# --- BRUMA FX: el mismo rack como efecto de audio ----------------------------
juce_add_plugin(BRUMA_FX
    COMPANY_NAME "Bruma Audio"
    PLUGIN_MANUFACTURER_CODE Brma
    PLUGIN_CODE Brfx
    FORMATS ${BRUMA_FORMATS}
    PRODUCT_NAME "BRUMA FX"
    BUNDLE_ID com.brumaaudio.brumafx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Delay
    AU_MAIN_TYPE kAudioUnitType_Effect)

foreach(target BRUMA BRUMA_FX)
    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    # fuentes en UTF-8 (tildes y eñes en los textos) también con MSVC
    target_compile_options(${target} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endforeach()

target_compile_definitions(BRUMA PRIVATE BRUMA_FX=0)

# --- Tests del motor (C++ puro, sin JUCE): cmake --build build --target BrumaTests ---
add_executable(BrumaTests tools/tests.cpp)
target_include_directories(BrumaTests PRIVATE Source)
target_compile_options(BrumaTests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# --- Test de host (opcional): instancia el plugin real, toca todos los presets, guarda capturas de la interfaz ---
option(BRUMA_HOST_TEST "Compilar el test de host" OFF)
if(BRUMA_HOST_TEST)
    foreach(fx 0 1)
        juce_add_console_app(BrumaHostTest${fx} PRODUCT_NAME "BrumaHostTest${fx}")
        target_sources(BrumaHostTest${fx} PRIVATE tools/host_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
        target_include_directories(BrumaHostTest${fx} PRIVATE Source)
        target_compile_definitions(BrumaHostTest${fx} PRIVATE BRUMA_FX=${fx} JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_compile_options(BrumaHostTest${fx} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
        target_link_libraries(BrumaHostTest${fx} PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
    endforeach()
endif()
target_compile_definitions(BRUMA_FX PRIVATE BRUMA_FX=1)
