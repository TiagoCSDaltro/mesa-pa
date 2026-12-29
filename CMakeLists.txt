cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
if(NOT DEFINED VERSAO)
  set(VERSAO "0.3.0")
endif()
if(NOT DEFINED MESA_REPO)
  set(MESA_REPO "TiagoCSDaltro/mesa-pa")
endif()
project(MesaPA VERSION ${VERSAO} LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JUCE_DIR_LOCAL "" CACHE PATH "Pasta do JUCE")
add_subdirectory(${JUCE_DIR_LOCAL} juce)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/arte/icone.png")
  set(ICONE ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/arte/icone.png")
endif()
juce_add_gui_app(MesaPA ${ICONE} PRODUCT_NAME "Rack Live" BUNDLE_ID "br.tiago.mesapa" COMPANY_NAME "Tiago"
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "O Rack Live recebe os canais da mesa pela interface de audio."
  PLIST_TO_MERGE "<plist><dict><key>LSAppNapIsDisabled</key><true/></dict></plist>")
target_sources(MesaPA PRIVATE src/Main.cpp src/Rede.cpp src/Encaixe.cpp)
juce_add_binary_data(MesaWeb SOURCES web/ipad.html web/icone.png web/logo.png)
if(APPLE)
  target_sources(MesaPA PRIVATE src/Teclas.mm src/EncaixeMac.mm src/LerPdf.mm)
  target_link_libraries(MesaPA PRIVATE "-framework PDFKit" "-framework Quartz")
endif()
target_compile_definitions(MesaPA PRIVATE VERSAO_APP="${VERSAO}" MESA_REPO="${MESA_REPO}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1
  $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>
  $<$<PLATFORM_ID:Linux>:JUCE_ALSA=0> $<$<PLATFORM_ID:Linux>:JUCE_USE_XRANDR=0> $<$<PLATFORM_ID:Linux>:JUCE_USE_XINERAMA=0>
  $<$<PLATFORM_ID:Linux>:JUCE_USE_XCURSOR=0> $<$<PLATFORM_ID:Linux>:JUCE_USE_XSHM=0> $<$<PLATFORM_ID:Linux>:JUCE_USE_XRENDER=0>)
target_link_libraries(MesaPA PRIVATE MesaWeb juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_cryptography juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags)
if(TESTES)
  juce_add_plugin(PlugTeste PRODUCT_NAME "PlugTeste" FORMATS VST3 PLUGIN_CODE Ptst PLUGIN_MANUFACTURER_CODE Tste)
  target_sources(PlugTeste PRIVATE testes/PlugTeste.cpp)
  target_compile_definitions(PlugTeste PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0)
  target_link_libraries(PlugTeste PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()
