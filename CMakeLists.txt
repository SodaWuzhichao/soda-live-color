cmake_minimum_required(VERSION 3.24)
project(SodaLiveColor VERSION 0.3.2 LANGUAGES C CXX)

option(SODA_BUILD_OBS_PLUGIN "Build the OBS plugin for Windows x64" ${WIN32})
option(SODA_BUILD_UI_TESTS "Build the panel tests using Qt Test" ON)
set(SODA_OBS_SOURCE "" CACHE PATH "OBS source tree for builds using explicit import libraries")
set(SODA_OBS_LIBRARY "" CACHE FILEPATH "Windows x64 obs.lib")
set(SODA_OBS_FRONTEND_LIBRARY "" CACHE FILEPATH "Windows x64 obs-frontend-api.lib")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus)
endif()

include(CTest)
find_package(Threads REQUIRED)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

add_library(soda_color_core STATIC
  third_party/veyra/src/ColorGradeTables.cpp
  third_party/veyra/src/ColorLut.cpp
  src/core/Parameters.cpp
  src/core/ColorDocument.cpp
  src/core/ReferenceRenderer.cpp)
target_include_directories(soda_color_core PUBLIC src third_party/veyra/include)
target_link_libraries(soda_color_core PUBLIC Threads::Threads)

add_library(soda_color_panel STATIC
  src/core/LutFile.cpp
  src/ui/ColorController.cpp
  src/ui/Controls.cpp
  src/ui/ColorPanel.cpp)
target_link_libraries(soda_color_panel PUBLIC soda_color_core Qt6::Widgets)

if(SODA_BUILD_OBS_PLUGIN)
  if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The OBS plugin targets Windows x64.")
  endif()

  # OBS persists this module name in its plugin configuration directory.
  add_library(seif-color MODULE src/obs/ColorOnlyPlugin.cpp src/obs/ColorFilter.cpp)
  set_target_properties(seif-color PROPERTIES PREFIX "")
  target_link_libraries(seif-color PRIVATE soda_color_panel)

  if(SODA_OBS_SOURCE OR SODA_OBS_LIBRARY OR SODA_OBS_FRONTEND_LIBRARY)
    if(NOT EXISTS "${SODA_OBS_SOURCE}/libobs/obs-module.h" OR
       NOT EXISTS "${SODA_OBS_LIBRARY}" OR NOT EXISTS "${SODA_OBS_FRONTEND_LIBRARY}")
      message(FATAL_ERROR "Provide the OBS source tree and both x64 OBS import libraries.")
    endif()
    set(obs_frontend_headers "${SODA_OBS_SOURCE}/frontend/api")
    if(NOT EXISTS "${obs_frontend_headers}/obs-frontend-api.h")
      set(obs_frontend_headers "${SODA_OBS_SOURCE}/UI/obs-frontend-api")
    endif()
    if(NOT EXISTS "${obs_frontend_headers}/obs-frontend-api.h")
      message(FATAL_ERROR "The OBS source tree does not contain obs-frontend-api.h.")
    endif()
    set(obs_generated_headers "${CMAKE_CURRENT_BINARY_DIR}/obs-headers")
    file(MAKE_DIRECTORY "${obs_generated_headers}")
    file(WRITE "${obs_generated_headers}/obsconfig.h"
      "#pragma once\n#define OBS_RELEASE_CANDIDATE 0\n#define OBS_BETA 0\n")
    target_include_directories(seif-color PRIVATE
      "${SODA_OBS_SOURCE}/libobs" "${obs_frontend_headers}" "${obs_generated_headers}")
    target_link_libraries(seif-color PRIVATE "${SODA_OBS_LIBRARY}" "${SODA_OBS_FRONTEND_LIBRARY}")
  else()
    find_package(libobs CONFIG REQUIRED)
    find_package(obs-frontend-api CONFIG REQUIRED)
    target_link_libraries(seif-color PRIVATE OBS::libobs OBS::obs-frontend-api)
  endif()
endif()

if(BUILD_TESTING)
  add_executable(soda_core_tests tests/CoreTests.cpp)
  target_link_libraries(soda_core_tests PRIVATE soda_color_core)
  add_test(NAME core-behavior COMMAND soda_core_tests)

  add_executable(soda_reference_tests tests/ReferenceTableTests.cpp)
  target_link_libraries(soda_reference_tests PRIVATE soda_color_core)
  add_test(NAME reference-tables COMMAND soda_reference_tests)

  if(SODA_BUILD_UI_TESTS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(soda_ui_tests tests/UiTests.cpp)
    target_link_libraries(soda_ui_tests PRIVATE soda_color_panel Qt6::Test)
    add_test(NAME panel-interactions COMMAND soda_ui_tests -platform offscreen)
  endif()
endif()
