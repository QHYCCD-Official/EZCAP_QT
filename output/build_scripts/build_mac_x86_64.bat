@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..\
SET CROSS_COMPILE_ROOT=D:\cross_compile
SET QT_ROOT=E:\Qt\Qt5.14.2\5.14.2
SET CMAKE_ROOT=C:\CMake\bin
SET BUILD_DIR=%PROJECT_ROOT%build_mac_x86_64
SET OUTPUT_DIR=%PROJECT_ROOT%output\mac_x86_64

SET PATH=%CMAKE_ROOT%;%PATH%

echo ========================================
echo Building EZCAP for Mac x86_64 (Intel)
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
      -DCMAKE_TOOLCHAIN_FILE=%PROJECT_ROOT%output\toolchains\toolchain_mac_x86_64.cmake ^
      -DCMAKE_OSX_ARCHITECTURES=x86_64 ^
      -DCMAKE_PREFIX_PATH=%CROSS_COMPILE_ROOT%\sysroot\usr\lib\cmake ^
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

echo Creating application bundle...
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"

if exist "QCAP.app" (
    xcopy /y /e QCAP.app "%OUTPUT_DIR%\EZCAP.app\"
) else (
    echo Warning: Application bundle not found
    if not exist "%OUTPUT_DIR%\EZCAP.app\Contents\MacOS" mkdir "%OUTPUT_DIR%\EZCAP.app\Contents\MacOS"
    copy /y QCAP "%OUTPUT_DIR%\EZCAP.app\Contents\MacOS\EZCAP"
)

echo Creating DMG package...
if exist "%OUTPUT_DIR%\ezcap-qt-mac-x86_64.dmg" del "%OUTPUT_DIR%\ezcap-qt-mac-x86_64.dmg"

echo Note: DMG creation requires macOS tools
echo Application bundle created at: %OUTPUT_DIR%\EZCAP.app

echo ========================================
echo Mac x86_64 build completed!
echo Output: %OUTPUT_DIR%
echo ========================================

cd /d "%PROJECT_ROOT%"

