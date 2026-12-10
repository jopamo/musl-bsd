#include <musl-bsd/obstack.h>
#include <stdio.h>

void musl_bsd_obstack_alloc_failure(size_t n)
{
    fprintf(stderr, "\nout of memory allocating %zu bytes\n", n);
    exit(obstack_exit_failure);
}

void *musl_bsd_obstack_alloc(size_t n)
{
    size_t bytes = n ? n : 1;
    void *p = malloc(bytes);
    if (!p)
        musl_bsd_obstack_alloc_failure(bytes);
    return p;
}
