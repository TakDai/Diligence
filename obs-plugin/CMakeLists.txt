# Plugin OBS « Diligence » : une source audio par bus de Diligence.
# Construit par installer\build.ps1 :
#   cmake -S obs-plugin -B <build> -DLIBOBS_INCLUDE_DIR=<sources OBS>/libobs -DLIBOBS_LIB=<obs.lib généré depuis obs.dll>
cmake_minimum_required(VERSION 3.22)
project(diligence-obs LANGUAGES CXX)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(LIBOBS_INCLUDE_DIR "" CACHE PATH "Dossier libobs des sources d'OBS Studio")
set(LIBOBS_LIB "" CACHE FILEPATH "Bibliothèque d'import obs.lib (ou libobs.so)")

add_library(diligence-obs MODULE diligence-obs.cpp)
target_compile_features(diligence-obs PRIVATE cxx_std_17)
target_include_directories(diligence-obs PRIVATE "${LIBOBS_INCLUDE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/compat")
target_link_libraries(diligence-obs PRIVATE "${LIBOBS_LIB}")
set_target_properties(diligence-obs PROPERTIES PREFIX "")
if (MSVC)
    target_compile_options(diligence-obs PRIVATE /utf-8 /W3)
endif()
