cmake_minimum_required(VERSION 3.15)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
project(Droid LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SoloRackModule.cmake")

# The DROID engine (voidbot, GPL-3.0, C++17) and the facade, as a static library compiled as C++17.
# The SoloRack SDK files stay on the compiler's default standard.
file(GLOB DROID_ENGINE_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/src/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/circuits/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/gen/*.cpp")
solorack_static_lib(droid_engine CXX 17
  SOURCES ${DROID_ENGINE_SOURCES} source/dr_system.cpp
  INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/gen"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine")

solorack_module(Droid
  SOURCES source/DroidModules.cpp source/Exports.cpp source/ModulesMain.cpp
  LIBS droid_engine comdlg32)
