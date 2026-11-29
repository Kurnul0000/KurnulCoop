cmake_minimum_required(VERSION 3.16)
project(KurnulCoop C CXX)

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

if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # 32-bit MSVC can use the real plugin-sdk headers, same as the xmake build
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
if(WIN32)
    target_compile_definitions(server PRIVATE _CRT_SECURE_NO_WARNINGS WIN32 _CONSOLE)
    target_link_libraries(server PRIVATE ws2_32)
    if(MINGW)
        target_link_options(server PRIVATE -static)
    endif()
endif()

set_target_properties(server PROPERTIES OUTPUT_NAME "kurnulcoop-server")

# ---------------------------------------------------------------------------------------------
# Game-side parts: only for 32-bit Windows (native MSVC, or llvm-mingw cross builds from Linux)
# ---------------------------------------------------------------------------------------------
if(MINGW AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_link_options(-s)
endif()

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(SDK ${CMAKE_SOURCE_DIR}/third_party/plugin-sdk)
    set(SDK_INCLUDES
        ${SDK}/shared ${SDK}/shared/game ${SDK}/shared/dxsdk
        ${SDK}/plugin_sa ${SDK}/plugin_sa/game_sa ${SDK}/plugin_sa/game_sa/rw)
    set(SDK_DEFINES GTASA PLUGIN_SGV_10US RW)

    if(NOT MSVC)
        # MSVC-isms used across the game code
        set(GAME_CXX_FLAGS -fms-extensions -fasm-blocks -Wno-everything -ferror-limit=0)
    endif()

    file(GLOB_RECURSE SDK_SOURCES ${SDK}/plugin_sa/*.cpp ${SDK}/shared/*.cpp)
    if(NOT MSVC)
        # unused by the mod and lean on MSVC-only <codecvt> behaviour
        list(FILTER SDK_SOURCES EXCLUDE REGEX "shared/(TextLoader|SpriteLoader)\\.cpp$")
    endif()
    add_library(plugin_sa STATIC ${SDK_SOURCES})
    target_include_directories(plugin_sa PUBLIC ${SDK_INCLUDES})
    target_compile_definitions(plugin_sa PUBLIC ${SDK_DEFINES})
    target_compile_options(plugin_sa PRIVATE ${GAME_CXX_FLAGS})

    file(GLOB DISCORD_SOURCES ${CMAKE_SOURCE_DIR}/third_party/DiscordRPC/SDK/src/*.cpp)
    add_library(discordrpc STATIC ${DISCORD_SOURCES})
    target_include_directories(discordrpc PUBLIC ${CMAKE_SOURCE_DIR}/third_party/DiscordRPC/SDK/include)
    target_compile_options(discordrpc PRIVATE ${GAME_CXX_FLAGS})

    file(GLOB CLIENT_SOURCES
        ${CMAKE_SOURCE_DIR}/client/src/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/Commands/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/Commands/Commands/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/game_sa/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/Hooks/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/PacketHandlers/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/Debug/*.cpp
        ${CMAKE_SOURCE_DIR}/client/src/UI/*.cpp)
    file(GLOB_RECURSE IMGUI_SOURCES ${CMAKE_SOURCE_DIR}/third_party/imgui/*.cpp)
    add_library(client SHARED ${CLIENT_SOURCES} ${IMGUI_SOURCES} ${CMAKE_SOURCE_DIR}/client/version.rc)
    set_target_properties(client PROPERTIES OUTPUT_NAME "KurnulCoopSA" PREFIX "")
    target_include_directories(client PRIVATE
        ${CMAKE_SOURCE_DIR}/client/src ${CMAKE_SOURCE_DIR}/client
        ${CMAKE_SOURCE_DIR}/shared ${CMAKE_SOURCE_DIR}/third_party
        ${CMAKE_SOURCE_DIR}/third_party/imgui)
    target_compile_definitions(client PRIVATE COOP_CLIENT NOMINMAX _CRT_SECURE_NO_WARNINGS
        _CRT_NON_CONFORMING_SWPRINTFS _USE_MATH_DEFINES _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_definitions(client PRIVATE DEBUG)
    endif()
    target_compile_options(client PRIVATE ${GAME_CXX_FLAGS})
    target_precompile_headers(client PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/client/src/stdafx.h>")
    target_link_libraries(client PRIVATE plugin_sa coop_enet discordrpc
        bcrypt kernel32 user32 ws2_32 winmm advapi32 winhttp version d3d9 d3dx9 dbghelp shlwapi dwmapi imm32)
    if(MINGW)
        # the map file turns crash-log addresses (rva) back into function names
        target_link_options(client PRIVATE -static -Wl,--enable-stdcall-fixup -Wl,-Map=${CMAKE_BINARY_DIR}/KurnulCoopSA.map)
    endif()

    add_library(proxy SHARED ${CMAKE_SOURCE_DIR}/proxy/src/dllmain.cpp ${CMAKE_SOURCE_DIR}/proxy/version.rc)
    set_target_properties(proxy PROPERTIES OUTPUT_NAME "eax" PREFIX "")
    target_compile_definitions(proxy PRIVATE PROXY_EXPORTS _WINDOWS _USRDLL)
    target_include_directories(proxy PRIVATE ${CMAKE_SOURCE_DIR}/proxy/src ${CMAKE_SOURCE_DIR}/proxy)
    if(MINGW)
        # MSVC uses #pragma comment(linker, "/export:...") forwards; mingw takes them from a .def file
        target_sources(proxy PRIVATE ${CMAKE_SOURCE_DIR}/proxy/eax.def)
        target_link_options(proxy PRIVATE -static)
    endif()

    file(GLOB LAUNCHER_SOURCES ${CMAKE_SOURCE_DIR}/launcher/src/*.cpp)
    add_executable(launcher WIN32 ${LAUNCHER_SOURCES} ${CMAKE_SOURCE_DIR}/launcher/version.rc)
    set_target_properties(launcher PROPERTIES OUTPUT_NAME "KurnulCoop")
    target_include_directories(launcher PRIVATE ${CMAKE_SOURCE_DIR}/launcher/src ${CMAKE_SOURCE_DIR}/launcher)
    target_compile_definitions(launcher PRIVATE _WINDOWS)
    target_link_libraries(launcher PRIVATE comctl32 shell32 advapi32 user32 ole32 bcrypt opengl32 gdi32)
    if(MINGW)
        target_compile_definitions(launcher PRIVATE COOP_EMBED_MANIFEST)
        target_link_options(launcher PRIVATE -static)
    endif()
endif()

# headless join test (Windows / Wine): tools/tunnel-test
if(WIN32)
    add_executable(tunnel-test
        ${CMAKE_SOURCE_DIR}/tools/tunnel-test/main.cpp
        ${CMAKE_SOURCE_DIR}/client/src/CTunnelClient.cpp)
    target_include_directories(tunnel-test PRIVATE
        ${CMAKE_SOURCE_DIR}/shared ${CMAKE_SOURCE_DIR}/third_party ${CMAKE_SOURCE_DIR}/server/compat)
    target_compile_definitions(tunnel-test PRIVATE COOP_CLIENT NOMINMAX _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(tunnel-test PRIVATE coop_enet winhttp ws2_32 winmm)
    if(MINGW)
        target_link_options(tunnel-test PRIVATE -static)
    endif()
endif()

# native check that every character the launcher lists parses from a game folder:
#   model-test "/path/to/GTA San Andreas"
if(NOT WIN32)
    add_executable(model-test ${CMAKE_SOURCE_DIR}/tools/model-test/main.cpp)
endif()
