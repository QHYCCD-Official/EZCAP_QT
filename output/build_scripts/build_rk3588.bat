@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..
cd /d "%PROJECT_ROOT%"
SET PROJECT_ROOT=%CD%\
SET CROSS_COMPILE_ROOT=D:\cross_compile\gcc-arm-9.2-2019.12-mingw-w64-i686-aarch64-none-linux-gnu
SET QT_ROOT=E:\Qt\Qt5.14.2\5.14.2
SET CMAKE_ROOT=C:\CMake\bin
SET MINGW_ROOT=E:\Qt\Qt5.14.2\Tools\mingw730_64
SET BUILD_DIR=%PROJECT_ROOT%build_rk3588
SET OUTPUT_DIR=%PROJECT_ROOT%output\rk3588
SET INSTALLER_DIR=%PROJECT_ROOT%installer\linux\rk3588

SET PATH=%CMAKE_ROOT%;%MINGW_ROOT%\bin;%PATH%

echo ========================================
echo Building EZCAP for RK3588 Platform
echo ========================================

if not exist "%CROSS_COMPILE_ROOT%" (
    echo Warning: Cross compile environment not found at %CROSS_COMPILE_ROOT%
    echo Please install cross-compile toolchain first
    exit /b 1
)

if exist "%BUILD_DIR%" (
    echo Cleaning build directory...
    rmdir /s /q "%BUILD_DIR%"
)

mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

echo Setting up cross-compile environment...
set PATH=%CROSS_COMPILE_ROOT%\bin;%CROSS_COMPILE_ROOT%\aarch64-none-linux-gnu\bin;%PATH%

echo Running cmake...
echo.
echo Note: Qt5 for ARM64 is required. Please install Qt5 libraries for aarch64.
echo       Set QT5_DIR or CMAKE_PREFIX_PATH to point to Qt5 ARM64 installation.
echo.

REM Check if Qt5 for ARM exists
if exist "%CROSS_COMPILE_ROOT%\aarch64-none-linux-gnu\libc\usr\lib\cmake\Qt5" (
    set QT5_PATH=%CROSS_COMPILE_ROOT%\aarch64-none-linux-gnu\libc\usr\lib\cmake\Qt5
) else (
    echo Warning: Qt5 for ARM64 not found. Build will fail at Qt5 detection.
    echo Please install Qt5 libraries for aarch64 architecture.
    set QT5_PATH=
)

cmake -G "MinGW Makefiles" ^
      -DCMAKE_MAKE_PROGRAM=%MINGW_ROOT%\bin\mingw32-make.exe ^
      -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_TOOLCHAIN_FILE=%PROJECT_ROOT%output\toolchains\toolchain_rk3588.cmake ^
      "%PROJECT_ROOT%"

if errorlevel 1 (
    echo Error: CMake configuration failed
    exit /b 1
)

echo Building project...
cmake --build . --config Release -j8
if errorlevel 1 (
    echo Error: Build failed
    exit /b 1
)

echo Preparing installer package...
if not exist "%INSTALLER_DIR%\usr\bin" mkdir "%INSTALLER_DIR%\usr\bin"
if not exist "%INSTALLER_DIR%\usr\local\lib\qhy_ezcap_lib" mkdir "%INSTALLER_DIR%\usr\local\lib\qhy_ezcap_lib"
if not exist "%INSTALLER_DIR%\DEBIAN" mkdir "%INSTALLER_DIR%\DEBIAN"

copy /y QCAP "%INSTALLER_DIR%\usr\bin\EZCAP"

echo Copying libraries...
copy /y *.so* "%INSTALLER_DIR%\usr\local\lib\qhy_ezcap_lib\"

echo Creating control file...
echo Package: ezcap-qt > "%INSTALLER_DIR%\DEBIAN\control"
echo Version: 1.0.0 >> "%INSTALLER_DIR%\DEBIAN\control"
echo Section: graphics >> "%INSTALLER_DIR%\DEBIAN\control"
echo Priority: optional >> "%INSTALLER_DIR%\DEBIAN\control"
echo Architecture: arm64 >> "%INSTALLER_DIR%\DEBIAN\control"
echo Maintainer: QHYCCD ^<support@qhyccd.com^> >> "%INSTALLER_DIR%\DEBIAN\control"
echo Description: EZCAP Camera Control Software for RK3588 >> "%INSTALLER_DIR%\DEBIAN\control"

echo Creating DEB package...
cd /d "%PROJECT_ROOT%installer\linux"
dpkg-deb --build rk3588 "%OUTPUT_DIR%\ezcap-qt-rk3588.deb"

if errorlevel 1 (
    echo Warning: DEB package creation failed
    echo Copying files to output directory instead...
    if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
    xcopy /y /e "%INSTALLER_DIR%\*" "%OUTPUT_DIR%\"
)

echo ========================================
echo RK3588 build completed!
echo Output: %OUTPUT_DIR%
echo ========================================

cd /d "%PROJECT_ROOT%"

