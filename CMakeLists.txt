cmake_minimum_required(VERSION 3.22)
project(VolanteStudy VERSION 0.4.6 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_library(volante_core src/Core.cpp src/Echo.cpp)
target_include_directories(volante_core PUBLIC src)
target_compile_options(volante_core PRIVATE -ffp-contract=off)
add_executable(volante_render tools/render.cpp)
target_link_libraries(volante_render PRIVATE volante_core)
target_compile_options(volante_render PRIVATE -ffp-contract=off)
add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
juce_add_plugin(VolanteStudy COMPANY_NAME "Chicken Chukka" PRODUCT_NAME "Volante"
  BUNDLE_ID "local.chickenchukka.volante" PLUGIN_MANUFACTURER_CODE ChCk PLUGIN_CODE VlE1
  PLIST_TO_MERGE "<plist><dict><key>CFBundleIconFile</key><string>Volante.icns</string></dict></plist>"
  FORMATS Standalone AU COPY_PLUGIN_AFTER_BUILD FALSE IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE
  MICROPHONE_PERMISSION_ENABLED TRUE MICROPHONE_PERMISSION_TEXT "Process the selected guitar input with four echo heads.")
juce_add_binary_data(VolanteSpringData SOURCES assets/spring-short.wav assets/spring-32.wav assets/spring-80.wav assets/spring-127.wav
    assets/spring-delta-1.wav assets/spring-delta-2.wav)
target_sources(VolanteStudy PRIVATE src/Processor.cpp src/Panel.cpp src/PresetBank.cpp)
target_compile_definitions(VolanteStudy PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(VolanteStudy PRIVATE volante_core VolanteSpringData juce::juce_dsp juce::juce_audio_utils)
if(APPLE)
  enable_language(OBJCXX)
  set_source_files_properties(assets/Volante.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  target_sources(VolanteStudy_Standalone PRIVATE assets/Volante.icns)
  target_sources(VolanteStudy_AU PRIVATE assets/Volante.icns)
  target_sources(VolanteStudy_Standalone PRIVATE src/MigrateSettings.mm)
  add_custom_command(TARGET VolanteStudy_Standalone POST_BUILD
    COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:VolanteStudy_Standalone>"
    VERBATIM)
  add_custom_command(TARGET VolanteStudy_AU POST_BUILD
    COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:VolanteStudy_AU>"
    VERBATIM)
endif()

add_executable(volante_playtest tools/playtest.cpp)
target_link_libraries(volante_playtest PRIVATE VolanteStudy)
target_include_directories(volante_playtest PRIVATE "${JUCE_DIR}/modules")
target_compile_definitions(volante_playtest PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)

add_executable(volante_paneltest tools/paneltest.cpp)
target_link_libraries(volante_paneltest PRIVATE VolanteStudy VolanteSpringData)
target_include_directories(volante_paneltest PRIVATE "${JUCE_DIR}/modules")
target_compile_definitions(volante_paneltest PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)

add_executable(volante_preset_test EXCLUDE_FROM_ALL tools/preset_test.cpp)
target_link_libraries(volante_preset_test PRIVATE VolanteStudy VolanteSpringData)
target_include_directories(volante_preset_test PRIVATE "${JUCE_DIR}/modules")
target_compile_definitions(volante_preset_test PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
