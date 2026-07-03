@echo off
REM 

echo ========================================
echo Starting Live Streaming Server on Windows
echo ========================================

REM Check if ffmpeg is in PATH
where ffmpeg >nul 2>nul
if errorlevel 1 (
    echo [!] ffmpeg not found in PATH
    echo Trying common locations...
    
    if exist "C:\ffmpeg\bin\ffmpeg.exe" (
        set PATH=%PATH%;C:\ffmpeg\bin
    ) else (
        echo [X] ffmpeg not found!
        echo Please install ffmpeg and add to PATH
        pause
        exit /b 1
    )
)

REM Create live directory
if not exist live mkdir live

REM Run the server
echo Starting server...
build\Release\live-stream-server.exe

pause