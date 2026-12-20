#include <errno.h>

#include "internal/syscall.h"

_Thread_local int errno;

long __syscall_ret(long ret)
{
    if (ret < 0) {
        errno = (int)-ret;
        return -1;
    }
    return ret;
}
