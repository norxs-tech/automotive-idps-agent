# SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
# =====================================================================================
# Toolchain-aarch64-linux-gnu.cmake
# Cross-compilation toolchain for NXP S32G (Cortex-A53, AArch64 Linux).
#
# Usage:
#   cmake -B build-s32g \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchain-aarch64-linux-gnu.cmake \
#         -DCMAKE_BUILD_TYPE=Release
#
# Prerequisites:
#   sudo apt-get install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
#
# (c) 2026 norxs Technology LLC. All rights reserved.
# =====================================================================================

set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# ── Toolchain binaries ────────────────────────────────────────────────────────
set(CMAKE_C_COMPILER   aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_AR           aarch64-linux-gnu-ar)
set(CMAKE_RANLIB       aarch64-linux-gnu-ranlib)
set(CMAKE_STRIP        aarch64-linux-gnu-strip)

# ── Cortex-A53 specific flags ─────────────────────────────────────────────────
# -march=armv8-a          : instruction set of the Cortex-A53, with NEON and floating point
# -mtune=cortex-a53       : instruction order for its pipeline
# CMake adds the variables CFLAGS and CXXFLAGS of the environment to these flags. The options
# -DCMAKE_C_FLAGS and -DCMAKE_CXX_FLAGS replace them.
set(CMAKE_C_FLAGS_INIT   "-march=armv8-a -mtune=cortex-a53 ")
set(CMAKE_CXX_FLAGS_INIT "-march=armv8-a -mtune=cortex-a53 ")

# ── Sysroot (set to your NXP S32G Linux BSP sysroot path) ────────────────────
# Uncomment and adjust when building against the BSP headers:
# set(CMAKE_SYSROOT /opt/nxp/s32g-bsp/sysroot)

# ── Search path configuration ─────────────────────────────────────────────────
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
