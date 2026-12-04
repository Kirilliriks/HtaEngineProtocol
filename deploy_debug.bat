@echo off
rem Builds input_di8.dll and engine-protocol.dll (Debug: ENGINE_PROTOCOL_DEBUG checks) and copies
rem them and the engine data into the test game folders (..\game and ..\game2) - the CMake
rem "deploy" target. Close the games first.
rem To build a mod together with EngineProtocol, use the mod's own build (its solution's deploy project) instead.
rem Usable from Rider as a "Shell Script" run configuration.
cd /d "%~dp0"
call "%~dp0cmake\find_tools.bat" || exit /b 1
rem configure (from scratch) if there is no build folder yet or it was made without vcpkg
findstr /c:"VCPKG_TARGET_TRIPLET" CMakeCache.txt >nul 2>nul || (
    %CMAKE_EXE% --preset visual-studio-win32 --fresh || exit /b 1
)
%CMAKE_EXE% --build . --config Debug --target deploy
