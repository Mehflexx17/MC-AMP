cmake_minimum_required(VERSION 3.22)

project(MC_AMP VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Keep build artifacts organized
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# Add JUCE
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND MSVC)
        include(cmake/JuceClangCompatibility.cmake)
    endif()
    add_subdirectory(external/JUCE)
else()
    message(FATAL_ERROR "JUCE not found in external/JUCE. Please clone JUCE 8 into external/JUCE.")
endif()

# Shared core library (DSP, Audio, MIDI, Presets, Localization, Settings)
set(MC_AMP_CORE_SOURCES
    Source/Localization/LocalizationManager.cpp
    Source/Settings/AppSettings.cpp
    Source/Settings/UpdateChecker.cpp
    Source/Audio/AsioBridge.cpp
    Source/Audio/AudioEngine.cpp
    Source/Amplifier/AmplifierEngine.cpp
    Source/Cabinet/CabinetSimulator.cpp
    Source/Effects/AllEffects.cpp
    Source/Effects/EffectsChain.cpp
    Source/MIDI/MidiController.cpp
    Source/Presets/PresetManager.cpp
)

add_library(MC_AMP_Core STATIC ${MC_AMP_CORE_SOURCES})

target_include_directories(MC_AMP_Core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
)

target_link_libraries(MC_AMP_Core
    PUBLIC
        juce::juce_core
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_dsp
)

target_compile_definitions(MC_AMP_Core
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_ALSA=0
        JUCE_JACK=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
        MC_AMP_VERSION_STR="${PROJECT_VERSION}"
)

if(WIN32)
    target_link_libraries(MC_AMP_Core PUBLIC ole32 oleaut32 uuid winmm advapi32 winhttp)
    if(MSVC)
        target_compile_options(MC_AMP_Core PUBLIC /utf-8)
        target_compile_options(MC_AMP_Core PRIVATE /W4)
    elseif(MINGW)
        target_compile_options(MC_AMP_Core PRIVATE -Wall -Wextra -Wno-unused-parameter)
    endif()
endif()

# Standalone GUI Application
set(MC_AMP_PEDAL_ART)
foreach(index RANGE 0 17)
    if(index LESS 10)
        set(index "0${index}")
    endif()
    list(APPEND MC_AMP_PEDAL_ART "Assets/Blender/pedal_${index}.png")
endforeach()
file(GLOB STUDIO_ART CONFIGURE_DEPENDS "Assets/Studio/*.png")
juce_add_binary_data(MC_AMP_GearArt NAMESPACE GearArt HEADER_NAME GearArt.h
    SOURCES ${STUDIO_ART} Assets/Blender/amp.png Assets/Blender/cabinet.png ${MC_AMP_PEDAL_ART})

juce_add_gui_app(MC_AMP
    PRODUCT_NAME "MC AMP"
    COMPANY_NAME "MC AMP Open Source"
    BUNDLE_ID "org.mcamp.standalone"
    VERSION "${PROJECT_VERSION}"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/mca_icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/mca_icon.png"
)

if(WIN32)
    # JUCE's resource rule does not depend on its version metadata input.
    # Refresh the generated resource when CMake configures the application.
    get_target_property(mcamp_info MC_AMP JUCE_INFO_FILE)
    get_target_property(mcamp_generated MC_AMP JUCE_GENERATED_SOURCES_DIRECTORY)
    add_custom_command(OUTPUT "${mcamp_generated}/MC_AMP_resources.rc"
        APPEND DEPENDS "${mcamp_info}")
endif()

target_sources(MC_AMP
    PRIVATE
        Source/Application/Main.cpp
        Source/Application/MainWindow.cpp
        Source/UI/LookAndFeel_McAmp.cpp
        Source/UI/MainComponent.cpp
        Source/UI/HomeView.cpp
        Source/UI/AmplifierView.cpp
        Source/UI/StompboxPedalComponent.cpp
        Source/UI/EffectsView.cpp
        Source/UI/MidiView.cpp
        Source/UI/PresetsView.cpp
        Source/UI/LevelMeterComponent.cpp
        Source/UI/SettingsView.cpp
)

target_link_libraries(MC_AMP
    PRIVATE
        MC_AMP_Core
        MC_AMP_GearArt
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(MC_AMP
    PRIVATE
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MC_AMP,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MC_AMP,JUCE_VERSION>"
)

# Automated Tests
include(FetchContent)
FetchContent_Declare(mcamp_nam
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG 98e6836298529c130241c3a54fc990a2c841f3ec
    GIT_SUBMODULES Dependencies/eigen
    SOURCE_SUBDIR mcamp-no-upstream-targets
)
FetchContent_MakeAvailable(mcamp_nam)
file(GLOB_RECURSE MC_AMP_NAM_SOURCES CONFIGURE_DEPENDS "${mcamp_nam_SOURCE_DIR}/NAM/*.cpp")
add_library(MC_AMP_NAM OBJECT ${MC_AMP_NAM_SOURCES})
target_include_directories(MC_AMP_NAM SYSTEM PUBLIC
    "${mcamp_nam_SOURCE_DIR}/NAM"
    "${mcamp_nam_SOURCE_DIR}/Dependencies/eigen"
    "${mcamp_nam_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_definitions(MC_AMP_NAM PUBLIC NOMINMAX NAM_SAMPLE_FLOAT)
set_source_files_properties(Source/Audio/AudioEngine.cpp PROPERTIES
    COMPILE_DEFINITIONS "NOMINMAX;NAM_SAMPLE_FLOAT"
    INCLUDE_DIRECTORIES "${mcamp_nam_SOURCE_DIR}/NAM;${mcamp_nam_SOURCE_DIR}/Dependencies/eigen;${mcamp_nam_SOURCE_DIR}/Dependencies/nlohmann")
target_sources(MC_AMP PRIVATE $<TARGET_OBJECTS:MC_AMP_NAM>)
if(MSVC)
    target_compile_options(MC_AMP_NAM PRIVATE /EHsc)
endif()

juce_add_plugin(MC_AMP_FX
    COMPANY_NAME "MC AMP Open Source"
    BUNDLE_ID "org.mcamp.fx"
    PLUGIN_MANUFACTURER_CODE McAo
    PLUGIN_CODE McFx
    PRODUCT_NAME "MC AMP FX"
    FORMATS VST3 Standalone
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Fx
)
if(WIN32)
    # Rebuild Explorer's version resource when JUCE regenerates its metadata.
    foreach(target IN ITEMS MC_AMP MC_AMP_FX)
        get_target_property(juce_gen_dir ${target} JUCE_GENERATED_SOURCES_DIRECTORY)
        add_custom_command(OUTPUT "${juce_gen_dir}/${target}_resources.rc" APPEND
            DEPENDS "${juce_gen_dir}/Info.txt")
    endforeach()
endif()
target_sources(MC_AMP_FX PRIVATE Source/Plugin/PluginProcessor.cpp)
target_link_libraries(MC_AMP_FX PRIVATE MC_AMP_Core MC_AMP_GearArt juce::juce_audio_processors juce::juce_audio_utils)
target_include_directories(MC_AMP_FX SYSTEM PRIVATE
    "${mcamp_nam_SOURCE_DIR}/NAM"
    "${mcamp_nam_SOURCE_DIR}/Dependencies/eigen"
    "${mcamp_nam_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_definitions(MC_AMP_FX PRIVATE NOMINMAX NAM_SAMPLE_FLOAT)
target_sources(MC_AMP_FX_Standalone PRIVATE Source/Plugin/StudioApplication.cpp $<TARGET_OBJECTS:MC_AMP_NAM>)
target_compile_definitions(MC_AMP_FX_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_sources(MC_AMP_FX_VST3 PRIVATE $<TARGET_OBJECTS:MC_AMP_NAM>)
target_compile_definitions(MC_AMP_FX PUBLIC JUCE_VST3_CAN_REPLACE_VST2=0)

enable_testing()
add_executable(MC_AMP_Tests
    Tests/TestMain.cpp
    Tests/LocalizationTests.cpp
    Tests/RenderedDialTests.cpp
    Tests/SettingsTests.cpp
    Tests/AudioEngineTests.cpp
    Tests/DspTests.cpp
    Tests/MidiAndPresetTests.cpp
    Tests/NamStageTests.cpp
)

target_link_libraries(MC_AMP_Tests
    PRIVATE
        MC_AMP_Core
)
target_sources(MC_AMP_Tests PRIVATE $<TARGET_OBJECTS:MC_AMP_NAM>)
set_source_files_properties(Tests/NamStageTests.cpp PROPERTIES
    COMPILE_DEFINITIONS "NOMINMAX;NAM_SAMPLE_FLOAT"
    INCLUDE_DIRECTORIES "${mcamp_nam_SOURCE_DIR}/NAM;${mcamp_nam_SOURCE_DIR}/Dependencies/eigen;${mcamp_nam_SOURCE_DIR}/Dependencies/nlohmann")

add_test(NAME MC_AMP_UnitTests COMMAND MC_AMP_Tests)
