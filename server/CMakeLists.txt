# tympanicz-sync: the optional self-hosted account and sync server. Separate from the app so
# the app never needs Qt HttpServer. Build: cmake -S server -B build-server
cmake_minimum_required(VERSION 3.21)
project(tympanicz-sync VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Sql HttpServer)
qt_standard_project_setup()

add_library(sync_core STATIC src/Store.h src/Store.cpp src/Auth.h src/Auth.cpp src/Api.h src/Api.cpp src/Relay.h src/Relay.cpp)
target_include_directories(sync_core PUBLIC src)
target_link_libraries(sync_core PUBLIC Qt6::Core Qt6::Network Qt6::Sql Qt6::HttpServer)

qt_add_executable(tympanicz-sync src/main.cpp)
target_link_libraries(tympanicz-sync PRIVATE sync_core)
install(TARGETS tympanicz-sync RUNTIME DESTINATION bin)

option(TYMPANICZ_SYNC_TESTS "Build server tests" OFF)
if(TYMPANICZ_SYNC_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(test_sync tests/test_sync.cpp)
    target_link_libraries(test_sync PRIVATE sync_core Qt6::Test)
    add_test(NAME test_sync COMMAND test_sync)
endif()
