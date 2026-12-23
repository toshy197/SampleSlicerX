cmake_minimum_required(VERSION 3.22)
project(ChopShop VERSION 1.14.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# static CRT: the plugin loads on machines without the VC++ redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(CHOPSHOP_BUILD_PLUGIN "Build the VST3 / Standalone targets" ON)
option(CHOPSHOP_BUILD_TESTS  "Build the headless tests" ON)
option(CHOPSHOP_BUILD_TOOLS  "Build the offline SampleSlicerX helper for MCP" OFF)
set(JUCE_DIR "" CACHE PATH "Existing JUCE 8 checkout. Empty = fetch from GitHub.")

if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG 8.0.4 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

# ---- core ------------------------------------------------------------------------------------
# An INTERFACE target: JUCE modules must be compiled once per final binary, not into a static lib.
add_library(ChopShopCore INTERFACE)
target_sources(ChopShopCore INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Slicer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Stretch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Patterns.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Project.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Guide.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Player.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Fx.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/FxInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Engine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/AudioFiles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/StretchWorker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/Library.cpp)
target_include_directories(ChopShopCore INTERFACE Source third_party third_party/signalsmith-stretch)
target_compile_definitions(ChopShopCore INTERFACE
    CHOPSHOP_VERSION="${PROJECT_VERSION}"
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)
target_link_libraries(ChopShopCore INTERFACE
    juce::juce_audio_basics juce::juce_audio_formats juce::juce_core
    juce::juce_data_structures juce::juce_dsp)

if(CHOPSHOP_BUILD_TOOLS)
    juce_add_console_app(SampleSlicerXTool PRODUCT_NAME "SampleSlicerXTool")
    target_sources(SampleSlicerXTool PRIVATE Tools/SlicerTool.cpp)
    target_link_libraries(SampleSlicerXTool PRIVATE ChopShopCore
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# ---- interface fonts: Inter, Pixelify Sans and Departure Mono (SIL Open Font License, Resources/fonts/OFL*.txt), built into the binary
juce_add_binary_data(ChopShopFonts
    HEADER_NAME ChopShopFonts.h
    NAMESPACE ChopShopFonts
    SOURCES
        Resources/fonts/Inter-Regular.ttf
        Resources/fonts/Inter-Medium.ttf
        Resources/fonts/Inter-SemiBold.ttf
        Resources/fonts/Inter-Bold.ttf
        Resources/fonts/PixelifySans-Regular.ttf
        Resources/fonts/PixelifySans-Medium.ttf
        Resources/fonts/PixelifySans-SemiBold.ttf
        Resources/fonts/PixelifySans-Bold.ttf
        Resources/fonts/DepartureMono-Regular.otf)

# ---- icons: SVG files exported from the design file (Resources/icons), read at run time
file(GLOB CHOPSHOP_ICONS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/icons/*.svg)
juce_add_binary_data(ChopShopIcons
    HEADER_NAME ChopShopIcons.h
    NAMESPACE ChopShopIcons
    SOURCES ${CHOPSHOP_ICONS})

# ---- tests -----------------------------------------------------------------------------------
if(CHOPSHOP_BUILD_TESTS)
    enable_testing()
    if(CHOPSHOP_BUILD_TOOLS)
        find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
        add_test(NAME SampleSlicerXMcpTest COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/Tests/McpTest.py" $<TARGET_FILE:SampleSlicerXTool>)
        set_tests_properties(SampleSlicerXMcpTest PROPERTIES TIMEOUT 120)
    endif()

    function(chopshop_add_test name source)
        juce_add_console_app(${name} PRODUCT_NAME "${name}")
        target_sources(${name} PRIVATE ${source})
        target_link_libraries(${name} PRIVATE ChopShopCore
            juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    chopshop_add_test(ChopShopCoreTest Tests/CoreTest.cpp)
    chopshop_add_test(ChopShopProjectTest Tests/ProjectTest.cpp)
    chopshop_add_test(ChopShopPlayerTest Tests/PlayerTest.cpp)
    chopshop_add_test(ChopShopFxTest Tests/FxTest.cpp)

    chopshop_add_test(ChopShopProcessorTest Tests/ProcessorTest.cpp)
    chopshop_add_test(ChopShopUiTest Tests/UiTest.cpp)
    foreach(t ChopShopProcessorTest ChopShopUiTest)
        target_sources(${t} PRIVATE Source/PluginProcessor.cpp Source/UI/Editor.cpp)
        target_link_libraries(${t} PRIVATE ChopShopFonts ChopShopIcons
            juce::juce_audio_processors juce::juce_audio_utils juce::juce_gui_basics)
    endforeach()
endif()

# ---- plugin ----------------------------------------------------------------------------------
if(CHOPSHOP_BUILD_PLUGIN)
    juce_add_plugin(ChopShop
        COMPANY_NAME "SampleSlicerX"
        PLUGIN_MANUFACTURER_CODE Chop
        PLUGIN_CODE Chsh
        FORMATS VST3 Standalone
        PRODUCT_NAME "SampleSlicerX"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        NEEDS_CURL FALSE
        NEEDS_WEB_BROWSER FALSE
        VST3_CATEGORIES Instrument Sampler
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(ChopShop PRIVATE
        Source/PluginProcessor.cpp
        Source/UI/Editor.cpp)

    target_link_libraries(ChopShop
        PRIVATE
            ChopShopCore
            ChopShopFonts
            ChopShopIcons
            juce::juce_audio_processors juce::juce_audio_utils
            juce::juce_gui_basics juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    # 1.11: the fonts' licences travel inside the VST3 bundle (Contents/Resources), since Settings > About
    # no longer lists them
    set(CHOPSHOP_LICENCES "$<TARGET_FILE_DIR:ChopShop_VST3>/../Resources")
    add_custom_command(TARGET ChopShop_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CHOPSHOP_LICENCES}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/OFL.txt" "${CHOPSHOP_LICENCES}/OFL-Inter.txt"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/OFL-PixelifySans.txt" "${CHOPSHOP_LICENCES}/OFL-PixelifySans.txt"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/OFL-DepartureMono.txt" "${CHOPSHOP_LICENCES}/OFL-DepartureMono.txt"
        VERBATIM)
endif()
