@echo off
setlocal
cd /d "%~dp0.."
if not defined VCPKG_ROOT (
  echo VCPKG_ROOT is not set. CMake will still try to find a system raylib package.
  cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
) else (
  cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" -DCMAKE_BUILD_TYPE=Release
)
if errorlevel 1 goto fail
cmake --build build --config Release --parallel
if errorlevel 1 goto fail
echo Build complete: build\Release\zcpch.exe
echo Assets and shaders were copied beside the executable.
pause
exit /b 0
:fail
echo Build failed. Install Visual Studio 2022 C++ tools, CMake, and raylib 5.0+.
pause
exit /b 1
