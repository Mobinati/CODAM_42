cmake_minimum_required(VERSION 3.16)
project(TAP LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)

# Copy the game world next to the compiled executables.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/data")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/data/world.json"
    "${CMAKE_CURRENT_BINARY_DIR}/data/world.json"
    COPYONLY
)
#an executable named tap-server from two source files
# server owns the game state.
add_executable(tap-server src/server/main.cpp src/server/game_server.cpp)

#allows source files to include headers using paths relative to src.
target_include_directories(tap-server PRIVATE src)

#Links the server against Qt Core and Qt Network. 
#does not need Qt Widgets because it has no graphical interface
target_link_libraries(tap-server PRIVATE Qt6::Core Qt6::Network)


#lets create the terminal client. 
#It needs Qt Core and Network, but not Widgets.
add_executable(tap-cli src/cli/main.cpp)
target_include_directories(tap-cli PRIVATE src)
target_link_libraries(tap-cli PRIVATE Qt6::Core Qt6::Network)

add_executable(tap-gui src/gui/main.cpp src/gui/main_window.cpp)
target_include_directories(tap-gui PRIVATE src)
target_link_libraries(tap-gui PRIVATE Qt6::Core Qt6::Network Qt6::Widgets)
