cmake_minimum_required(VERSION 3.22)

project(Diligence VERSION 1.1.0 LANGUAGES C CXX)

# Windows : runtime C++ lié statiquement -> l'exe tourne sans installer
# « Visual C++ Redistributable » (indispensable pour un installateur autonome).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ------------------------------------------------------------------------------
# JUCE : soit un dossier local (-DJUCE_DIR=C:/dev/JUCE), soit téléchargé automatiquement.
# ------------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Dossier JUCE local (optionnel)")

if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
# ASIO (Windows) : depuis JUCE 8.0.11, l'API ASIO embarque ses propres en-têtes
# (modules/juce_audio_devices/native/asio/) avec les typedefs historiques « long »,
# compatibles avec tout hôte ASIO. Le SDK Steinberg n'est donc plus nécessaire pour
# compiler l'application : ASIO est activé par défaut.
#
# Le SDK Steinberg reste téléchargeable (https://www.steinberg.net/developers/) et
# peut toujours être fourni via -DASIO_SDK_DIR=C:/dev/asiosdk si un en-tête
# personnalisé est requis ; il n'est alors PAS injecté dans JUCE (qui garde ses
# en-têtes embarqués) pour éviter toute incompatibilité de typedef.
# ------------------------------------------------------------------------------
# Version affichée, avec suffixe de pré-version éventuel (la CI la remplit depuis le tag : v1.0.0-beta.2 → 1.0.0-beta.2).
set(DILIGENCE_VERSION_LABEL "${PROJECT_VERSION}" CACHE STRING "Version affichée (ex. 1.0.0-beta.2)")
if(NOT DILIGENCE_VERSION_LABEL MATCHES "^${PROJECT_VERSION}(-[0-9A-Za-z.]+)?$")
    message(FATAL_ERROR "DILIGENCE_VERSION_LABEL (${DILIGENCE_VERSION_LABEL}) doit commencer par la version du projet (${PROJECT_VERSION})")
endif()

set(ASIO_SDK_DIR "" CACHE PATH "Dossier du SDK ASIO de Steinberg (contient common/iasiodrv.h)")

set(DILIGENCE_CORE_SOURCES
    Source/Core/AutoUpdater.cpp
    Source/Devices/TascamUS16x08.cpp
    Source/Devices/ProfileRegistry.cpp
    Source/Devices/DriverProbe.cpp
    Source/Dsp/ChannelStrip.cpp
    Source/Dsp/FxUnits.cpp
    Source/Bridge/MatrixEngine.cpp
    Source/Bridge/MatrixModel.cpp
    Source/Bridge/Vban.cpp
    Source/Bridge/DawBridge.cpp
    Source/Bridge/ObsMegaDock.cpp
    Source/Midi/MidiMapper.cpp
    Source/Audio/AudioEngine.cpp)

# Capture du son des applis : WASAPI (Windows) ou implémentation vide ailleurs
if(WIN32)
    set(DILIGENCE_APPCAPTURE_SOURCE Source/Bridge/AppCaptureWin.cpp)
else()
    set(DILIGENCE_APPCAPTURE_SOURCE Source/Bridge/AppCaptureStub.cpp)
endif()

function(diligence_configure_asio target)
    if(WIN32)
        # JUCE >= 8.0.11 embarque ses propres en-têtes ASIO (typedefs « long ») :
        # ASIO est activé sans SDK externe. ASIO_SDK_DIR n'est plus injecté dans
        # JUCE (il ne servirait qu'à un en-tête personnalisé, non utilisé ici).
        target_compile_definitions(${target} PRIVATE JUCE_ASIO=1)
        if(ASIO_SDK_DIR AND EXISTS "${ASIO_SDK_DIR}/common/iasiodrv.h")
            message(STATUS "ASIO activé (en-têtes JUCE embarqués ; ASIO_SDK_DIR fourni mais non injecté)")
        else()
            message(STATUS "ASIO activé (en-têtes JUCE embarqués)")
        endif()
    endif()
endfunction()

# ------------------------------------------------------------------------------
# Application
# ------------------------------------------------------------------------------
juce_add_gui_app(Diligence
    PRODUCT_NAME "Diligence"
    COMPANY_NAME "Diligence"
    BUNDLE_ID    "com.diligence.mixer"
    ICON_BIG     "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    VERSION      ${PROJECT_VERSION})

target_sources(Diligence PRIVATE
    ${DILIGENCE_CORE_SOURCES}
    Source/Main.cpp
    Source/Core/AppCore.cpp
    Source/Core/AppCoreSession.cpp
    Source/Core/AppCoreWindowsApps.cpp
    Source/Core/AppCoreVbMatrix.cpp
    Source/Core/AppCoreDevices.cpp
    Source/Core/Language.cpp
    Source/Dsp/PluginUnit.cpp
    Source/Bridge/ExternalDevice.cpp
    ${DILIGENCE_APPCAPTURE_SOURCE}
    Source/UI/Controls.cpp
    Source/UI/MixerView.cpp
    Source/UI/RoutingView.cpp
    Source/UI/FlowView.cpp
    Source/UI/AppsView.cpp
    Source/UI/SettingsView.cpp
    Source/UI/FxView.cpp
    Source/UI/Tray.cpp
    Source/UI/MainComponent.cpp)

target_compile_definitions(Diligence PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Diligence,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Diligence,JUCE_VERSION>"
    DILIGENCE_VERSION="${DILIGENCE_VERSION_LABEL}"
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_PLUGINHOST_VST3=1)

diligence_configure_asio(Diligence)

if(MSVC)
    target_compile_options(Diligence PRIVATE /utf-8)
endif()

# Traductions de l'interface (Resources/lang/*.txt, tenues à jour par tools/i18n/extract_strings.py)
file(GLOB DILIGENCE_LANG_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/*.txt")
juce_add_binary_data(DiligenceLang SOURCES ${DILIGENCE_LANG_FILES})

# Police officielle Seeworld / Diligence (Glacial Indifference, OFL)
juce_add_binary_data(DiligenceFonts
    NAMESPACE DiligenceFonts
    HEADER_NAME DiligenceFonts.h
    SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/glacial-indifference-400.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/glacial-indifference-700.ttf")

target_link_libraries(Diligence PRIVATE
    DiligenceLang
    DiligenceFonts
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_audio_devices
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_cryptography
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------------------
# Tests automatiques (DSP, matrice, MIDI, moteur) — sans interface audio
# ------------------------------------------------------------------------------
option(DILIGENCE_BUILD_TESTS "Compiler DiligenceTests" ON)

if(DILIGENCE_BUILD_TESTS)
    juce_add_console_app(DiligenceTests PRODUCT_NAME "DiligenceTests")
    target_sources(DiligenceTests PRIVATE ${DILIGENCE_CORE_SOURCES} Tests/DspTests.cpp)
    target_compile_definitions(DiligenceTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        DILIGENCE_PROFILES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/profiles"
        DILIGENCE_LANG_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang"
        DILIGENCE_VERSION="${DILIGENCE_VERSION_LABEL}")
    target_link_libraries(DiligenceTests PRIVATE
        juce::juce_audio_devices
        juce::juce_events
        juce::juce_cryptography
        PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    if(MSVC)
        target_compile_options(DiligenceTests PRIVATE /utf-8)
    endif()

    enable_testing()
    add_test(NAME DiligenceTests COMMAND DiligenceTests)
endif()

# ------------------------------------------------------------------------------
# Test de l'hébergement VST3 (optionnel) : un petit plugin de gain + un programme qui le charge.
#   cmake -DDILIGENCE_BUILD_PLUGIN_TEST=ON ...
#   DiligencePluginHostTest <dossier du DiligenceTestGain.vst3>
# ------------------------------------------------------------------------------
option(DILIGENCE_BUILD_PLUGIN_TEST "Compiler le test d'hébergement VST3" OFF)

if(DILIGENCE_BUILD_PLUGIN_TEST)
    juce_add_plugin(DiligenceTestGain
        PRODUCT_NAME "DiligenceTestGain"
        COMPANY_NAME "Diligence"
        PLUGIN_MANUFACTURER_CODE Dlgc
        PLUGIN_CODE Dtgn
        FORMATS VST3
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(DiligenceTestGain PRIVATE Tests/PluginHost/TestGainPlugin.cpp)
    target_compile_definitions(DiligenceTestGain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(DiligenceTestGain PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(DiligencePluginHostTest PRODUCT_NAME "DiligencePluginHostTest")
    target_sources(DiligencePluginHostTest PRIVATE Tests/PluginHost/PluginHostTest.cpp Source/Dsp/PluginUnit.cpp)
    target_compile_definitions(DiligencePluginHostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(DiligencePluginHostTest PRIVATE juce::juce_audio_processors juce::juce_gui_basics PUBLIC juce::juce_recommended_config_flags)
    if(MSVC)
        target_compile_options(DiligencePluginHostTest PRIVATE /utf-8)
    endif()
    add_dependencies(DiligencePluginHostTest DiligenceTestGain_VST3)
endif()
