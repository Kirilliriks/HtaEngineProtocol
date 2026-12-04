@echo off
rem Generates the Visual Studio solution EngineProtocol.sln in this folder (32-bit): EngineProtocol
rem alone. A mod's own generate_solution.bat makes one solution with the mod and EngineProtocol.
rem Open the .sln in Rider or Visual Studio. Run again after adding source files.
rem The first run also lets vcpkg install the libraries from vcpkg.json (pugixml, toml++, imgui).
cd /d "%~dp0"
call "%~dp0cmake\find_tools.bat" || (pause & exit /b 1)
rem --fresh: configure from scratch, so the vcpkg toolchain is always used
%CMAKE_EXE% --preset visual-studio-win32 --fresh
if errorlevel 1 (
    pause
    exit /b 1
)
echo.
echo Open EngineProtocol.sln in Rider. Compiled DLLs go to .cmake\bin.
pause
