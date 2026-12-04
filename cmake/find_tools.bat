@echo off
rem Called by generate_solution.bat and deploy.bat. Sets CMAKE_EXE and VCPKG_ROOT:
rem   cmake  - on PATH, or the one in Visual Studio ("C++ CMake tools for Windows")
rem   vcpkg  - VCPKG_ROOT if already set, or the one in Visual Studio ("vcpkg package manager"
rem            component), or C:\vcpkg. The libraries (vcpkg.json) are installed on first configure.
rem Visual Studio 2022 (17.x, the presets' generator), Build Tools alone too (-products *).
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -version [17.0^,18.0^) -property installationPath 2^>nul`) do set VS_PATH=%%I

set CMAKE_EXE=cmake
where cmake >nul 2>nul && goto cmake_found
set CMAKE_EXE=
if exist "%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set CMAKE_EXE="%VS_PATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined CMAKE_EXE (
    echo CMake not found. Install it or the "C++ CMake tools for Windows" component of Visual Studio.
    exit /b 1
)
:cmake_found

if defined VCPKG_ROOT if exist "%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" goto vcpkg_found
set VCPKG_ROOT=
if exist "%VS_PATH%\VC\vcpkg\scripts\buildsystems\vcpkg.cmake" set VCPKG_ROOT=%VS_PATH%\VC\vcpkg
if not defined VCPKG_ROOT if exist "C:\vcpkg\scripts\buildsystems\vcpkg.cmake" set VCPKG_ROOT=C:\vcpkg
if not defined VCPKG_ROOT (
    echo vcpkg not found. Install the "vcpkg package manager" component of Visual Studio, or:
    echo     git clone https://github.com/microsoft/vcpkg C:\vcpkg
    echo     C:\vcpkg\bootstrap-vcpkg.bat
    echo and set VCPKG_ROOT to its folder.
    exit /b 1
)
:vcpkg_found
exit /b 0
