#include <musl-bsd/obstack.h>
#include <stdio.h>

int obstack_vprintf(struct obstack *h, const char *format, va_list args)
{
    /* Write only into the unpublished tail. A retry can move the prefix,
       so never retain the destination across a reservation. */
    for (unsigned pass = 1; pass <= 3; ++pass) {
        size_t room = obstack_room(h);
        va_list trial;
        va_copy(trial, args);
        int n = vsnprintf(h->next_free, room, format, trial);
        va_end(trial);
        if (n < 0)
            return n;
        if ((size_t)n < room) {
            h->next_free += n;
            return n;
        }
        if (pass != 3)
            obstack_make_room(h, (size_t)n + 1);
    }
    errno = EOVERFLOW;
    return -1;
}

int obstack_printf(struct obstack *h, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = obstack_vprintf(h, format, args);
    va_end(args);
    return n;
}
