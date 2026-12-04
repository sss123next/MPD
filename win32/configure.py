#!/usr/bin/env -S python3 -u
# DEPRECATED: This script was written for the Meson build system.
# MPD now uses CMake. For native Windows builds, use the MSYS2 CI
# workflow (.github/workflows/release-windows.yml) which builds via
# cmake + Ninja on GitHub Actions Windows runners.
#
# For local cross-compilation Linux→Windows, see the CMake presets
# or use:
#   cmake -B build -G Ninja \
#     -DCMAKE_SYSTEM_NAME=Windows \
#     -DCMAKE_CROSSCOMPILING=ON \
#     -DCMAKE_BUILD_TYPE=Release
# with the appropriate mingw-w64 toolchain.

import sys

print("This script is obsolete. MPD now uses CMake.", file=sys.stderr)
print("See .github/workflows/release-windows.yml for the Windows build.", file=sys.stderr)
sys.exit(1)
