@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..\

echo ========================================
echo EZCAP Build System Verification
echo ========================================
echo.

SET ERROR_COUNT=0

echo Checking directory structure...
echo.

echo [1] Checking output directories...
if exist "%PROJECT_ROOT%output\windows_64" (
    echo [OK] output\windows_64
) else (
    echo [FAIL] output\windows_64 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\linux_x86_64" (
    echo [OK] output\linux_x86_64
) else (
    echo [FAIL] output\linux_x86_64 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\raspberry_pi_32" (
    echo [OK] output\raspberry_pi_32
) else (
    echo [FAIL] output\raspberry_pi_32 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\raspberry_pi_64" (
    echo [OK] output\raspberry_pi_64
) else (
    echo [FAIL] output\raspberry_pi_64 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\rk3588" (
    echo [OK] output\rk3588
) else (
    echo [FAIL] output\rk3588 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\mac_arm" (
    echo [OK] output\mac_arm
) else (
    echo [FAIL] output\mac_arm not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\mac_x86_64" (
    echo [OK] output\mac_x86_64
) else (
    echo [FAIL] output\mac_x86_64 not found
    SET /A ERROR_COUNT+=1
)

echo.
echo [2] Checking build scripts...
if exist "%PROJECT_ROOT%output\build_scripts\build_all.bat" (
    echo [OK] output\build_scripts\build_all.bat
) else (
    echo [FAIL] output\build_scripts\build_all.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_windows_64.bat" (
    echo [OK] output\build_scripts\build_windows_64.bat
) else (
    echo [FAIL] output\build_scripts\build_windows_64.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_linux_x86_64.bat" (
    echo [OK] output\build_scripts\build_linux_x86_64.bat
) else (
    echo [FAIL] output\build_scripts\build_linux_x86_64.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_32.bat" (
    echo [OK] output\build_scripts\build_raspberry_pi_32.bat
) else (
    echo [FAIL] output\build_scripts\build_raspberry_pi_32.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_raspberry_pi_64.bat" (
    echo [OK] output\build_scripts\build_raspberry_pi_64.bat
) else (
    echo [FAIL] output\build_scripts\build_raspberry_pi_64.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_rk3588.bat" (
    echo [OK] output\build_scripts\build_rk3588.bat
) else (
    echo [FAIL] output\build_scripts\build_rk3588.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_mac_arm.bat" (
    echo [OK] output\build_scripts\build_mac_arm.bat
) else (
    echo [FAIL] output\build_scripts\build_mac_arm.bat not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\build_scripts\build_mac_x86_64.bat" (
    echo [OK] output\build_scripts\build_mac_x86_64.bat
) else (
    echo [FAIL] output\build_scripts\build_mac_x86_64.bat not found
    SET /A ERROR_COUNT+=1
)

echo.
echo [3] Checking toolchain files...
if exist "%PROJECT_ROOT%output\toolchains\toolchain_linux_x86_64.cmake" (
    echo [OK] output\toolchains\toolchain_linux_x86_64.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_linux_x86_64.cmake not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\toolchains\toolchain_rpi32.cmake" (
    echo [OK] output\toolchains\toolchain_rpi32.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_rpi32.cmake not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\toolchains\toolchain_rpi64.cmake" (
    echo [OK] output\toolchains\toolchain_rpi64.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_rpi64.cmake not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\toolchains\toolchain_rk3588.cmake" (
    echo [OK] output\toolchains\toolchain_rk3588.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_rk3588.cmake not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\toolchains\toolchain_mac_arm.cmake" (
    echo [OK] output\toolchains\toolchain_mac_arm.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_mac_arm.cmake not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%output\toolchains\toolchain_mac_x86_64.cmake" (
    echo [OK] output\toolchains\toolchain_mac_x86_64.cmake
) else (
    echo [FAIL] output\toolchains\toolchain_mac_x86_64.cmake not found
    SET /A ERROR_COUNT+=1
)

echo.
echo [4] Checking installer directories...
if exist "%PROJECT_ROOT%installer\linux\linux64" (
    echo [OK] installer\linux\linux64
) else (
    echo [FAIL] installer\linux\linux64 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%installer\linux\arm32" (
    echo [OK] installer\linux\arm32
) else (
    echo [FAIL] installer\linux\arm32 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%installer\linux\arm64" (
    echo [OK] installer\linux\arm64
) else (
    echo [FAIL] installer\linux\arm64 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%installer\linux\rk3588" (
    echo [OK] installer\linux\rk3588
) else (
    echo [FAIL] installer\linux\rk3588 not found
    SET /A ERROR_COUNT+=1
)

if exist "%PROJECT_ROOT%installer\win\x64" (
    echo [OK] installer\win\x64
) else (
    echo [FAIL] installer\win\x64 not found
    SET /A ERROR_COUNT+=1
)

echo.
echo [5] Checking Qt installation...
if exist "E:\Qt\Qt5.14.2\5.14.2\mingw73_64\bin\qmake.exe" (
    echo [OK] Qt 5.14.2 found
) else (
    echo [WARNING] Qt 5.14.2 not found at E:\Qt\Qt5.14.2\5.14.2
    echo           Windows build will fail without Qt
)

echo.
echo [6] Checking cross-compile environment...
if exist "D:\cross_compile" (
    echo [OK] Cross-compile directory exists
) else (
    echo [WARNING] Cross-compile environment not found at D:\cross_compile
    echo           Linux and Mac builds will fail without cross-compile toolchain
)

echo.
echo ========================================
echo Verification Summary
echo ========================================
if %ERROR_COUNT% EQU 0 (
    echo [SUCCESS] All required files and directories are present
    echo.
    echo You can now use the build system:
    echo   - Run output\build_scripts\build_all.bat for interactive menu
    echo   - Run individual output\build_scripts\build_*.bat scripts for specific platforms
) else (
    echo [FAILED] Found %ERROR_COUNT% errors
    echo Please check the missing files/directories above
)
echo.
echo ========================================

