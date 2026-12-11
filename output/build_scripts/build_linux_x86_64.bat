@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..\
SET CROSS_COMPILE_ROOT=D:\cross_compile
SET QT_ROOT=E:\Qt\Qt5.14.2\5.14.2
SET CMAKE_ROOT=C:\CMake\bin
SET BUILD_DIR=%PROJECT_ROOT%build_linux_x86_64
SET OUTPUT_DIR=%PROJECT_ROOT%output\linux_x86_64
SET INSTALLER_DIR=%PROJECT_ROOT%installer\linux\linux64

SET PATH=%CMAKE_ROOT%;%PATH%

echo ========================================
echo Building EZCAP for Linux x86_64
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
set PATH=%CROSS_COMPILE_ROOT%\bin;%PATH%

echo Running cmake...
cmake -DCMAKE_BUILD_TYPE=Release ^
      -DCMAKE_TOOLCHAIN_FILE=%PROJECT_ROOT%output\toolchains\toolchain_linux_x86_64.cmake ^
      -DCMAKE_PREFIX_PATH=%CROSS_COMPILE_ROOT%\sysroot\usr\lib\x86_64-linux-gnu\cmake ^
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

copy /y QCAP "%INSTALLER_DIR%\usr\bin\EZCAP"

echo Copying libraries...
copy /y *.so* "%INSTALLER_DIR%\usr\local\lib\qhy_ezcap_lib\"

echo Creating DEB package...
cd /d "%PROJECT_ROOT%installer\linux"
dpkg-deb --build linux64 "%OUTPUT_DIR%\ezcap-qt-linux-x86_64.deb"

if errorlevel 1 (
    echo Warning: DEB package creation failed
    echo Copying files to output directory instead...
    if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
    xcopy /y /e "%INSTALLER_DIR%\*" "%OUTPUT_DIR%\"
)

echo ========================================
echo Linux x86_64 build completed!
echo Output: %OUTPUT_DIR%
echo ========================================

cd /d "%PROJECT_ROOT%"

