// Minimal OpenSSL-compatible MD5 API for the Windows desktop simulator.
// The simulator's host shims include <openssl/md5.h>; Windows MinGW does not
// ship OpenSSL headers, so this header + SimulatorWinCompat.c provide them.
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MD5_CTX {
  uint32_t state[4];
  uint64_t count;  // total bytes processed
  uint8_t buffer[64];
} MD5_CTX;

int MD5_Init(MD5_CTX *ctx);
int MD5_Update(MD5_CTX *ctx, const void *data, size_t len);
int MD5_Final(unsigned char *md, MD5_CTX *ctx);
unsigned char *MD5(const unsigned char *data, size_t len, unsigned char *md);

#ifdef __cplusplus
}
#endif
