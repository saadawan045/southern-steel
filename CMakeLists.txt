cmake_minimum_required(VERSION 3.22)
project(SouthernSteel VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(JUCE_DIR "" CACHE PATH "Path to JUCE 8")
add_subdirectory("${JUCE_DIR}" juce)

juce_add_plugin(SouthernSteel
    COMPANY_NAME "Homebrew Audio" PLUGIN_MANUFACTURER_CODE Hmbw PLUGIN_CODE Sst1
    FORMATS VST3 PRODUCT_NAME "Southern Steel"
    VST3_CATEGORIES Fx Distortion COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(SouthernSteel PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(SouthernSteel PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(SouthernSteel PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

# The check tool reuses the plugin's compiled code, so JUCE is only built once.
add_executable(SteelCheck Tests/Check.cpp Tests/Stage.cpp Tests/Pinch.cpp)
target_include_directories(SteelCheck PRIVATE $<TARGET_PROPERTY:SouthernSteel,INCLUDE_DIRECTORIES> Source)
target_compile_definitions(SteelCheck PRIVATE $<TARGET_PROPERTY:SouthernSteel,COMPILE_DEFINITIONS>)
target_link_libraries(SteelCheck PRIVATE SouthernSteel)
target_link_options(SteelCheck PRIVATE /DEBUG)      # names in crash reports
