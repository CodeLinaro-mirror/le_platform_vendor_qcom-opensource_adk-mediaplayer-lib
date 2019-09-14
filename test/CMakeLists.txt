cmake_minimum_required(VERSION 3.1)

include_directories(${CMAKE_SOURCE_DIR}/include)
set(COMMON_SOURCES mediaplayer-test.cpp)

if("${BASEMACHINE}" MATCHES "qcs40x")
	set(DBUS_SOURCES mediaplayer-test-sdbus.cpp)
	link_directories(${GST_LIBRARY_DIRS} ${SYSTEMD_LIBRARY_DIRS})

	add_executable(mediaplayer-test ${COMMON_SOURCES} ${DBUS_SOURCES})
elseif("${BASEMACHINE}" MATCHES "IPQx")
	set(DBUS_SOURCES mediaplayer-test-gdbus.cpp)
	link_directories(${GST_LIBRARY_DIRS} ${GIO_LIBRARY_DIRS} ${GLIB_LIBRARY_DIRS})

	add_executable(mediaplayer-test ${COMMON_SOURCES} ${DBUS_SOURCES})
else()
	link_directories(${GST_LIBRARY_DIRS})

	add_executable(mediaplayer-test ${COMMON_SOURCES})
endif()

add_test(NAME mediaplayer-test COMMAND mediaplayer-test)

target_link_libraries(mediaplayer-test gtest_main gtest adk-mediaplayer)

install (TARGETS mediaplayer-test DESTINATION ${CMAKE_INSTALL_BINDIR})
