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
# -march=armv8-a          : ARMv8-A ISA (S32G uses Cortex-A53 r0p4)
# -mtune=cortex-a53       : Pipeline tuning for A53 in-order microarch
# NOTE: -mfpu/-mfloat-abi removed — they are AArch32-only flags rejected by aarch64-linux-gnu.
# On AArch64 NEON/FP is mandated by the architecture and selected via -march.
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
