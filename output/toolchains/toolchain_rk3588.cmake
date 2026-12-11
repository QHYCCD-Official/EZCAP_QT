# Toolchain file for RK3588 platform cross-compilation

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# Cross-compiler paths
set(CROSS_COMPILE_ROOT "D:/cross_compile/gcc-arm-9.2-2019.12-mingw-w64-i686-aarch64-none-linux-gnu")
set(CMAKE_C_COMPILER ${CROSS_COMPILE_ROOT}/bin/aarch64-none-linux-gnu-gcc-9.2.1.exe)
set(CMAKE_CXX_COMPILER ${CROSS_COMPILE_ROOT}/bin/aarch64-none-linux-gnu-c++.exe)

# Target environment
set(CMAKE_FIND_ROOT_PATH ${CROSS_COMPILE_ROOT}/aarch64-none-linux-gnu/libc)
set(CMAKE_SYSROOT ${CROSS_COMPILE_ROOT}/aarch64-none-linux-gnu/libc)

# Search for programs in the build host directories
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

# Search for libraries and headers in the target directories
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# RK3588 specific flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -march=armv8-a+crypto -mtune=cortex-a76.cortex-a55")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -march=armv8-a+crypto -mtune=cortex-a76.cortex-a55")

