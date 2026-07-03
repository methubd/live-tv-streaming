@echo off
REM 

echo ========================================
echo Building Live Streaming Server for Windows
echo ========================================

REM Create build directory
if not exist build mkdir build
cd build

REM Configure with CMake
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake

REM Build
cmake --build . --config Release

echo.
echo ========================================
echo Build complete!
echo Binary: build\Release\live-stream-server.exe
echo ========================================
pause