cmake_minimum_required(VERSION 3.1)

set(SOURCES mediaplayer-private.cpp mediaplayer.cpp mediaplayer-mpris.cpp)

# Load settings for PkgConfig
find_package(PkgConfig REQUIRED)
find_package(Threads)

# Check for the presence of GStreamer
pkg_check_modules(GST REQUIRED gstreamer-1.0)
pkg_check_modules(SYSTEMD REQUIRED libsystemd)
pkg_check_modules(GSTAPP REQUIRED gstreamer-app-1.0)
pkg_check_modules(ADK_CONFIG REQUIRED adk-config)

include_directories(${CMAKE_SOURCE_DIR}/include)

link_directories(${GST_LIBRARY_DIRS} ${SYSTEMD_LIBRARY_DIRS} ${ADK_CONFIG_LIBRARY_DIRS})

add_library(adk-mediaplayer SHARED ${SOURCES})

if (CONFIG_MEDIAPLAYER_DB)
    message("-- Detected MediaPlayer Lib Database (CONFIG_MEDIAPLAYER_DB=${CONFIG_MEDIAPLAYER_DB})")
else()
    message("-- CONFIG_MEDIAPLAYER_DB not found (setting default CONFIG_MEDIAPLAYER_DB)")
    set(CONFIG_MEDIAPLAYER_DB "${PROJECT_SOURCE_DIR}/data/adk.mediaplayer.db")
endif()
add_definitions(-DCONFIG_FILENAME="${CONFIG_MEDIAPLAYER_DB}")

target_link_libraries(adk-mediaplayer Threads::Threads ${GST_LIBRARIES} ${SYSTEMD_LIBRARIES} ${GSTAPP_LIBRARIES} ${ADK_CONFIG_LIBRARIES})
target_include_directories(adk-mediaplayer PUBLIC ${GST_INCLUDE_DIRS} ${SYSTEMD_INCLUDE_DIRS} ${GSTAPP_INCLUDE_DIRS} ${ADK_CONFIG_INCLUDE_DIRS})
target_compile_options(adk-mediaplayer PUBLIC ${GST_CFLAGS_OTHER} ${SYSTEMD_CFLAGS_OTHER} ${GSTAPP_CFLAGS_OTHER})

install(TARGETS adk-mediaplayer LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
