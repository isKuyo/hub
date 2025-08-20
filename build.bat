@echo off
echo Building Aimbot Console Application...
echo.

REM Check if Visual Studio Build Tools are available
where cl >nul 2>nul
if %ERRORLEVEL% NEQ 0 (
    echo Visual Studio Build Tools not found in PATH.
    echo Trying to locate Visual Studio...
    
    REM Try to find and setup VS environment
    if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" (
        call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
    ) else if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" (
        call "C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
    ) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" (
        call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
    ) else (
        echo Visual Studio not found. Please install Visual Studio with C++ support.
        echo Or manually run vcvars64.bat from your Visual Studio installation.
        pause
        exit /b 1
    )
)

echo Compiling with MSVC...
cl /EHsc /O2 /MT aimbot_console.cpp /Fe:aimbot_console.exe user32.lib kernel32.lib psapi.lib d3d11.lib

if %ERRORLEVEL% EQU 0 (
    echo.
    echo Build successful! 
    echo Executable: aimbot_console.exe
    echo.
    echo Run the application with: aimbot_console.exe
) else (
    echo.
    echo Build failed!
    echo Make sure you have Visual Studio with C++ support installed.
)

pause