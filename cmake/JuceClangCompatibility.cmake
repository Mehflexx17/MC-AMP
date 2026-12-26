# JUCE 8.0.6 has an unused AudioPluginInstance constructor that passes
# a decayed array to AudioProcessor. clang-cl diagnoses it at definition time.
set(juce_instance_header "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/modules/juce_audio_processors/processors/juce_AudioPluginInstance.h")
file(READ "${juce_instance_header}" juce_instance_source)
string(REPLACE
    "AudioPluginInstance (const short channelLayoutList[numLayouts][2]) : AudioProcessor (channelLayoutList) {}"
    "AudioPluginInstance (const short (&channelLayoutList)[numLayouts][2]) : AudioProcessor (channelLayoutList) {}"
    juce_instance_patched "${juce_instance_source}")
if(NOT juce_instance_patched STREQUAL juce_instance_source)
    file(WRITE "${juce_instance_header}" "${juce_instance_patched}")
endif()
set(juce_processor_header "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/modules/juce_audio_processors/processors/juce_AudioProcessor.h")
file(READ "${juce_processor_header}" juce_processor_source)
set(juce_layout_signature "    AudioProcessor (const std::initializer_list<const short[2]>& channelLayoutList)")
if(NOT juce_processor_source MATCHES "AudioProcessor \\(const short \\(&channelLayoutList")
    string(REPLACE "${juce_layout_signature}"
        "    template <size_t numLayouts>\n    AudioProcessor (const short (&channelLayoutList)[numLayouts][2])\n        : AudioProcessor (busesPropertiesFromLayoutArray (layoutListToArray (channelLayoutList))) {}\n\n${juce_layout_signature}"
        juce_processor_patched "${juce_processor_source}")
    if(NOT juce_processor_patched STREQUAL juce_processor_source)
        file(WRITE "${juce_processor_header}" "${juce_processor_patched}")
    endif()
endif()
