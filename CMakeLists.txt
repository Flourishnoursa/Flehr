cmake_minimum_required(VERSION 3.22)

project(Flehr VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: local copy if FLEHR_JUCE_DIR is set, otherwise downloaded automatically.
set(FLEHR_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")
option(FLEHR_TESTS "Build the offline DSP test" OFF)
if(FLEHR_JUCE_DIR)
    add_subdirectory(${FLEHR_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.9.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(FlehrData SOURCES
    Resources/Barlow-ExtraLight.ttf
    Resources/Barlow-Light.ttf
    Resources/Barlow-Regular.ttf
)

set(FLEHR_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
set(FLEHR_LIBS juce::juce_audio_utils juce::juce_dsp)
set(FLEHR_FLAGS juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- Flehr: the generative synth ---------------------------------------------
juce_add_plugin(Flehr
    COMPANY_NAME "Sawdat"
    PLUGIN_MANUFACTURER_CODE Sawd
    PLUGIN_CODE Flr1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Flehr"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
)
target_sources(Flehr PRIVATE
    Source/FlehrProcessor.cpp Source/FlehrEditor.cpp
    Source/PlantSynth.cpp Source/FxChain.cpp Source/FlehrLook.cpp)
target_compile_definitions(Flehr PUBLIC ${FLEHR_DEFS} FLEHR_SYNTH=1)
target_link_libraries(Flehr PRIVATE FlehrData ${FLEHR_LIBS} PUBLIC ${FLEHR_FLAGS})

# ---- FlehrFX: the six effects on their own ------------------------------------
juce_add_plugin(FlehrFX
    COMPANY_NAME "Sawdat"
    PLUGIN_MANUFACTURER_CODE Sawd
    PLUGIN_CODE FlrX
    FORMATS VST3 Standalone
    PRODUCT_NAME "FlehrFX"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
)
target_sources(FlehrFX PRIVATE
    Source/FlehrFXProcessor.cpp Source/FlehrFXEditor.cpp
    Source/FxChain.cpp Source/FlehrLook.cpp)
target_compile_definitions(FlehrFX PUBLIC ${FLEHR_DEFS})
target_link_libraries(FlehrFX PRIVATE FlehrData ${FLEHR_LIBS} PUBLIC ${FLEHR_FLAGS})

if(FLEHR_TESTS)
    juce_add_console_app(FlehrTest PRODUCT_NAME "FlehrTest")
    target_sources(FlehrTest PRIVATE Tests/FlehrTest.cpp Source/PlantSynth.cpp Source/FxChain.cpp)
    target_compile_definitions(FlehrTest PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(FlehrTest PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
endif()
