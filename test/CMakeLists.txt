cmake_minimum_required(VERSION 3.1)

set(SOURCES mediaplayer-test.cpp)

set(GTEST_DIR "" CACHE PATH "Location of GTest")
if (GTEST_DIR)
    if (NOT EXISTS ${GTEST_DIR}/googlemock/CMakeLists.txt)
        message(FATAL_ERROR "GTEST_DIR doesn't point to a googletest project")
    endif()
    message("-- Detected GTest (GTEST_DIR=${GTEST_DIR})")
else()
    message("-- Unit tests disabled - GTest not found (set GTEST_DIR)")
    return()
endif()

add_subdirectory(${GTEST_DIR} ${CMAKE_BINARY_DIR}/googletest EXCLUDE_FROM_ALL)
include_directories(${CMAKE_SOURCE_DIR}/include)

link_directories(${GST_LIBRARY_DIRS} ${SYSTEMD_LIBRARY_DIRS})

add_executable(mediaplayer-test ${SOURCES})
add_test(NAME mediaplayer-test COMMAND mediaplayer-test)

target_link_libraries(mediaplayer-test gtest_main adk-mediaplayer)

install (TARGETS mediaplayer-test DESTINATION ${CMAKE_INSTALL_BINDIR})
