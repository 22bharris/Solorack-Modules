cmake_minimum_required(VERSION 3.15)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
project(Tonic LANGUAGES CXX)
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/SoloRackModule.cmake")

solorack_module(Tonic SOURCES
  source/Tonic.cpp source/Exports.cpp source/ModulesMain.cpp)
