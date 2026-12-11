# Toolchain file for macOS x86_64 (Intel) cross-compilation

set(CMAKE_SYSTEM_NAME Darwin)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# Cross-compiler paths
set(CROSS_COMPILE_ROOT "D:/cross_compile")
set(CMAKE_C_COMPILER ${CROSS_COMPILE_ROOT}/bin/x86_64-apple-darwin-clang.exe)
set(CMAKE_CXX_COMPILER ${CROSS_COMPILE_ROOT}/bin/x86_64-apple-darwin-clang++.exe)

# Target environment
set(CMAKE_FIND_ROOT_PATH ${CROSS_COMPILE_ROOT}/sysroot)
set(CMAKE_SYSROOT ${CROSS_COMPILE_ROOT}/sysroot)

# macOS specific settings
set(CMAKE_OSX_ARCHITECTURES x86_64)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13")

# Search for programs in the build host directories
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

# Search for libraries and headers in the target directories
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

