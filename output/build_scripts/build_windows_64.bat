@ECHO OFF
SETLOCAL ENABLEDELAYEDEXPANSION

SET PROJECT_ROOT=%~dp0..\..\
SET QT_ROOT=E:\Qt\Qt5.14.2\5.14.2
SET BUILD_DIR=%PROJECT_ROOT%build_win64
SET OUTPUT_DIR=%PROJECT_ROOT%output\windows_64

echo ========================================
echo Building EZCAP for Windows 64-bit
echo ========================================

if not exist "%QT_ROOT%\mingw73_64\bin\qmake.exe" (
    echo Error: Qt not found at %QT_ROOT%
    exit /b 1
)

if exist "%BUILD_DIR%" (
    echo Cleaning build directory...
    rmdir /s /q "%BUILD_DIR%"
)

mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

echo Setting up Qt environment...
set PATH=%QT_ROOT%\mingw73_64\bin;%PATH%
set PATH=%QT_ROOT%\..\Tools\mingw730_64\bin;%PATH%

echo Running qmake...
"%QT_ROOT%\mingw73_64\bin\qmake.exe" "%PROJECT_ROOT%EZCAP.pro" -spec win32-g++ "CONFIG+=release"
if errorlevel 1 (
    echo Error: qmake failed
    exit /b 1
)

echo Building project...
mingw32-make.exe -j8
if errorlevel 1 (
    echo Error: Build failed
    exit /b 1
)

echo Copying files to output directory...
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"

copy /y release\EZCAP.exe "%OUTPUT_DIR%\"
xcopy /y /e release\platforms "%OUTPUT_DIR%\platforms\"

echo Copying Qt dependencies...
copy /y "%QT_ROOT%\mingw73_64\bin\Qt5Core.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\Qt5Gui.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\Qt5Widgets.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\Qt5Network.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\Qt5WebSockets.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\libgcc_s_seh-1.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\libstdc++-6.dll" "%OUTPUT_DIR%\"
copy /y "%QT_ROOT%\mingw73_64\bin\libwinpthread-1.dll" "%OUTPUT_DIR%\"

echo Copying project dependencies...
copy /y "%PROJECT_ROOT%Depend\x64\*.dll" "%OUTPUT_DIR%\"

echo Cleaning up temporary files...
del /q "%OUTPUT_DIR%\*.o" 2>nul
del /q "%OUTPUT_DIR%\*.cpp" 2>nul
del /q "%OUTPUT_DIR%\*.h" 2>nul

echo ========================================
echo Windows 64-bit build completed!
echo Output: %OUTPUT_DIR%
echo ========================================

cd /d "%PROJECT_ROOT%"

