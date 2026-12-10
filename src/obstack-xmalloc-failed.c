#include <musl-bsd/obstack.h>

void xmalloc_failed(size_t n)
{
    musl_bsd_obstack_alloc_failure(n);
}
