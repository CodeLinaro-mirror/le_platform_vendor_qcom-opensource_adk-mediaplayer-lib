cmake_minimum_required(VERSION 3.1)

# Load settings for PkgConfig
find_package(PkgConfig REQUIRED)
find_package(Threads)

# Check for the presence of GStreamer
pkg_check_modules(GST REQUIRED gstreamer-1.0)
pkg_check_modules(GSTAPP REQUIRED gstreamer-app-1.0)
pkg_check_modules(ADK_CONFIG REQUIRED adk-config)
pkg_check_modules(GST_BASE REQUIRED gstreamer-base-1.0)
pkg_check_modules(GST_AUD REQUIRED gstreamer-audio-1.0)

if (CONFIG_MEDIAPLAYER_DB)
    message("-- Detected MediaPlayer Lib Database (CONFIG_MEDIAPLAYER_DB=${CONFIG_MEDIAPLAYER_DB})")
else()
    message("-- CONFIG_MEDIAPLAYER_DB not found (setting default CONFIG_MEDIAPLAYER_DB)")
    set(CONFIG_MEDIAPLAYER_DB "${PROJECT_SOURCE_DIR}/data/adk.mediaplayer.db")
endif()
add_definitions(-DCONFIG_FILENAME="${CONFIG_MEDIAPLAYER_DB}")

set(COMMON_SOURCES mediaplayer-private.cpp mediaplayer.cpp mediaplayer-private-init-utils.cpp)
include_directories(${CMAKE_SOURCE_DIR}/include)

if("${BASEMACHINE}" MATCHES "qcs40x")
	message("-- Building adk-mediaplayer-lib for QCS40x (Vipertooth)")

	pkg_check_modules(SYSTEMD REQUIRED libsystemdq)
	set(DBUS_SOURCES mediaplayer-io-ctrl-sdbus.cpp)

	link_directories(${GST_LIBRARY_DIRS} ${SYSTEMD_LIBRARY_DIRS} ${ADK_CONFIG_LIBRARY_DIRS})

	add_library(adk-mediaplayer SHARED ${COMMON_SOURCES} ${DBUS_SOURCES})

	target_link_libraries(adk-mediaplayer Threads::Threads ${GST_LIBRARIES} ${GST_BASE_LIBRARIES} ${SYSTEMD_LIBRARIES} ${GSTAPP_LIBRARIES} ${ADK_CONFIG_LIBRARIES} ${GST_AUD_LIBRARIES})
	target_include_directories(adk-mediaplayer PUBLIC ${GST_INCLUDE_DIRS} ${GST_BASE_INCLUDE_DIR} ${SYSTEMD_INCLUDE_DIRS} ${GSTAPP_INCLUDE_DIRS} ${ADK_CONFIG_INCLUDE_DIRS} ${GST_AUD_INCLUDE_DIR})
	target_compile_options(adk-mediaplayer PUBLIC ${GST_CFLAGS_OTHER} ${GST_BASE_CFLAGS_OTHER} ${SYSTEMD_CFLAGS_OTHER} ${GSTAPP_CFLAGS_OTHER} ${GST_AUD_CFLAGS_OTHER})
elseif("${BASEMACHINE}" MATCHES "IPQx")
	message("-- Building adk-mediaplayer-lib for IPQx (Cypress)")

	# Check for the presence of modules needed for GDBUS
	pkg_check_modules(GLIB REQUIRED glib-2.0>=2.40)
	pkg_check_modules(GIO REQUIRED gio-2.0)

	set(DBUS_SOURCES mediaplayer-io-ctrl-gdbus.cpp)

	link_directories(${GST_LIBRARY_DIRS} ${GIO_LIBRARY_DIRS} ${GLIB_LIBRARY_DIRS} ${ADK_CONFIG_LIBRARY_DIRS})

	add_library(adk-mediaplayer SHARED ${COMMON_SOURCES} ${DBUS_SOURCES})

	target_link_libraries(adk-mediaplayer Threads::Threads ${GST_LIBRARIES} ${GSTAPP_LIBRARIES} ${GIO_LIBRARIES} ${GLIB_LIBRARIES} ${ADK_CONFIG_LIBRARIES})
	target_include_directories(adk-mediaplayer PUBLIC ${GST_INCLUDE_DIRS} ${GSTAPP_INCLUDE_DIRS} ${GIO_INCLUDE_DIRS} ${GLIB_INCLUDE_DIRS} ${ADK_CONFIG_INCLUDE_DIRS})
	target_compile_options(adk-mediaplayer PUBLIC ${GST_CFLAGS_OTHER} ${GSTAPP_CFLAGS_OTHER} ${GIO_CFLAGS_OTHER} ${GLIB_CFLAGS_OTHER})
else()
	message("-- Building adk-mediaplayer-lib")

	link_directories(${GST_LIBRARY_DIRS} ${ADK_CONFIG_LIBRARY_DIRS})

	add_library(adk-mediaplayer SHARED ${COMMON_SOURCES})

	target_link_libraries(adk-mediaplayer Threads::Threads ${GST_LIBRARIES} ${GSTAPP_LIBRARIES} ${ADK_CONFIG_LIBRARIES} ${GST_AUD_LIBRARIES})
	target_include_directories(adk-mediaplayer PUBLIC ${GST_INCLUDE_DIRS} ${GSTAPP_INCLUDE_DIRS} ${ADK_CONFIG_INCLUDE_DIRS} ${GST_AUD_INCLUDE_DIR})
	target_compile_options(adk-mediaplayer PUBLIC ${GST_CFLAGS_OTHER} ${GSTAPP_CFLAGS_OTHER}
	${GST_AUD_CFLAGS_OTHER})
endif()

install(TARGETS adk-mediaplayer LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
