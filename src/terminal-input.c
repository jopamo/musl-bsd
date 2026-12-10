#define _GNU_SOURCE
#include <musl-bsd/readpassphrase.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static const int signals[] = {SIGALRM, SIGHUP, SIGINT, SIGPIPE, SIGQUIT, SIGTERM, SIGTSTP, SIGTTIN, SIGTTOU};
enum { signal_count = sizeof(signals) / sizeof(*signals) };
/* Process dispositions require a single externally serialized reader. */
static volatile sig_atomic_t caught[NSIG];

struct attempt {
    char *buf;
    size_t size;
    int fd, owns_fd, mask_saved, term_saved, installed, error;
    sigset_t guard, incoming;
    struct sigaction actions[signal_count];
    struct termios term;
};

static void note_signal(int sig)
{
    caught[sig] = 1;
}

static int interrupted(void)
{
    for (int i = 0; i < signal_count; ++i)
        if (caught[signals[i]]) {
            errno = EINTR;
            return 1;
        }
    return 0;
}

static int change_mask(int how, const sigset_t *mask, sigset_t *old)
{
    int e = pthread_sigmask(how, mask, old);
    if (!e)
        return 0;
    errno = e;
    return -1;
}

static int prepare(struct attempt *a, int flags)
{
    a->fd = flags & RPP_STDIN ? -1 : open("/dev/tty", O_RDWR | O_CLOEXEC | O_NOCTTY);
    if (a->fd >= 0)
        a->owns_fd = 1;
    else if (flags & RPP_REQUIRE_TTY) {
        errno = ENOTTY;
        return -1;
    } else
        a->fd = STDIN_FILENO;

    sigemptyset(&a->guard);
    for (int i = 0; i < signal_count; ++i)
        sigaddset(&a->guard, signals[i]);
    if (change_mask(SIG_BLOCK, &a->guard, &a->incoming) < 0)
        return -1;
    a->mask_saved = 1;
    struct sigaction action = {.sa_handler = note_signal};
    sigemptyset(&action.sa_mask);
    for (; a->installed < signal_count; ++a->installed) {
        int sig = signals[a->installed];
        caught[sig] = 0;
        if (sigaction(sig, &action, &a->actions[a->installed]) < 0)
            return -1;
    }
    /* Keep ordinary job control during setup. No terminal mutation is
       exposed to an unprotected interval before the handlers exist. */
    if (change_mask(SIG_SETMASK, &a->incoming, NULL) < 0)
        return -1;
    if (a->owns_fd) {
        if (tcgetattr(a->fd, &a->term) < 0)
            return -1;
        struct termios mode = a->term;
        if (!(flags & RPP_ECHO_ON))
            mode.c_lflag &= ~(ECHO | ECHONL);
        if (tcsetattr(a->fd, TCSAFLUSH, &mode) < 0)
            return -1;
        a->term_saved = mode.c_lflag != a->term.c_lflag;
        if (!(flags & RPP_ECHO_ON)) {
            if (tcgetattr(a->fd, &mode) < 0)
                return -1;
            if (mode.c_lflag & (ECHO | ECHONL)) {
                errno = EIO;
                return -1;
            }
        }
    }
    return interrupted() ? -1 : 0;
}

static int output(int fd, const char *p, size_t n)
{
    while (n) {
        if (interrupted())
            return -1;
        ssize_t done = write(fd, p, n);
        if (done < 0)
            return -1;
        if (!done) {
            errno = EIO;
            return -1;
        }
        p += done;
        n -= done;
    }
    return 0;
}

static int collect(struct attempt *a, int flags)
{
    size_t used = 0;
    struct pollfd pfd = {.fd = a->fd, .events = POLLIN};
    for (;;) {
        /* ppoll atomically unmasks at the wait. Restore the incoming mask
           before read so background reads retain normal SIGTTIN behavior. */
        if (change_mask(SIG_BLOCK, &a->guard, NULL) < 0 || interrupted())
            return -1;
        if (ppoll(&pfd, 1, NULL, &a->incoming) < 0)
            return -1;
        if (change_mask(SIG_SETMASK, &a->incoming, NULL) < 0 || interrupted())
            return -1;
        unsigned char ch;
        ssize_t n = read(a->fd, &ch, 1);
        if (n < 0) {
            if (errno == EAGAIN)
                continue;
            return -1;
        }
        if (!n || ch == '\r' || ch == '\n')
            break;
        if (used == a->size - 1)
            continue;
        if (flags & RPP_SEVENBIT)
            ch &= 127;
        if (flags & RPP_FORCELOWER)
            ch = tolower(ch);
        if (flags & RPP_FORCEUPPER)
            ch = toupper(ch);
        a->buf[used++] = (char)ch;
    }
    a->buf[used] = '\0';
    return 0;
}

static void remember(struct attempt *a, int e)
{
    if (!a->error)
        a->error = e;
}

/* Cancellation stays disabled until all ownership has been discharged.
   Restore in a blocked interval so SIGTTOU cannot strand echo off. */
static int finish(struct attempt *a)
{
    int stopped = 0, retryable = !a->error || a->error == EINTR;
    unsigned replay = 0;
    if (a->mask_saved && change_mask(SIG_BLOCK, &a->guard, NULL) < 0) {
        remember(a, errno);
        retryable = 0;
    }
    if (a->term_saved) {
        int rc;
        struct termios actual;
        do {
            rc = tcsetattr(a->fd, TCSAFLUSH, &a->term);
        } while (rc < 0 && errno == EINTR);
        if (rc >= 0)
            rc = tcgetattr(a->fd, &actual);
        if (rc < 0 || ((actual.c_lflag ^ a->term.c_lflag) & (ECHO | ECHONL))) {
            remember(a, rc < 0 ? errno : EIO);
            retryable = 0;
        }
        a->term_saved = 0;
    }
    if (a->owns_fd) {
        if (close(a->fd) < 0) {
            remember(a, errno);
            retryable = 0;
        }
        a->owns_fd = 0;
    }
    while (a->installed) {
        int i = --a->installed, sig = signals[i];
        if (sigaction(sig, &a->actions[i], NULL) < 0) {
            remember(a, errno);
            retryable = 0;
        } else if (caught[sig]) {
            remember(a, EINTR);
            if (sig == SIGTSTP || sig == SIGTTIN || sig == SIGTTOU)
                stopped = 1;
            else
                retryable = 0;
            replay |= 1U << i;
        }
    }
    if (a->error)
        explicit_bzero(a->buf, a->size);
    /* Only re-deliver to restored dispositions, after the wipe. */
    for (int i = 0; i < signal_count; ++i)
        if ((replay & (1U << i)) && kill(getpid(), signals[i]) < 0)
            retryable = 0;
    if (a->mask_saved) {
        if (change_mask(SIG_SETMASK, &a->incoming, NULL) < 0) {
            remember(a, errno);
            explicit_bzero(a->buf, a->size);
            retryable = 0;
        }
        a->mask_saved = 0;
    }
    return stopped && retryable;
}

static void abandon(void *p)
{
    struct attempt *a = p;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, NULL);
    remember(a, ECANCELED);
    finish(a);
}

char *readpassphrase(const char *prompt, char *buf, size_t size, int flags)
{
    if (!size) {
        errno = EINVAL;
        return NULL;
    }
    int prior, type, error;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &prior);
    pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, &type);
    struct attempt a = {.buf = buf, .size = size};
    pthread_cleanup_push(abandon, &a);
    do {
        a.error = 0;
        buf[0] = '\0';
        if (prepare(&a, flags) < 0) {
            remember(&a, errno);
        } else {
            int out = a.owns_fd ? a.fd : STDERR_FILENO;
            pthread_setcancelstate(prior, NULL);
            if (!(flags & RPP_STDIN) && output(out, prompt, strlen(prompt)) < 0)
                remember(&a, errno);
            else {
                if (collect(&a, flags) < 0)
                    remember(&a, errno);
                if (change_mask(SIG_SETMASK, &a.incoming, NULL) < 0)
                    remember(&a, errno);
                else if (a.owns_fd && (!(flags & RPP_ECHO_ON) || !(a.term.c_lflag & ECHO)) && output(out, "\n", 1) < 0)
                    remember(&a, errno);
            }
            pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, NULL);
        }
    } while (finish(&a));
    error = a.error;
    pthread_setcanceltype(type, NULL);
    pthread_setcancelstate(prior, NULL);
    pthread_testcancel();
    pthread_cleanup_pop(0);
    if (error) {
        errno = error;
        return NULL;
    }
    return buf;
}
