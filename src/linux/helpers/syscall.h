#ifndef __YSZINT_SYSCALL_H__
#define __YSZINT_SYSCALL_H__

#ifndef NOLIBC
# include <unistd.h>
#endif
#include <sys/syscall.h>

#define yszint_syscall_0(n)          yszint_syscall_4 (n, 0, 0, 0, 0)
#define yszint_syscall_1(n, a)       yszint_syscall_4 (n, a, 0, 0, 0)
#define yszint_syscall_2(n, a, b)    yszint_syscall_4 (n, a, b, 0, 0)
#define yszint_syscall_3(n, a, b, c) yszint_syscall_4 (n, a, b, c, 0)

ssize_t yszint_syscall_4 (size_t n, size_t a, size_t b, size_t c, size_t d);

#endif
