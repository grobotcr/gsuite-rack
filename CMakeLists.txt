cmake_minimum_required(VERSION 3.22)
project(GSuiteRack VERSION 0.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
option(GSUITE_CORE_ONLY "Build routing tests without JUCE" OFF)
option(GSUITE_WITH_ASIO "Enable bundled ASIO support on Windows" ON)
include(CTest)
if(BUILD_TESTING)
  add_executable(routing_tests tests/RoutingTests.cpp)
  target_include_directories(routing_tests PRIVATE Source)
  add_test(NAME routing COMMAND routing_tests)
endif()
if(GSUITE_CORE_ONLY)
  return()
endif()
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "G-RACK for Windows requires an x64 build.")
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_gui_app(GSuiteRack PRODUCT_NAME "G-RACK"
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/GRackMixer.svg"
  COMPANY_NAME "GSUITE" BUNDLE_ID "org.gsuite.rack"
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "G-RACK necesita recibir audio de tu consola o interfaz."
  LOCAL_NETWORK_PERMISSION_ENABLED TRUE
  LOCAL_NETWORK_PERMISSION_TEXT "G-RACK se conecta a Mixing Station en tu red local para seguir el canal seleccionado."
  HARDENED_RUNTIME_ENABLED FALSE)
target_sources(GSuiteRack PRIVATE Source/Main.cpp Source/Engine.cpp Source/MainComponent.cpp
  Source/PluginScanner.cpp)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(GSuiteRack PRIVATE Source/OverviewPluginHost.mm)
  set_property(TARGET GSuiteRack PROPERTY OBJCXX_STANDARD 17)
endif()
target_compile_definitions(GSuiteRack PRIVATE
  JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=0 JUCE_PLUGINHOST_VST=0
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0)
if(WIN32)
  target_link_libraries(GSuiteRack PRIVATE dbghelp)
  target_compile_definitions(GSuiteRack PRIVATE
    JUCE_ASIO=$<BOOL:${GSUITE_WITH_ASIO}> JUCE_ASIO_USE_EXTERNAL_SDK=0
    JUCE_WASAPI=1 JUCE_DIRECTSOUND=1 NOMINMAX=1 WIN32_LEAN_AND_MEAN=1)
  if(MSVC)
    target_compile_options(GSuiteRack PRIVATE /utf-8)
    if(TARGET routing_tests)
      target_compile_options(routing_tests PRIVATE /utf-8)
    endif()
  endif()
endif()
target_link_libraries(GSuiteRack PRIVATE juce::juce_audio_utils juce::juce_gui_extra
  juce::juce_recommended_config_flags)

if(BUILD_TESTING)
  add_executable(network_remote_tests tests/NetworkRemoteTests.cpp)
  target_include_directories(network_remote_tests PRIVATE Source)
  target_compile_definitions(network_remote_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
  target_link_libraries(network_remote_tests PRIVATE juce::juce_core juce::juce_recommended_config_flags)
  if(MSVC)
    target_compile_options(network_remote_tests PRIVATE /utf-8)
  endif()
  add_test(NAME network_follow_select COMMAND network_remote_tests)
  set_tests_properties(network_follow_select PROPERTIES TIMEOUT 30)
endif()

option(GSUITE_TEST_VST3 "Build an internal VST3 for UI regression tests" OFF)
if(GSUITE_TEST_VST3)
  juce_add_plugin(GSuiteTestEffect PRODUCT_NAME "GSUITE Test Effect"
    COMPANY_NAME "GSUITE" PLUGIN_MANUFACTURER_CODE Gsui PLUGIN_CODE Gste
    FORMATS VST3 IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(GSuiteTestEffect PRIVATE tests/TestEffect.cpp)
  target_compile_definitions(GSuiteTestEffect PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(GSuiteTestEffect PRIVATE juce::juce_audio_utils
    juce::juce_recommended_config_flags)
endif()
