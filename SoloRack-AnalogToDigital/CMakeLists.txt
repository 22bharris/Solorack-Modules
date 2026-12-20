cmake_minimum_required(VERSION 3.15)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
project(AnalogToDigital LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SoloRackModule.cmake")

solorack_module(AnalogToDigital SOURCES
  source/AnalogToDigital.cpp source/Exports.cpp source/ModulesMain.cpp)
