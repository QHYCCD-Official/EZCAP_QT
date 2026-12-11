================================================================================
EZCAP Multi-Platform Build System
================================================================================

This build system supports cross-compilation for multiple platforms:
  - Windows 64-bit
  - Linux x86_64
  - Raspberry Pi 32-bit (ARM32)
  - Raspberry Pi 64-bit (ARM64)
  - RK3588 Platform (ARM64)
  - macOS ARM (Apple Silicon)
  - macOS x86_64 (Intel)

================================================================================
Directory Structure
================================================================================

Project Root:
  C:\SoftwareSVN\EZCAP_QT_Update\EZCAP_QT

Output Directory:
  C:\SoftwareSVN\EZCAP_QT_Update\EZCAP_QT\output
    - windows_64\         Windows 64-bit binaries and installer
    - linux_x86_64\       Linux x86_64 DEB package
    - raspberry_pi_32\    Raspberry Pi 32-bit DEB package
    - raspberry_pi_64\    Raspberry Pi 64-bit DEB package
    - rk3588\             RK3588 platform DEB package
    - mac_arm\            macOS ARM application bundle
    - mac_x86_64\         macOS x86_64 application bundle

Cross-Compile Environment:
  D:\cross_compile (Not installed yet)

Qt Environment:
  E:\Qt\Qt5.14.2\5.14.2

================================================================================
Prerequisites
================================================================================

1. Windows Build:
   - Qt 5.14.2 installed at E:\Qt\Qt5.14.2\5.14.2
   - MinGW 7.3.0 (included with Qt)
   - Dependencies in Depend\x64 directory

2. Cross-Compilation (Linux/Mac):
   - Cross-compile toolchain at D:\cross_compile
   - CMake 3.16 or higher
   - Platform-specific sysroot with Qt libraries

================================================================================
Build Scripts
================================================================================

Main Build Script:
  output\build_scripts\build_all.bat           Interactive menu for building all platforms

Individual Platform Scripts:
  output\build_scripts\build_windows_64.bat        Build Windows 64-bit version
  output\build_scripts\build_linux_x86_64.bat      Build Linux x86_64 version
  output\build_scripts\build_raspberry_pi_32.bat   Build Raspberry Pi 32-bit version
  output\build_scripts\build_raspberry_pi_64.bat   Build Raspberry Pi 64-bit version
  output\build_scripts\build_rk3588.bat            Build RK3588 platform version
  output\build_scripts\build_mac_arm.bat           Build macOS ARM version
  output\build_scripts\build_mac_x86_64.bat        Build macOS x86_64 version

Toolchain Files:
  output\toolchains\toolchain_linux_x86_64.cmake  Linux x86_64 toolchain
  output\toolchains\toolchain_rpi32.cmake         Raspberry Pi 32-bit toolchain
  output\toolchains\toolchain_rpi64.cmake         Raspberry Pi 64-bit toolchain
  output\toolchains\toolchain_rk3588.cmake        RK3588 platform toolchain
  output\toolchains\toolchain_mac_arm.cmake       macOS ARM toolchain
  output\toolchains\toolchain_mac_x86_64.cmake    macOS x86_64 toolchain

================================================================================
Usage
================================================================================

Quick Start:
  1. Double-click output\build_scripts\build_all.bat
  2. Select the platform you want to build
  3. Wait for the build to complete
  4. Find the output in the output\ directory

Build Single Platform:
  Double-click the specific build script, e.g., output\build_scripts\build_windows_64.bat

Build All Platforms:
  1. Run output\build_scripts\build_all.bat
  2. Select option A (Build ALL platforms)

Verify Environment:
  > output\build_scripts\verify_build_setup.bat

================================================================================
Windows 64-bit Build
================================================================================

Script: build_windows_64.bat

Requirements:
  - Qt 5.14.2 at E:\Qt\Qt5.14.2\5.14.2
  - MinGW 7.3.0
  - Dependencies in Depend\x64

Output:
  - EZCAP.exe and all required DLLs
  - Location: output\windows_64\

Build Process:
  1. Clean previous build
  2. Run qmake to generate Makefile
  3. Compile with mingw32-make
  4. Copy executable and dependencies
  5. Copy Qt runtime libraries

================================================================================
Linux Platforms Build (Raspberry Pi, RK3588)
================================================================================

Scripts:
  - build_raspberry_pi_32.bat
  - build_raspberry_pi_64.bat
  - build_rk3588.bat

Requirements:
  - Cross-compile toolchain at D:\cross_compile
  - CMake 3.16+
  - Platform-specific sysroot

Output:
  - DEB package for installation
  - Location: output\[platform_name]\

Build Process:
  1. Clean previous build
  2. Run CMake with toolchain file
  3. Compile with cross-compiler
  4. Create DEB package structure
  5. Generate .deb file (if dpkg-deb available)

Note: DEB package creation requires dpkg-deb tool. If not available,
      files will be copied to output directory in DEB structure.

================================================================================
macOS Platforms Build
================================================================================

Scripts:
  - build_mac_arm.bat
  - build_mac_x86_64.bat

Requirements:
  - Cross-compile toolchain at D:\cross_compile
  - CMake 3.16+
  - macOS SDK in sysroot

Output:
  - Application bundle (.app)
  - Location: output\mac_arm\ or output\mac_x86_64\

Build Process:
  1. Clean previous build
  2. Run CMake with toolchain file
  3. Compile with cross-compiler
  4. Create application bundle

Note: DMG creation requires macOS tools and is not performed on Windows.
      The .app bundle can be packaged into DMG on a Mac system.

================================================================================
Cross-Compile Toolchain Setup
================================================================================

The cross-compile environment should be installed at:
  D:\cross_compile

Expected structure:
  D:\cross_compile\
    bin\                    Cross-compiler executables
    sysroot\                Target system root filesystem
      usr\
        lib\                Target libraries
        include\            Target headers

For each platform, you need:
  - Raspberry Pi 32: arm-linux-gnueabihf-gcc/g++
  - Raspberry Pi 64: aarch64-linux-gnu-gcc/g++
  - RK3588: aarch64-linux-gnu-gcc/g++
  - macOS ARM: arm64-apple-darwin-clang/clang++
  - macOS x86_64: x86_64-apple-darwin-clang/clang++

================================================================================
Troubleshooting
================================================================================

Build Fails - Qt Not Found:
  - Verify Qt is installed at E:\Qt\Qt5.14.2\5.14.2
  - Check PATH in build script

Build Fails - Cross-Compiler Not Found:
  - Install cross-compile toolchain at D:\cross_compile
  - Verify toolchain executables are in D:\cross_compile\bin

DEB Package Creation Fails:
  - Install dpkg-deb tool for Windows
  - Or use the output files directly (they follow DEB structure)

Missing Dependencies:
  - Check Depend\x64 directory for Windows builds
  - Verify sysroot has required libraries for cross-builds

================================================================================
Output Files
================================================================================

Windows 64-bit:
  - EZCAP.exe
  - Qt5*.dll (Core, Gui, Widgets, Network, WebSockets)
  - MinGW runtime DLLs
  - Project dependencies (cfitsio, opencv, etc.)
  - platforms\ directory with Qt plugins

Linux Platforms:
  - .deb package or directory structure
  - /usr/bin/EZCAP executable
  - /usr/local/lib/qhy_ezcap_lib/ libraries
  - Desktop entry and icon

macOS Platforms:
  - EZCAP.app application bundle
  - Contents/MacOS/EZCAP executable
  - Bundled frameworks and libraries

================================================================================
Version Information
================================================================================

Qt Version: 5.14.2
MinGW Version: 7.3.0
CMake Minimum Version: 3.16

Supported Platforms:
  - Windows 10/11 x64
  - Raspberry Pi OS (32-bit/64-bit)
  - RK3588 Linux (ARM64)
  - macOS 11.0+ (ARM)
  - macOS 10.13+ (x86_64)

================================================================================
Contact
================================================================================

For build system issues or questions, please contact the development team.

================================================================================

