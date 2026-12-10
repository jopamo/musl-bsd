#ifndef MUSL_BSD_NATIVE_MOUNT_H
#define MUSL_BSD_NATIVE_MOUNT_H

#include <stddef.h>

/* Use the target Linux UAPI for flags and the definition, when needed. */
struct mount_attr;

#ifdef __cplusplus
extern "C" {
#endif

int open_tree(int dfd, const char *path, unsigned int flags);
int move_mount(int from_fd, const char *from, int to_fd, const char *to, unsigned int flags);
int fsopen(const char *name, unsigned int flags);
int fsconfig(int fd, unsigned int cmd, const char *key, const void *value, int aux);
int fsmount(int fd, unsigned int flags, unsigned int attrs);
int fspick(int dfd, const char *path, unsigned int flags);
int mount_setattr(int dfd, const char *path, unsigned int flags, struct mount_attr *attr, size_t size);

#ifdef __cplusplus
}
#endif
#endif
