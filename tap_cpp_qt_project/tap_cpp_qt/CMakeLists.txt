cmake_minimum_required(VERSION 3.16)
project(TAP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)

# Copy game data and room images beside the executables.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/data")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/data/world.json"
    "${CMAKE_CURRENT_BINARY_DIR}/data/world.json"
    COPYONLY
)

file(COPY
    "${CMAKE_CURRENT_SOURCE_DIR}/images"
    DESTINATION "${CMAKE_CURRENT_BINARY_DIR}"
)

# TCP game server.
add_executable(tap-server
    src/server/main.cpp
    src/server/game_server.cpp
)
target_include_directories(tap-server PRIVATE src)
target_link_libraries(tap-server PRIVATE Qt6::Core Qt6::Network)

# Terminal client.
add_executable(tap-cli
    src/cli/main.cpp
)
target_include_directories(tap-cli PRIVATE src)
target_link_libraries(tap-cli PRIVATE Qt6::Core Qt6::Network)

# Graphical client.
add_executable(tap-gui
    src/gui/main.cpp
    src/gui/main_window.cpp
)
target_include_directories(tap-gui PRIVATE src)
target_link_libraries(tap-gui PRIVATE Qt6::Core Qt6::Network Qt6::Widgets)
