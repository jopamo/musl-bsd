#ifndef MUSL_BSD_NATIVE_CDEFS_H
#define MUSL_BSD_NATIVE_CDEFS_H

#include <sys/stat.h>

#if defined(__BEGIN_DECLS) != defined(__END_DECLS)
#error "incomplete __BEGIN_DECLS/__END_DECLS pair"
#elif !defined(__BEGIN_DECLS)
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#endif

#ifndef ACCESSPERMS
#define ACCESSPERMS (S_IRWXU | S_IRWXG | S_IRWXO)
#endif
#ifndef ALLPERMS
#define ALLPERMS (S_ISUID | S_ISGID | S_ISVTX | S_IRWXU | S_IRWXG | S_IRWXO)
#endif
#ifndef DEFFILEMODE
#define DEFFILEMODE (S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH)
#endif

#endif
