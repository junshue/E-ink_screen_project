// Windows host-compatibility crypto for the CrossMux desktop simulator.
// The simulator depends on OpenSSL's MD5/SHA entry points on Linux; this file
// supplies the same small API surface on Windows. Compiled as a no-op on
// hardware builds and on non-Windows hosts (which link real OpenSSL).

#if defined(SIMULATOR) && defined(_WIN32)

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "openssl/md5.h"
#include "openssl/sha.h"


#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

size_t strlcpy(char *dst, const char *src, size_t size) {
  if (!src) src = "";
  size_t len = strlen(src);
  if (size > 0) {
    size_t n = len < size - 1 ? len : size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
  }
  return len;
}

size_t strlcat(char *dst, const char *src, size_t size) {
  if (!dst || !src) return 0;
  size_t dlen = strnlen(dst, size);
  size_t slen = strlen(src);
  if (dlen >= size) return dlen + slen;
  size_t n = slen < size - dlen - 1 ? slen : size - dlen - 1;
  memcpy(dst + dlen, src, n);
  dst[dlen + n] = '\0';
  return dlen + slen;
}

int setenv(const char *name, const char *value, int overwrite) {
  if (!name || !*name) return -1;
  if (!overwrite && getenv(name)) return 0;
  return _putenv_s(name, value ? value : "");
}

int unsetenv(const char *name) {
  if (!name || !*name) return -1;
  return _putenv_s(name, "");
}

int fsync(int fd) { return _commit(fd); }

int mkstemp(char *tmpl) {
  if (!tmpl || !strstr(tmpl, "XXXXXX")) return -1;
  if (_mktemp_s(tmpl, strlen(tmpl) + 1) != 0) return -1;
  return _open(tmpl, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, _S_IREAD | _S_IWRITE);
}

// ---------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------

static uint32_t rotl32(uint32_t x, unsigned n) { return (x << n) | (x >> (32 - n)); }
static uint32_t rotr32(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }

static uint32_t load_be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static uint32_t load_le32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void store_be32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}
static void store_le32(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

// ===========================================================================
// MD5 (RFC 1321)
// ===========================================================================

static const uint32_t MD5_K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

static const unsigned MD5_S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                   5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                                   4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                   6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};

static void md5_transform(uint32_t state[4], const uint8_t block[64]) {
  uint32_t M[16];
  for (int i = 0; i < 16; i++) M[i] = load_le32(block + i * 4);
  uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
  for (int i = 0; i < 64; i++) {
    uint32_t f, g;
    if (i < 16) {
      f = (b & c) | (~b & d);
      g = (uint32_t)i;
    } else if (i < 32) {
      f = (d & b) | (~d & c);
      g = (uint32_t)(5 * i + 1) % 16;
    } else if (i < 48) {
      f = b ^ c ^ d;
      g = (uint32_t)(3 * i + 5) % 16;
    } else {
      f = c ^ (b | ~d);
      g = (uint32_t)(7 * i) % 16;
    }
    uint32_t tmp = d;
    d = c;
    c = b;
    b = b + rotl32(a + f + MD5_K[i] + M[g], MD5_S[i]);
    a = tmp;
  }
  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
}

int MD5_Init(MD5_CTX *ctx) {
  if (!ctx) return 0;
  ctx->state[0] = 0x67452301;
  ctx->state[1] = 0xefcdab89;
  ctx->state[2] = 0x98badcfe;
  ctx->state[3] = 0x10325476;
  ctx->count = 0;
  return 1;
}

int MD5_Update(MD5_CTX *ctx, const void *data, size_t len) {
  if (!ctx) return 0;
  const uint8_t *in = (const uint8_t *)data;
  size_t buffered = (size_t)(ctx->count & 63);
  ctx->count += len;
  if (buffered) {
    size_t need = 64 - buffered;
    if (len < need) {
      memcpy(ctx->buffer + buffered, in, len);
      return 1;
    }
    memcpy(ctx->buffer + buffered, in, need);
    md5_transform(ctx->state, ctx->buffer);
    in += need;
    len -= need;
  }
  while (len >= 64) {
    md5_transform(ctx->state, in);
    in += 64;
    len -= 64;
  }
  if (len) memcpy(ctx->buffer, in, len);
  return 1;
}

int MD5_Final(unsigned char *md, MD5_CTX *ctx) {
  if (!ctx || !md) return 0;
  uint64_t bits = ctx->count * 8;
  uint8_t pad[72];
  size_t buffered = (size_t)(ctx->count & 63);
  size_t padlen = (buffered < 56) ? (56 - buffered) : (120 - buffered);
  memset(pad, 0, sizeof(pad));
  pad[0] = 0x80;
  for (int i = 0; i < 8; i++) pad[padlen + i] = (uint8_t)(bits >> (8 * i));
  MD5_Update(ctx, pad, padlen + 8);
  for (int i = 0; i < 4; i++) store_le32(md + i * 4, ctx->state[i]);
  return 1;
}

unsigned char *MD5(const unsigned char *data, size_t len, unsigned char *md) {
  MD5_CTX ctx;
  MD5_Init(&ctx);
  MD5_Update(&ctx, data, len);
  MD5_Final(md, &ctx);
  return md;
}

// ===========================================================================
// SHA-256 (FIPS 180-4)
// ===========================================================================

static const uint32_t SHA256_K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static void sha256_transform(uint32_t state[8], const uint8_t block[64]) {
  uint32_t w[64];
  for (int i = 0; i < 16; i++) w[i] = load_be32(block + i * 4);
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
    uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
  uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
  for (int i = 0; i < 64; i++) {
    uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
    uint32_t ch = (e & f) ^ (~e & g);
    uint32_t t1 = h + S1 + ch + SHA256_K[i] + w[i];
    uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = S0 + maj;
    h = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
  state[4] += e;
  state[5] += f;
  state[6] += g;
  state[7] += h;
}

int SHA256_Init(SHA256_CTX *ctx) {
  if (!ctx) return 0;
  ctx->state[0] = 0x6a09e667;
  ctx->state[1] = 0xbb67ae85;
  ctx->state[2] = 0x3c6ef372;
  ctx->state[3] = 0xa54ff53a;
  ctx->state[4] = 0x510e527f;
  ctx->state[5] = 0x9b05688c;
  ctx->state[6] = 0x1f83d9ab;
  ctx->state[7] = 0x5be0cd19;
  ctx->count = 0;
  return 1;
}

int SHA256_Update(SHA256_CTX *ctx, const void *data, size_t len) {
  if (!ctx) return 0;
  const uint8_t *in = (const uint8_t *)data;
  size_t buffered = (size_t)(ctx->count & 63);
  ctx->count += len;
  if (buffered) {
    size_t need = 64 - buffered;
    if (len < need) {
      memcpy(ctx->buffer + buffered, in, len);
      return 1;
    }
    memcpy(ctx->buffer + buffered, in, need);
    sha256_transform(ctx->state, ctx->buffer);
    in += need;
    len -= need;
  }
  while (len >= 64) {
    sha256_transform(ctx->state, in);
    in += 64;
    len -= 64;
  }
  if (len) memcpy(ctx->buffer, in, len);
  return 1;
}

int SHA256_Final(unsigned char *md, SHA256_CTX *ctx) {
  if (!ctx || !md) return 0;
  uint64_t bits = ctx->count * 8;
  size_t buffered = (size_t)(ctx->count & 63);
  uint8_t pad[72];
  memset(pad, 0, sizeof(pad));
  pad[0] = 0x80;
  size_t padlen = (buffered < 56) ? (56 - buffered) : (120 - buffered);
  for (int i = 0; i < 8; i++) pad[padlen + i] = (uint8_t)(bits >> (56 - 8 * i));
  SHA256_Update(ctx, pad, padlen + 8);
  for (int i = 0; i < 8; i++) store_be32(md + i * 4, ctx->state[i]);
  return 1;
}

unsigned char *SHA256(const unsigned char *data, size_t len, unsigned char *md) {
  SHA256_CTX ctx;
  SHA256_Init(&ctx);
  SHA256_Update(&ctx, data, len);
  SHA256_Final(md, &ctx);
  return md;
}

// ===========================================================================
// SHA-1
// ===========================================================================

static void sha1_transform(uint32_t state[5], const uint8_t block[64]) {
  uint32_t w[80];
  for (int i = 0; i < 16; i++) w[i] = load_be32(block + i * 4);
  for (int i = 16; i < 80; i++) w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
  for (int i = 0; i < 80; i++) {
    uint32_t f, k;
    if (i < 20) {
      f = (b & c) | (~b & d);
      k = 0x5a827999;
    } else if (i < 40) {
      f = b ^ c ^ d;
      k = 0x6ed9eba1;
    } else if (i < 60) {
      f = (b & c) | (b & d) | (c & d);
      k = 0x8f1bbcdc;
    } else {
      f = b ^ c ^ d;
      k = 0xca62c1d6;
    }
    uint32_t tmp = rotl32(a, 5) + f + e + k + w[i];
    e = d;
    d = c;
    c = rotl32(b, 30);
    b = a;
    a = tmp;
  }
  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
  state[4] += e;
}

int SHA1_Init(SHA_CTX *ctx) {
  if (!ctx) return 0;
  ctx->state[0] = 0x67452301;
  ctx->state[1] = 0xefcdab89;
  ctx->state[2] = 0x98badcfe;
  ctx->state[3] = 0x10325476;
  ctx->state[4] = 0xc3d2e1f0;
  ctx->count = 0;
  return 1;
}

int SHA1_Update(SHA_CTX *ctx, const void *data, size_t len) {
  if (!ctx) return 0;
  const uint8_t *in = (const uint8_t *)data;
  size_t buffered = (size_t)(ctx->count & 63);
  ctx->count += len;
  if (buffered) {
    size_t need = 64 - buffered;
    if (len < need) {
      memcpy(ctx->buffer + buffered, in, len);
      return 1;
    }
    memcpy(ctx->buffer + buffered, in, need);
    sha1_transform(ctx->state, ctx->buffer);
    in += need;
    len -= need;
  }
  while (len >= 64) {
    sha1_transform(ctx->state, in);
    in += 64;
    len -= 64;
  }
  if (len) memcpy(ctx->buffer, in, len);
  return 1;
}

int SHA1_Final(unsigned char *md, SHA_CTX *ctx) {
  if (!ctx || !md) return 0;
  uint64_t bits = ctx->count * 8;
  size_t buffered = (size_t)(ctx->count & 63);
  uint8_t pad[72];
  memset(pad, 0, sizeof(pad));
  pad[0] = 0x80;
  size_t padlen = (buffered < 56) ? (56 - buffered) : (120 - buffered);
  for (int i = 0; i < 8; i++) pad[padlen + i] = (uint8_t)(bits >> (56 - 8 * i));
  SHA1_Update(ctx, pad, padlen + 8);
  for (int i = 0; i < 5; i++) store_be32(md + i * 4, ctx->state[i]);
  return 1;
}

unsigned char *SHA1(const unsigned char *data, size_t len, unsigned char *md) {
  SHA_CTX ctx;
  SHA1_Init(&ctx);
  SHA1_Update(&ctx, data, len);
  SHA1_Final(md, &ctx);
  return md;
}

#endif  // SIMULATOR && _WIN32
