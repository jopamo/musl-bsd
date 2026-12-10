#include <musl-bsd/obstack.h>

/* Separate archive member: selecting the default allocator must not
   select a consumer's unrelated xmalloc or pull our generic name in. */
void *xmalloc(size_t n)
{
    return musl_bsd_obstack_alloc(n);
}
