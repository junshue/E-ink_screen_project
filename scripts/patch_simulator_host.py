"""Apply small Windows-host compatibility patches to the desktop simulator.

CrossPoint Simulator (the `simulator` lib_deps package) targets Linux/macOS.
On Windows we patch a couple of host-only helpers in the installed copy under
`.pio/libdeps/<env>/simulator/simulator`. The changes are idempotent and are
skipped entirely on non-Windows hosts.
"""

Import("env")

import os
import sys

MARKER = "CROSSMUX_WIN_HOST_PATCH"


def _patch(path, transform):
    if not os.path.isfile(path):
        return False
    with open(path, encoding="utf-8") as f:
        text = f.read()
    if MARKER in text:
        return False
    patched = transform(text)
    if patched == text:
        return False
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(patched)
    return True


ESP_RANDOM_WIN = r"""#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>

#if defined(__APPLE__)
#include <stdlib.h>
#elif defined(__linux__)
#include <cerrno>
#include <sys/random.h>
#elif defined(_WIN32)
// MARKER: Windows host random source via BCryptGenRandom (no windows.h, whose
// macros collide with firmware identifiers in this codebase).
extern "C" {
__declspec(dllimport) long __stdcall BCryptGenRandom(void *hAlgorithm, unsigned char *pbBuffer,
                                                     unsigned long cbBuffer, unsigned long dwFlags);
}
#define SIM_BCRYPT_USE_SYSTEM_PREFERRED_RNG 0x00000002ul
#else
#error "Unsupported host OS for simulator random source"
#endif

inline void esp_fill_random(void *buffer, size_t length) {
  if (length == 0)
    return;
  if (!buffer)
    std::abort();
#if defined(__APPLE__)
  arc4random_buf(buffer, length);
#elif defined(_WIN32)
  auto *bytes = static_cast<uint8_t *>(buffer);
  while (length > 0) {
    const unsigned long chunk = length > 0x40000000u ? 0x40000000u : static_cast<unsigned long>(length);
    const long status = BCryptGenRandom(nullptr, bytes, chunk, SIM_BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status < 0)
      std::abort();
    bytes += chunk;
    length -= chunk;
  }
#else
  auto *bytes = static_cast<uint8_t *>(buffer);
  while (length > 0) {
    const ssize_t count = getrandom(bytes, length, 0);
    if (count > 0) {
      bytes += count;
      length -= static_cast<size_t>(count);
    } else if (count < 0 && errno == EINTR) {
      continue;
    } else {
      std::abort();
    }
  }
#endif
}

inline uint32_t esp_random() {
  uint32_t value = 0;
  esp_fill_random(&value, sizeof(value));
  return value;
}
"""


def _patch_esp_random(text):
    if MARKER in text:
        return text
    return ESP_RANDOM_WIN



def _patch_posix_guards(text):
    return text.replace(
        "#elif defined(__linux__)",
        "// CROSSMUX_WIN_HOST_PATCH\n#elif defined(__linux__) || defined(_WIN32)",
        1,
    )


def _patch_run_target(text):
    old = 'binary = env.subst("$BUILD_DIR/program")'
    new = 'binary = env.subst("$BUILD_DIR/program.exe" if os.name == "nt" else "$BUILD_DIR/program")'
    if old not in text:
        return text
    return text.replace(old, new, 1)


if sys.platform == "win32":
    project_dir = env.subst("$PROJECT_DIR")
    env_name = env.subst("$PIOENV")
    lib_root = os.path.join(project_dir, ".pio", "libdeps", env_name, "simulator")
    changed = []
    if _patch(os.path.join(lib_root, "src", "esp_random.h"), _patch_esp_random):
        changed.append("esp_random.h")
    for rel in ("src/MD5Builder.h", "src/MD5Builder_linux.h", "src/mbedtls/sha256.h"):
        if _patch(os.path.join(lib_root, rel), _patch_posix_guards):
            changed.append(rel)
    if _patch(os.path.join(lib_root, "run_simulator.py"), _patch_run_target):
        changed.append("run_simulator.py")
    if changed:
        print("Simulator Windows host patch applied: " + ", ".join(changed))
