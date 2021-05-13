cmake_minimum_required(VERSION 3.1)

include(GNUInstallDirs)

# Set project information
project(
  adk-mediaplayer-lib
  LANGUAGES C CXX
  VERSION 0.1
)

# C++11 standards are used.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(WITH_MELOD_DOLBY_PP_PLUGINS "enable postproc bins" OFF)
if(WITH_MELOD_DOLBY_PP_PLUGINS)
    add_definitions(-DMELOD_DOLBY_PP_PLUGINS)
endif()

if(BASEMACHINE)
    message("-- Detected BASEMACHINE = ${BASEMACHINE}")
    add_definitions(-DBASEMACHINE_${BASEMACHINE})
else()
    message(FATAL_ERROR "Set BASEMACHINE type")
endif()
option(WITH_PP_CONFIG_ENABLED "enable pp topology" ON)
if(WITH_PP_CONFIG_ENABLED)
    add_definitions(-DPP_CONFIG_ENABLED)
endif()
option(WITH_DUALMONO_ENABLED "Dual/Mono" ON)
if(WITH_DUALMONO_ENABLED)
    add_definitions(-DDUALMONO_ENABLED)
endif()
set(DATA_DIR "" CACHE PATH "Location of Media Files")

# The expectation is that we don't set the DATA_DIR on local builds so tests
# can run locally. While doing a prefixed install, it should be set if the
# tests are expected to be installed and run.
if(DATA_DIR)
    message("-- Detected DATA (DATA_DIR=${DATA_DIR})")
else()
    message("-- DATA_DIR not found (setting default DATA_DIR)")
    set(DATA_DIR "${PROJECT_SOURCE_DIR}/data")
endif()

add_definitions(-DDATA_PATH="${DATA_DIR}")

add_compile_options(-Wall -Wextra)
add_compile_options(-g)

enable_testing()

# Targets
add_subdirectory("src")
add_subdirectory("test")
add_subdirectory("include")
add_subdirectory("data")
add_subdirectory("cli")

configure_file(
  adk-mediaplayer.pc.in
  adk-mediaplayer.pc
  @ONLY
)

install(
  FILES ${CMAKE_CURRENT_BINARY_DIR}/adk-mediaplayer.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)
