# EngineProtocol - top-level CMake project.
#
# Builds the 32-bit Windows DLLs and libraries in src/native (see src/native/CMakeLists.txt):
#   input_di8.dll              the loader that takes the place of the game's input plugin
#   engine-protocol.dll         patches the engine, raises events, loads the extensions
#   engine-protocol-sdk        static library every extension links (engine-protocol-sdk-imgui:
#                              the optional ImGui tool)
#
# Two ways to use it:
#   - on its own: generate_solution.bat (EngineProtocol.sln in this folder), deploy_debug.bat
#   - inside a mod's repository as the git submodule "engine-protocol": the mod's CMakeLists.txt
#     calls add_subdirectory(engine-protocol) and builds its extension with
#     engine_protocol_add_extension(...) (cmake/EngineProtocolExtension.cmake), so one solution
#     shows EngineProtocol and the mod (see multiplayer-extension).
#
# The "deploy" target builds everything and copies it into the test game folders
# (ENGINE_PROTOCOL_DEPLOY_DIRECTORIES). ENGINE_PROTOCOL_DEPLOY_ON_BUILD=ON makes every build copy too.

cmake_minimum_required(VERSION 3.24)

project(EngineProtocol
    VERSION 1.47.0
    DESCRIPTION "Engine events and extension loader for Ex Machina / Hard Truck Apocalypse"
    LANGUAGES CXX)

if(NOT MSVC)
    message(FATAL_ERROR "EngineProtocol is a set of Windows DLLs built with Visual Studio 2022's compiler (MSVC).")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "hta.exe is a 32-bit program, so the DLLs must be 32-bit, but the compiler found is "
        "64-bit (${CMAKE_CXX_COMPILER}).\n"
        "Rider/CLion: set the Visual Studio toolchain architecture to x86, then reset the CMake "
        "cache (CMake tool window > Reset Cache and Reload Project) or delete the build folder - "
        "CMake keeps the first compiler it found.\n"
        "Visual Studio: use the visual-studio-win32 preset (-A Win32).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Link the C/C++ runtime statically so the DLLs need nothing next to hta.exe.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Solution folders in Rider / Visual Studio.
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Where the compiled DLLs go. For a Visual Studio solution generated into the top project's
# folder this is .cmake there; other presets build inside their own .cmake/<preset> folder.
# A cache entry, so a mod's extension (engine_protocol_add_extension) uses the same folder.
if(CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(ENGINE_PROTOCOL_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/.cmake" CACHE INTERNAL "Folder of the compiled DLLs")
else()
    set(ENGINE_PROTOCOL_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}" CACHE INTERNAL "Folder of the compiled DLLs")
endif()

option(ENGINE_PROTOCOL_DEPLOY_ON_BUILD "Also copy the DLLs into ENGINE_PROTOCOL_DEPLOY_DIRECTORIES after every normal build" OFF)

# Relative to the top project, so the default fits both: <folder>\engine-protocol and
# <folder>\<mod> (with engine-protocol inside) both deploy into <folder>\game and <folder>\game2.
set(ENGINE_PROTOCOL_DEPLOY_DIRECTORIES
    "${CMAKE_SOURCE_DIR}/../game;${CMAKE_SOURCE_DIR}/../game2"
    CACHE STRING "Game folders the deploy target copies the DLLs into (semicolon separated)")

include("${CMAKE_CURRENT_LIST_DIR}/cmake/EngineProtocolExtension.cmake")

add_subdirectory(src/native)
