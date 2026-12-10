#define _BSD_SOURCE 1
#include <musl-bsd/mount.h>
#include <sys/syscall.h>
#include "linux-fd-call.h"

#ifndef SYS_open_tree
#define SYS_open_tree (-1L)
#endif
#ifndef SYS_move_mount
#define SYS_move_mount (-1L)
#endif
#ifndef SYS_fsopen
#define SYS_fsopen (-1L)
#endif
#ifndef SYS_fsconfig
#define SYS_fsconfig (-1L)
#endif
#ifndef SYS_fsmount
#define SYS_fsmount (-1L)
#endif
#ifndef SYS_fspick
#define SYS_fspick (-1L)
#endif
#ifndef SYS_mount_setattr
#define SYS_mount_setattr (-1L)
#endif

int open_tree(int dfd, const char *path, unsigned int flags)
{
    return linux_fd_call(SYS_open_tree, dfd, (long)path, flags, 0, 0);
}

int move_mount(int from_fd, const char *from, int to_fd, const char *to, unsigned int flags)
{
    return linux_fd_call(SYS_move_mount, from_fd, (long)from, to_fd, (long)to, flags);
}

int fsopen(const char *name, unsigned int flags)
{
    return linux_fd_call(SYS_fsopen, (long)name, flags, 0, 0, 0);
}

int fsconfig(int fd, unsigned int cmd, const char *key, const void *value, int aux)
{
    return linux_fd_call(SYS_fsconfig, fd, cmd, (long)key, (long)value, aux);
}

int fsmount(int fd, unsigned int flags, unsigned int attrs)
{
    return linux_fd_call(SYS_fsmount, fd, flags, attrs, 0, 0);
}

int fspick(int dfd, const char *path, unsigned int flags)
{
    return linux_fd_call(SYS_fspick, dfd, (long)path, flags, 0, 0);
}

int mount_setattr(int dfd, const char *path, unsigned int flags, struct mount_attr *attr, size_t size)
{
    return linux_fd_call(SYS_mount_setattr, dfd, (long)path, flags, (long)attr, (long)size);
}
