@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..\

echo ========================================
echo EZCAP Multi-Platform Build System
echo ========================================
echo.
echo This script will build EZCAP for all supported platforms:
echo   1. Windows 64-bit
echo   2. Linux x86_64
echo   3. Raspberry Pi 32-bit
echo   4. Raspberry Pi 64-bit
echo   5. RK3588 Platform
echo   6. Mac ARM (Apple Silicon)
echo   7. Mac x86_64 (Intel)
echo.
echo Output directory: %PROJECT_ROOT%output
echo.

:MENU
echo ========================================
echo Select build target:
echo ========================================
echo 1. Build Windows 64-bit only
echo 2. Build Linux x86_64 only
echo 3. Build Raspberry Pi 32-bit only
echo 4. Build Raspberry Pi 64-bit only
echo 5. Build RK3588 only
echo 6. Build Mac ARM only
echo 7. Build Mac x86_64 only
echo 8. Build all Linux platforms (x86_64, RPI32, RPI64, RK3588)
echo 9. Build all Mac platforms (ARM, x86_64)
echo A. Build ALL platforms
echo 0. Exit
echo.

set /p choice="Enter your choice (0-9, A): "

if "%choice%"=="0" goto END
if "%choice%"=="1" goto BUILD_WIN64
if "%choice%"=="2" goto BUILD_LINUX64
if "%choice%"=="3" goto BUILD_RPI32
if "%choice%"=="4" goto BUILD_RPI64
if "%choice%"=="5" goto BUILD_RK3588
if "%choice%"=="6" goto BUILD_MAC_ARM
if "%choice%"=="7" goto BUILD_MAC_X86
if "%choice%"=="8" goto BUILD_ALL_LINUX
if "%choice%"=="9" goto BUILD_ALL_MAC
if /i "%choice%"=="A" goto BUILD_ALL

echo Invalid choice. Please try again.
goto MENU

:BUILD_WIN64
echo.
echo ========================================
echo Building Windows 64-bit...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_windows_64.bat"
if errorlevel 1 (
    echo Error: Windows 64-bit build failed
) else (
    echo Windows 64-bit build completed successfully
)
goto MENU

:BUILD_LINUX64
echo.
echo ========================================
echo Building Linux x86_64...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_linux_x86_64.bat"
if errorlevel 1 (
    echo Error: Linux x86_64 build failed
) else (
    echo Linux x86_64 build completed successfully
)
goto MENU

:BUILD_RPI32
echo.
echo ========================================
echo Building Raspberry Pi 32-bit...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_32.bat"
if errorlevel 1 (
    echo Error: Raspberry Pi 32-bit build failed
) else (
    echo Raspberry Pi 32-bit build completed successfully
)
goto MENU

:BUILD_RPI64
echo.
echo ========================================
echo Building Raspberry Pi 64-bit...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_64.bat"
if errorlevel 1 (
    echo Error: Raspberry Pi 64-bit build failed
) else (
    echo Raspberry Pi 64-bit build completed successfully
)
goto MENU

:BUILD_RK3588
echo.
echo ========================================
echo Building RK3588...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_rk3588.bat"
if errorlevel 1 (
    echo Error: RK3588 build failed
) else (
    echo RK3588 build completed successfully
)
goto MENU

:BUILD_MAC_ARM
echo.
echo ========================================
echo Building Mac ARM...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_mac_arm.bat"
if errorlevel 1 (
    echo Error: Mac ARM build failed
) else (
    echo Mac ARM build completed successfully
)
goto MENU

:BUILD_MAC_X86
echo.
echo ========================================
echo Building Mac x86_64...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_mac_x86_64.bat"
if errorlevel 1 (
    echo Error: Mac x86_64 build failed
) else (
    echo Mac x86_64 build completed successfully
)
goto MENU

:BUILD_ALL_LINUX
echo.
echo ========================================
echo Building all Linux platforms...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_linux_x86_64.bat"
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_32.bat"
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_64.bat"
call "%PROJECT_ROOT%output\build_scripts\build_rk3588.bat"
echo All Linux builds completed
goto MENU

:BUILD_ALL_MAC
echo.
echo ========================================
echo Building all Mac platforms...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_mac_arm.bat"
call "%PROJECT_ROOT%output\build_scripts\build_mac_x86_64.bat"
echo All Mac builds completed
goto MENU

:BUILD_ALL
echo.
echo ========================================
echo Building ALL platforms...
echo ========================================
call "%PROJECT_ROOT%output\build_scripts\build_windows_64.bat"
call "%PROJECT_ROOT%output\build_scripts\build_linux_x86_64.bat"
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_32.bat"
call "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_64.bat"
call "%PROJECT_ROOT%output\build_scripts\build_rk3588.bat"
call "%PROJECT_ROOT%output\build_scripts\build_mac_arm.bat"
call "%PROJECT_ROOT%output\build_scripts\build_mac_x86_64.bat"
echo.
echo ========================================
echo All builds completed!
echo ========================================
echo.
echo Output files are located in:
echo   %PROJECT_ROOT%output\windows_64
echo   %PROJECT_ROOT%output\linux_x86_64
echo   %PROJECT_ROOT%output\raspberry_pi_32
echo   %PROJECT_ROOT%output\raspberry_pi_64
echo   %PROJECT_ROOT%output\rk3588
echo   %PROJECT_ROOT%output\mac_arm
echo   %PROJECT_ROOT%output\mac_x86_64
echo.
goto MENU

:END
echo.
echo Build system exited.

