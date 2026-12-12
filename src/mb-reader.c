#define _POSIX_C_SOURCE 200809L
#include <musl-bsd/mb-reader.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>

void musl_bsd_mb_reader_init(struct musl_bsd_mb_reader *reader, FILE *stream)
{
    *reader = (struct musl_bsd_mb_reader){ .stream = stream };
}

static void consume(struct musl_bsd_mb_reader *reader, size_t count)
{
    reader->pending_len -= count;
    if (reader->pending_len)
        memmove(reader->pending, reader->pending + count, reader->pending_len);
}

wint_t musl_bsd_mb_reader_next(struct musl_bsd_mb_reader *reader, int *invalid_byte)
{
    mbstate_t trial = reader->state;
    if (invalid_byte)
        *invalid_byte = -1;

    /* Keep incomplete characters pending so an I/O error needs no rollback. */
    for (size_t i = 0; i < sizeof(reader->pending); ++i) {
        if (i == reader->pending_len) {
            int ch = getc_unlocked(reader->stream);
            if (ch == EOF) {
                if (ferror(reader->stream) || i == 0)
                    return WEOF;
                break;
            }
            /* At a character boundary musl maps ASCII directly in every locale. */
            if (i == 0 && isascii(ch))
                return (wint_t)ch;
            reader->pending[i] = (unsigned char)ch;
            reader->pending_len = i + 1;
        }
        wchar_t wc;
        size_t n = mbrtowc(&wc, (const char *)&reader->pending[i], 1, &trial);
        if (n == (size_t)-1)
            break;
        if (n != (size_t)-2) {
            consume(reader, i + 1);
            reader->state = trial;
            return (wint_t)wc;
        }
    }
    reader->state = (mbstate_t){0};
    if (invalid_byte) {
        *invalid_byte = reader->pending[0];
        consume(reader, 1);
    }
    errno = EILSEQ;
    return WEOF;
}
