# The made-up game on Windows (tools/build.py runs this; on Linux it calls MinGW itself).
cmake_minimum_required(VERSION 3.21)
project(fakegame CXX)
set(MODDEV "${CMAKE_SOURCE_DIR}/../..")
add_library(fakegame SHARED fakegame.cpp)
add_executable(play play.cpp)
foreach(t fakegame play)
  set_target_properties(${t} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin$<0:>"
    MSVC_RUNTIME_LIBRARY "MultiThreaded" CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
  target_compile_definitions(${t} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
  target_compile_options(${t} PRIVATE /utf-8 /bigobj)
  target_include_directories(${t} PRIVATE "${CMAKE_BINARY_DIR}" "${VICEHOOK_SDK}" "${KEROSENE_ADDON}")
endforeach()
set_target_properties(fakegame PROPERTIES OUTPUT_NAME ViceHook)
