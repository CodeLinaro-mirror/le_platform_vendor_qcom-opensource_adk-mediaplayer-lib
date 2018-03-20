cmake_minimum_required(VERSION 3.1)

add_executable(
  mediaplayer-cli
  mediaplayer-cli.cpp
)

target_link_libraries(mediaplayer-cli adk-mediaplayer)
target_include_directories(mediaplayer-cli PUBLIC ${PROJECT_SOURCE_DIR}/include)

install (TARGETS mediaplayer-cli DESTINATION ${CMAKE_INSTALL_BINDIR})
