// Minimal <sys/statvfs.h> for the Windows simulator build. The simulator uses
// it only to report a plausible SD-card capacity; real filesystem usage is not
// needed for desktop UI work.
#pragma once
#include <sys/types.h>

struct statvfs {
  unsigned long f_bsize;
  unsigned long f_frsize;
  unsigned long f_blocks;
  unsigned long f_bfree;
  unsigned long f_bavail;
  unsigned long f_files;
  unsigned long f_ffree;
  unsigned long f_favail;
  unsigned long f_fsid;
  unsigned long f_flag;
  unsigned long f_namemax;
};

static inline int statvfs(const char *path, struct statvfs *buf) {
  (void)path;
  if (!buf) return -1;
  buf->f_bsize = 4096;
  buf->f_frsize = 4096;
  buf->f_blocks = 262144;  // 1 GiB total
  buf->f_bfree = 131072;
  buf->f_bavail = 131072;  // 512 MiB free
  buf->f_files = 0;
  buf->f_ffree = 0;
  buf->f_favail = 0;
  buf->f_fsid = 0;
  buf->f_flag = 0;
  buf->f_namemax = 255;
  return 0;
}
