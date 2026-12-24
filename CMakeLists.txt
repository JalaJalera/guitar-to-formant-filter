cmake_minimum_required(VERSION 3.22)
project(GuitarFormant VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
include(CTest)
if(BUILD_TESTING)
    add_executable(DspTests Tests.cpp)
    add_test(NAME dsp COMMAND DspTests)
endif()
option(BUILD_PLUGIN "Build JUCE VST3" ON)
if(BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                        GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
    juce_add_plugin(GuitarFormant COMPANY_NAME JalaJalera
        PLUGIN_MANUFACTURER_CODE Jjla PLUGIN_CODE Gfrm
        FORMATS VST3 NEEDS_MIDI_OUTPUT TRUE PRODUCT_NAME "Guitar Formant")
    target_sources(GuitarFormant PRIVATE Plugin.cpp)
    target_compile_definitions(GuitarFormant PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(GuitarFormant PRIVATE juce::juce_audio_utils)
endif()
