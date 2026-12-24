cmake_minimum_required(VERSION 3.22)
project(EasyRig VERSION 0.2.31 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Apple Silicon")
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "Minimum macOS")
if(NOT JUCE_DIR)
  set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE")
endif()
set(NAM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/NeuralAmpModelerCore")
file(GLOB NAM_SRC CONFIGURE_DEPENDS "${NAM_DIR}/NAM/*.cpp" "${NAM_DIR}/NAM/wavenet/*.cpp")
add_library(rig_nam STATIC ${NAM_SRC})
target_sources(rig_nam PRIVATE
 "${NAM_DIR}/Dependencies/AudioDSPTools/dsp/dsp.cpp"
 "${NAM_DIR}/Dependencies/AudioDSPTools/dsp/NoiseGate.cpp"
 "${NAM_DIR}/Dependencies/AudioDSPTools/dsp/RecursiveLinearFilter.cpp")
target_include_directories(rig_nam PUBLIC "${NAM_DIR}" "${NAM_DIR}/Dependencies/eigen"
  "${NAM_DIR}/Dependencies/nlohmann" "${NAM_DIR}/Dependencies/AudioDSPTools/dsp")
target_compile_definitions(rig_nam PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
target_compile_options(rig_nam PRIVATE -O3)
add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
juce_add_plugin(EasyRig COMPANY_NAME "Chicken Chukka" PRODUCT_NAME "ECAmp"
  BUNDLE_ID "audio.chickenchukka.easyrig" PLUGIN_MANUFACTURER_CODE ChCk PLUGIN_CODE ERg1
  FORMATS AU IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(EasyRig PRIVATE src/Processor.cpp src/Editor.cpp src/Engine.cpp)
target_compile_definitions(EasyRig PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(EasyRig PRIVATE rig_nam juce::juce_audio_processors juce::juce_gui_basics)
set_property(TARGET EasyRig_AU APPEND PROPERTY LINK_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/Factory/ECAmp Studio Clean.nam"
  "${CMAKE_CURRENT_SOURCE_DIR}/Factory/ECAmp Compact Cab.wav")
add_custom_command(TARGET EasyRig_AU POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Factory" "$<TARGET_BUNDLE_DIR:EasyRig_AU>/Contents/Resources/Factory"
  COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:EasyRig_AU>" VERBATIM)
add_executable(rig_check tools/rig_check.cpp src/Engine.cpp)
target_include_directories(rig_check PRIVATE src)
target_link_libraries(rig_check PRIVATE rig_nam)
add_executable(rig_render tools/render.cpp src/Engine.cpp)
target_include_directories(rig_render PRIVATE src)
target_link_libraries(rig_render PRIVATE rig_nam)
add_executable(rig_panel_check tools/panel_check.cpp)
target_link_libraries(rig_panel_check PRIVATE EasyRig rig_nam)
target_include_directories(rig_panel_check PRIVATE "${JUCE_DIR}/modules")
target_compile_definitions(rig_panel_check PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
# NAM architectures register themselves in static initializers. Keep all
# registration units when linking static archives on macOS.
add_executable(ecamp_check tools/ecamp_check.cpp src/Engine.cpp)
target_include_directories(ecamp_check PRIVATE src)
target_link_libraries(ecamp_check PRIVATE rig_nam)
foreach(tool rig_check rig_render rig_panel_check)
  add_custom_command(TARGET ${tool} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/Factory" "$<TARGET_FILE_DIR:${tool}>/Factory")
endforeach()
foreach(final_target EasyRig_AU rig_check rig_render rig_panel_check ecamp_check)
  target_link_options(${final_target} PRIVATE "LINKER:-force_load,$<TARGET_FILE:rig_nam>")
  target_link_libraries(${final_target} PRIVATE "-framework Accelerate")
endforeach()
enable_testing()
add_test(NAME rig_core COMMAND rig_check)

add_executable(processor_regression EXCLUDE_FROM_ALL tools/processor_regression.cpp)
target_link_libraries(processor_regression PRIVATE EasyRig rig_nam)
target_include_directories(processor_regression PRIVATE src "${JUCE_DIR}/modules")
target_compile_definitions(processor_regression PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_options(processor_regression PRIVATE "LINKER:-force_load,$<TARGET_FILE:rig_nam>")
target_link_libraries(processor_regression PRIVATE "-framework Accelerate")
