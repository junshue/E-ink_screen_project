// Force-included into every simulator translation unit on Windows.
// Declares small POSIX helpers that MinGW's CRT does not provide; the
// implementations live in src/platform/SimulatorWinCompat.c.
#pragma once
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __cplusplus
#include <cstdint>
#endif
// AnimatedGIF (pinned upstream) skips its millis()/delay() sync path and picks
// its desktop code paths when __LINUX__ is defined; the Linux simulator env
// defines it via build flags, so mirror that on Windows.
#ifndef __LINUX__
#define __LINUX__ 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

size_t strlcpy(char *dst, const char *src, size_t size);
size_t strlcat(char *dst, const char *src, size_t size);
int setenv(const char *name, const char *value, int overwrite);
int unsetenv(const char *name);
int fsync(int fd);
int mkstemp(char *tmpl);

// struct timeval and settimeofday() for the simulator's clock shims. The host
// clock must not be modified, so settimeofday() is a successful no-op.
#ifndef _TIMEVAL_DEFINED
#define _TIMEVAL_DEFINED
struct timeval {
  long tv_sec;
  long tv_usec;
};
#endif
static inline int settimeofday(const struct timeval *tv, const void *tz) {
  (void)tv;
  (void)tz;
  return 0;
}

// MinGW CRT only provides the Microsoft *_s variants; provide POSIX names as
// inline wrappers so the simulator's time helpers compile unchanged.
static inline struct tm *gmtime_r(const time_t *timep, struct tm *result) {
  return gmtime_s(result, timep) == 0 ? result : NULL;
}
static inline struct tm *localtime_r(const time_t *timep, struct tm *result) {
  return localtime_s(result, timep) == 0 ? result : NULL;
}
static inline time_t timegm(struct tm *tm) {
  return _mkgmtime(tm);
}

// MSVC's rand_s() is used by expat's Windows entropy path; MinGW's CRT does
// not declare it without _CRT_RAND_S. Provide a small inline replacement.
static inline int rand_s(unsigned int *val) {
  static unsigned long long state = 0;
  if (!val) return -1;
  if (state == 0)
    state = (unsigned long long)time(NULL) * 6364136223846793005ULL + 1442695040888963407ULL;
  state ^= state << 13;
  state ^= state >> 7;
  state ^= state << 17;
  *val = (unsigned int)(state >> 16);
  return 0;
}

#ifdef __cplusplus
}
extern "C" int _mkdir(const char *path);
// POSIX mkdir(path, mode) used by the simulator's storage shim; MinGW only
// declares the one-argument Microsoft form.
static inline int mkdir(const char *path, int mode) {
  (void)mode;
  return _mkdir(path);
}
#endif
