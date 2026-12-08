cmake_minimum_required(VERSION 3.25)
project(SVSampler VERSION 1.20.11 LANGUAGES C CXX)

set(JUCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../_Tools/JUCE/_9.0.4")
if(NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE 9.0.4 not found at: ${JUCE_DIR}")
endif()
add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")

juce_add_plugin(SVSampler
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "sl23"
    BUNDLE_ID "com.sl23.svsampler"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST FALSE
    PLUGIN_MANUFACTURER_CODE sl23
    PLUGIN_CODE svs1
    FORMATS VST3
    VST3_CATEGORIES Instrument Sampler
    PRODUCT_NAME "SV-Sampler")

set(ARTWORK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/../Resources/logo.png")
set(BACKGROUND_FILE "${CMAKE_CURRENT_LIST_DIR}/../Resources/background.jpg")
if(EXISTS "${BACKGROUND_FILE}")
    list(APPEND ARTWORK_SOURCES "${BACKGROUND_FILE}")
    target_compile_definitions(SVSampler PRIVATE DCA_HAS_BACKGROUND=1)
else()
    target_compile_definitions(SVSampler PRIVATE DCA_HAS_BACKGROUND=0)
endif()
juce_add_binary_data(SVSamplerResources SOURCES ${ARTWORK_SOURCES})

juce_generate_juce_header(SVSampler)
target_sources(SVSampler PRIVATE
    PluginProcessor.cpp PluginProcessor.h PluginEditor.cpp PluginEditor.h
    ThemePalette.h ThemeHex.h MidiLearnIcon.h CompactRadioStyle.h SamplerVoiceEngine.h SamplerLayerControls.h SamplerSampleSlot.h SamplerWaveformRegion.h SamplerEmbeddedLoop.h SamplerMelodicSequencer.h SamplerPatternFile.h SamplerShareFiles.h SamplerSendDelay.h SamplerEnvelopePreview.h)
target_compile_features(SVSampler PRIVATE cxx_std_17)
target_compile_definitions(SVSampler PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1 JUCE_USE_MP3AUDIOFORMAT=1 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SVSampler PRIVATE juce::juce_audio_utils juce::juce_audio_formats SVSamplerResources
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags
           juce::juce_recommended_lto_flags)
