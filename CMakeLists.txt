cmake_minimum_required(VERSION 3.22)
project(Carmesi VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Runtime estático en MSVC: el .vst3 no necesita instalar el redistribuible de Visual C++.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CARMESI_JUCE_PATH "" CACHE PATH "Copia local de JUCE (opcional; si está vacío se descarga)")
if(CARMESI_JUCE_PATH)
  add_subdirectory(${CARMESI_JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.6 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

function(carmesi_plugin target product code mask)
  juce_add_plugin(${target}
    PRODUCT_NAME "${product}"
    COMPANY_NAME "Carmesi Audio"
    BUNDLE_ID "com.carmesiaudio.${target}"
    PLUGIN_MANUFACTURER_CODE Crms
    PLUGIN_CODE ${code}
    FORMATS VST3
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)
  target_sources(${target} PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_compile_definitions(${target} PUBLIC
    CM_MASK=${mask} JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
  if(MSVC)
    target_compile_options(${target} PUBLIC /utf-8)
  endif()
  target_link_libraries(${target}
    PRIVATE juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

# Máscara: Tune 1, Preamp 2, EQ 4, Dynamics 8, Air 16, FX 32, Space 64
carmesi_plugin(Carmesi      "Carmesi"          Cm00 127)
carmesi_plugin(CarmesiTune  "Carmesi Tune"     Cm01 1)
carmesi_plugin(CarmesiEQ    "Carmesi EQ"       Cm02 20)
carmesi_plugin(CarmesiDyn   "Carmesi Dynamics" Cm03 8)
carmesi_plugin(CarmesiSpace "Carmesi Space"    Cm04 64)
carmesi_plugin(CarmesiFX    "Carmesi FX"       Cm05 32)

option(CARMESI_TESTS "Compilar las pruebas del motor de audio" ON)
if(CARMESI_TESTS)
  enable_testing()
  add_executable(dsp_tests tests/dsp_tests.cpp)
  if(MSVC)
    target_compile_options(dsp_tests PRIVATE /utf-8)
  endif()
  add_test(NAME dsp COMMAND dsp_tests)
endif()
