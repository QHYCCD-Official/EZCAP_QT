# Toolchain file for Linux x86_64 cross-compilation

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# Cross-compiler paths
set(CROSS_COMPILE_ROOT "D:/cross_compile")
set(CMAKE_C_COMPILER ${CROSS_COMPILE_ROOT}/bin/x86_64-linux-gnu-gcc.exe)
set(CMAKE_CXX_COMPILER ${CROSS_COMPILE_ROOT}/bin/x86_64-linux-gnu-g++.exe)

# Target environment
set(CMAKE_FIND_ROOT_PATH ${CROSS_COMPILE_ROOT}/sysroot)
set(CMAKE_SYSROOT ${CROSS_COMPILE_ROOT}/sysroot)

# Search for programs in the build host directories
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

# Search for libraries and headers in the target directories
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Additional flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -m64")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -m64")

