cmake_minimum_required(VERSION 3.1)

if("${DATA_DIR}" MATCHES "^${PROJECT_SOURCE_DIR}/data")
    message("-- DATA_DIR not specified, not installing media")
else()
    install (FILES audio.ogg audio.m4a image.png DESTINATION ${DATA_DIR})
endif()
