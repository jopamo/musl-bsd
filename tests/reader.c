#define _GNU_SOURCE
#include <musl-bsd/mb-reader.h>
#include <errno.h>
#include <locale.h>
#include <stdlib.h>

/* Release builds must execute every check, including side-effecting calls. */
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

struct source { const unsigned char *data; size_t size, pos, fail_at; int failures; };
static ssize_t pull(void *ctx, char *buf, size_t size)
{
    struct source *s = ctx;
    if (s->pos == s->fail_at && s->failures > 0) {
        --s->failures;
        errno = EIO;
        return -1;
    }
    if (!size || s->pos == s->size) return 0;
    buf[0] = (char)s->data[s->pos++];
    return 1;
}

static void contract(size_t fail_at)
{
    const unsigned char bytes[] = {0xf0,0x9f,0x99,0x82, 0, 0xc3,'x', 0xe2,0x82};
    struct source input = {bytes, sizeof bytes, 0, fail_at, 2};
    FILE *fp = fopencookie(&input, "r", (cookie_io_functions_t){ .read = pull });
    struct musl_bsd_mb_reader r;
    int bad;
    CHECK(fp != NULL);
    musl_bsd_mb_reader_init(&r, fp);
    for (int i = 0; i < 2; ++i) {
        CHECK(musl_bsd_mb_reader_next(&r, &bad) == WEOF);
        CHECK(errno == EIO && bad == -1 && ferror(fp));
        CHECK(r.pending_len == fail_at && mbsinit(&r.state));
        clearerr(fp);
    }
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == 0x1f642 && bad == -1);
    CHECK(musl_bsd_mb_reader_next(&r, NULL) == 0);
    CHECK(musl_bsd_mb_reader_next(&r, NULL) == WEOF && errno == EILSEQ);
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == WEOF && bad == 0xc3 && errno == EILSEQ);
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == L'x' && bad == -1);
    CHECK(musl_bsd_mb_reader_next(&r, NULL) == WEOF && feof(fp) && errno == EILSEQ);
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == WEOF && bad == 0xe2 && errno == EILSEQ);
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == WEOF && bad == 0x82 && errno == EILSEQ);
    errno = 0;
    CHECK(musl_bsd_mb_reader_next(&r, &bad) == WEOF && bad == -1 && errno == 0);
    CHECK(feof(fp) && !ferror(fp) && r.pending_len == 0);
    CHECK(fclose(fp) == 0);
}

int main(void)
{
    CHECK(setlocale(LC_CTYPE, "C.UTF-8") != NULL);
    for (size_t i = 0; i < 4; ++i) contract(i);
    return 0;
}
