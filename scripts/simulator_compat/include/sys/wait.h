// Minimal <sys/wait.h> for the Windows simulator build. The simulator only
// needs the exit-status macros for pclose(); on Windows pclose already returns
// the child exit code directly.
#pragma once
#ifndef WIFEXITED
#define WIFEXITED(status) (1)
#endif
#ifndef WEXITSTATUS
#define WEXITSTATUS(status) (status)
#endif
