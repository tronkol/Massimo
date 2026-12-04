cmake_minimum_required (VERSION 3.22)
project (MASSIMO VERSION 1.0.0)
set (CMAKE_CXX_STANDARD 17)

option (MASSIMO_BUILD_PLUGIN "Build the plugin" ON)
option (MASSIMO_BUILD_RENDER "Build the headless test/render tool" OFF)

if (DEFINED MASSIMO_JUCE_DIR)
    add_subdirectory (${MASSIMO_JUCE_DIR} JUCE)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (JUCE)
endif()

set (MASSIMO_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
set (MASSIMO_MODULES juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics)

if (MASSIMO_BUILD_PLUGIN)
    juce_add_plugin (MASSIMO
        COMPANY_NAME "tronkol"
        BUNDLE_ID com.tronkol.massimo
        PLUGIN_MANUFACTURER_CODE Trnk
        PLUGIN_CODE Mssm
        FORMATS AU VST3 Standalone
        PRODUCT_NAME "MASSIMO"
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
        AU_MAIN_TYPE kAudioUnitType_Effect
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources (MASSIMO PRIVATE ${MASSIMO_SOURCES})
    target_compile_definitions (MASSIMO PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries (MASSIMO PRIVATE ${MASSIMO_MODULES} PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endif()

if (MASSIMO_BUILD_RENDER)
    juce_add_console_app (MassimoRender PRODUCT_NAME "MassimoRender")
    target_sources (MassimoRender PRIVATE ${MASSIMO_SOURCES} Render/Render.cpp)
    target_compile_definitions (MassimoRender PRIVATE JucePlugin_Name="MASSIMO" JucePlugin_Build_Standalone=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries (MassimoRender PRIVATE juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics juce::juce_audio_formats PUBLIC juce::juce_recommended_config_flags)
endif()
