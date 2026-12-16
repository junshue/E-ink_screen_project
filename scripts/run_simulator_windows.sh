#!/usr/bin/env bash
# Convenience wrapper: build/run the CrossMux desktop simulator on Windows
# with the local MSYS2 GCC 16 + SDL2 toolchain.
# Usage: scripts/run_simulator_windows.sh [pio args...]   (default: run -e simulator)
# Override tool locations with SIM_TOOLS / MSYS_MINGW / SDL2_ROOT.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TOOLS="${SIM_TOOLS:-/c/123/_tools}"
MINGW="${MSYS_MINGW:-$TOOLS/msys64/msys64/mingw64/bin}"
SDL2="${SDL2_ROOT:-$TOOLS/SDL2-2.30.9/x86_64-w64-mingw32}"
export PATH="$TOOLS/bin:$MINGW:$SDL2/bin:$PATH"
export PYTHONIOENCODING=utf-8
cd "$ROOT"
if [ "$#" -eq 0 ]; then set -- run -e simulator; fi
exec ./.venv/Scripts/pio.exe "$@"
