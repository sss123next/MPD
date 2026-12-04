#!/usr/bin/env -S python3 -u
# DEPRECATED: This script was written for the Meson build system.
# MPD now uses CMake. For Android builds, use CMake with the
# Android NDK toolchain:
#
#   cmake -B build -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
#     -DANDROID_ABI=$ABI \
#     -DANDROID_PLATFORM=android-21 \
#     -DCMAKE_BUILD_TYPE=Release
#
# All third-party dependencies must be provided via the NDK or
# built manually (not yet ported to cmake build).

import sys

print("This script is obsolete. MPD now uses CMake.", file=sys.stderr)
print("Use CMake with the Android NDK toolchain file instead.", file=sys.stderr)
sys.exit(1)
