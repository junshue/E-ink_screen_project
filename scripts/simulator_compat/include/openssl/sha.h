// Minimal OpenSSL-compatible SHA-1 / SHA-256 API for the Windows desktop
// simulator (see md5.h in this directory for the rationale).
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SHA_CTX {
  uint32_t state[5];
  uint64_t count;
  uint8_t buffer[64];
} SHA_CTX;

typedef struct SHA256_CTX {
  uint32_t state[8];
  uint64_t count;
  uint8_t buffer[64];
} SHA256_CTX;

int SHA1_Init(SHA_CTX *ctx);
int SHA1_Update(SHA_CTX *ctx, const void *data, size_t len);
int SHA1_Final(unsigned char *md, SHA_CTX *ctx);
unsigned char *SHA1(const unsigned char *data, size_t len, unsigned char *md);

int SHA256_Init(SHA256_CTX *ctx);
int SHA256_Update(SHA256_CTX *ctx, const void *data, size_t len);
int SHA256_Final(unsigned char *md, SHA256_CTX *ctx);
unsigned char *SHA256(const unsigned char *data, size_t len, unsigned char *md);

#ifdef __cplusplus
}
#endif
