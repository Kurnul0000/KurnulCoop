cmake_minimum_required(VERSION 3.16)
project(CoopAndreasServer C CXX)

# Native build of the dedicated server (Linux / BSD / Windows).
# The game client DLLs are built with the llvm-mingw toolchain, see linux/build-client.sh.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

file(GLOB ENET_SOURCES ${CMAKE_SOURCE_DIR}/third_party/enet/*.c)
add_library(coop_enet STATIC ${ENET_SOURCES})
target_include_directories(coop_enet PRIVATE ${CMAKE_SOURCE_DIR}/third_party/enet)
target_include_directories(coop_enet PUBLIC ${CMAKE_SOURCE_DIR}/third_party)
if(WIN32)
    target_link_libraries(coop_enet PUBLIC ws2_32 winmm)
endif()

file(GLOB_RECURSE SERVER_SOURCES ${CMAKE_SOURCE_DIR}/server/src/*.cpp)
add_executable(server
    ${SERVER_SOURCES}
    ${CMAKE_SOURCE_DIR}/third_party/INIReader/cpp/INIReader.cpp
    ${CMAKE_SOURCE_DIR}/third_party/INIReader/ini.c
)

target_include_directories(server PRIVATE
    ${CMAKE_SOURCE_DIR}/server/src
    ${CMAKE_SOURCE_DIR}/shared
    ${CMAKE_SOURCE_DIR}/third_party
)

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # 32-bit Windows can use the real plugin-sdk headers, same as the xmake build
    target_include_directories(server PRIVATE
        ${CMAKE_SOURCE_DIR}/third_party/plugin-sdk/shared
        ${CMAKE_SOURCE_DIR}/third_party/plugin-sdk/shared/game
        ${CMAKE_SOURCE_DIR}/third_party/plugin-sdk/plugin_sa
        ${CMAKE_SOURCE_DIR}/third_party/plugin-sdk/plugin_sa/game_sa
    )
else()
    # everywhere else use the small portable stand-ins (enums + plain data)
    target_include_directories(server PRIVATE ${CMAKE_SOURCE_DIR}/server/compat)
endif()

target_compile_definitions(server PRIVATE COOP_SERVER NOMINMAX GTASA)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(server PRIVATE _DEBUG)
endif()

target_precompile_headers(server PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/server/src/stdafx.h>")
target_link_libraries(server PRIVATE coop_enet Threads::Threads)

set_target_properties(server PROPERTIES OUTPUT_NAME "coopandreas-server")
