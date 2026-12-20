cmake_minimum_required(VERSION 3.15)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
project(Teletype LANGUAGES C CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SoloRackModule.cmake")

# The Teletype engine (GPL-2.0, plain C) and the C facade, as a static library compiled as C11.
file(GLOB TT_ENGINE_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/src/*.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/src/ops/*.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/libavr32/src/*.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/libavr32/src/euclidean/*.c")
solorack_static_lib(tt_engine C 11
  SOURCES ${TT_ENGINE_SOURCES} source/tt_core.c
  INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/src/ops"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/libavr32/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/libavr32/src/euclidean")

solorack_module(Teletype
  SOURCES source/Teletype.cpp source/tt_ui.cpp source/tt_scenes.cpp source/Exports.cpp source/ModulesMain.cpp
  LIBS tt_engine)
