# Pilote ASIO virtuel « Diligence ASIO » (64 bits, COM InprocServer32).
# Apparaît dans Ableton Live, Reaper, FL Studio… sous « Audio Device : Diligence ASIO ».
cmake_minimum_required(VERSION 3.22)
project(diligence-asio LANGUAGES CXX)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(diligence-asio SHARED diligence-asio.cpp diligence-asio.def)
target_compile_features(diligence-asio PRIVATE cxx_std_17)
set_target_properties(diligence-asio PROPERTIES PREFIX "")
if (WIN32)
    target_link_libraries(diligence-asio PRIVATE winmm advapi32 ole32 user32)
endif()
if (MSVC)
    target_compile_options(diligence-asio PRIVATE /utf-8 /W3)
endif()
