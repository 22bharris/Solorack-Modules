# Shared CMake logic for building SoloRack SDK modules with Visual C++ (32 bit: -A Win32, 64 bit: -A x64).
#
# Settings copied from the SDK's TestModules.vcproj: static runtime (/MT), multi-byte character set, the
# preprocessor defines, Msimg32.lib, and VST_64BIT_PLATFORM=1 for 64 bit builds.
#
#   cmake -S SoloRack-Tonic -B build -G "Visual Studio 17 2022" -A Win32 -DSOLORACK_SDK=path/to/SoloRack-SDK
#   cmake --build build --config Release
#   cmake --install build --config Release --prefix dist
#
# The install step produces a folder named like SoloRack's data folders:  <Name>/  (32 bit)  or  <Name>.x64/  (64 bit)
# holding the .dll, the .ini and the Skin folder, ready to copy into SoloRack's Modules (Modules.x64) folder.

set(SOLORACK_SDK "" CACHE PATH "Checkout of https://github.com/ammar-mu/SoloRack-SDK")

if(NOT EXISTS "${SOLORACK_SDK}/vstgui/vstgui.cpp" OR NOT EXISTS "${SOLORACK_SDK}/source/Modules.cpp")
  message(FATAL_ERROR "SOLORACK_SDK must point at a SoloRack-SDK checkout (needs vstgui/vstgui.cpp and source/Modules.cpp). Got: '${SOLORACK_SDK}'")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(SOLORACK_SUFFIX ".x64")
else()
  set(SOLORACK_SUFFIX "")
endif()

# The SDK files every module is built from (the SDK's own Exports.cpp / ModulesMain.cpp are replaced by the module's copies).
set(SOLORACK_SDK_SOURCES
  "${SOLORACK_SDK}/source/Modules.cpp"
  "${SOLORACK_SDK}/source/ModuleWrapper.cpp"
  "${SOLORACK_SDK}/vstgui/vstgui.cpp"
  "${SOLORACK_SDK}/vstgui/vstcontrols.cpp")

# solorack_module(<Name> SOURCES <module .cpp files...> [LIBS <targets/libs...>])
function(solorack_module NAME)
  cmake_parse_arguments(M "" "" "SOURCES;LIBS" ${ARGN})
  add_library(${NAME} SHARED ${M_SOURCES} ${SOLORACK_SDK_SOURCES})
  set_target_properties(${NAME} PROPERTIES PREFIX "" OUTPUT_NAME "${NAME}${SOLORACK_SUFFIX}" CXX_STANDARD 14 CXX_STANDARD_REQUIRED OFF)
  target_include_directories(${NAME} PRIVATE
    "${SOLORACK_SDK}/vstgui" "${SOLORACK_SDK}/source" "${CMAKE_CURRENT_SOURCE_DIR}/source")
  target_compile_definitions(${NAME} PRIVATE
    _WINDOWS _USRDLL VSTXSYNTH_EXPORTS _CRT_SECURE_NO_DEPRECATE=1 IS_DLL_MODULES _MBCS)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(${NAME} PRIVATE VST_64BIT_PLATFORM=1)
  endif()
  if(MSVC)
    target_compile_options(${NAME} PRIVATE /MP /W3)
    target_link_libraries(${NAME} PRIVATE Msimg32 ${M_LIBS})
  else()
    target_link_libraries(${NAME} PRIVATE ${M_LIBS})
  endif()

  set(folder "${NAME}${SOLORACK_SUFFIX}")
  install(TARGETS ${NAME} RUNTIME DESTINATION "${folder}")
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/" DESTINATION "${folder}")
endfunction()

# solorack_static_lib(<Name> C|CXX <standard> SOURCES ... INCLUDES ...)
# For code that is not SDK code (the Teletype and Droid engines): built as a static library with its own language standard,
# so it never has to compile with the SDK's older C++ settings.
function(solorack_static_lib NAME LANG STANDARD)
  cmake_parse_arguments(L "" "" "SOURCES;INCLUDES" ${ARGN})
  add_library(${NAME} STATIC ${L_SOURCES})
  target_include_directories(${NAME} PUBLIC ${L_INCLUDES})
  if(LANG STREQUAL "C")
    set_target_properties(${NAME} PROPERTIES C_STANDARD ${STANDARD} C_STANDARD_REQUIRED OFF)
  else()
    set_target_properties(${NAME} PROPERTIES CXX_STANDARD ${STANDARD} CXX_STANDARD_REQUIRED ON)
  endif()
  target_compile_definitions(${NAME} PRIVATE _CRT_SECURE_NO_DEPRECATE=1 _CRT_NONSTDC_NO_DEPRECATE=1)
  if(MSVC)
    target_compile_options(${NAME} PRIVATE /MP /W3)
  endif()
endfunction()
