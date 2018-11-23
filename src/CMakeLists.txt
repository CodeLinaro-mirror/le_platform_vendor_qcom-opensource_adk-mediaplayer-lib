cmake_minimum_required(VERSION 3.1)

set(SOURCES mediaplayer-private.cpp mediaplayer.cpp mediaplayer-mpris.cpp)

# Load settings for PkgConfig
find_package(PkgConfig REQUIRED)
find_package(Threads)

# Check for the presence of GStreamer
pkg_check_modules(GST REQUIRED gstreamer-1.0)
pkg_check_modules(SYSTEMD REQUIRED libsystemd)
pkg_check_modules(GSTAPP REQUIRED gstreamer-app-1.0)

include_directories(${CMAKE_SOURCE_DIR}/include)

link_directories(${GST_LIBRARY_DIRS} ${SYSTEMD_LIBRARY_DIRS})

add_library(adk-mediaplayer SHARED ${SOURCES})

target_link_libraries(adk-mediaplayer Threads::Threads ${GST_LIBRARIES} ${SYSTEMD_LIBRARIES} ${GSTAPP_LIBRARIES})
target_include_directories(adk-mediaplayer PUBLIC ${GST_INCLUDE_DIRS} ${SYSTEMD_INCLUDE_DIRS} ${GSTAPP_INCLUDE_DIRS})
target_compile_options(adk-mediaplayer PUBLIC ${GST_CFLAGS_OTHER} ${SYSTEMD_CFLAGS_OTHER} ${GSTAPP_CFLAGS_OTHER})

install (TARGETS adk-mediaplayer LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
