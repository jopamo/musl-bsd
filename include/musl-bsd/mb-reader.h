#ifndef MUSL_BSD_MB_READER_H
#define MUSL_BSD_MB_READER_H

#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>

struct musl_bsd_mb_reader {
    FILE *stream;
    mbstate_t state;
    unsigned char pending[MB_LEN_MAX];
    size_t pending_len;
};

#ifdef __cplusplus
extern "C" {
#endif
/* Caller supplies storage, retains ownership of the stream, and grants the
   reader exclusive byte input with fixed LC_CTYPE. Do not edit live fields. */
void musl_bsd_mb_reader_init(struct musl_bsd_mb_reader *reader, FILE *stream);
/* Returns one character (including NUL), or WEOF. On malformed/incomplete
   input sets EILSEQ. If invalid_byte is supplied, consumes the first bad
   byte into it; otherwise leaves input pending. On other outcomes sets a
   supplied invalid_byte to -1. After an I/O error clearerr() before retry. */
wint_t musl_bsd_mb_reader_next(struct musl_bsd_mb_reader *reader, int *invalid_byte);
#ifdef __cplusplus
}
#endif
#endif
