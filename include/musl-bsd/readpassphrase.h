/*	$OpenBSD: readpassphrase.h,v 1.4 2003/06/03 01:52:39 millert Exp $	*/

/*
 * Copyright (c) 2000, 2002 Todd C. Miller <Todd.Miller@courtesan.com>
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Sponsored in part by the Defense Advanced Research Projects
 * Agency (DARPA) and Air Force Research Laboratory, Air Force
 * Materiel Command, USAF, under agreement number F39502-99-1-0512.
 */

#ifndef MUSL_BSD_NATIVE_READPASSPHRASE_H
#define MUSL_BSD_NATIVE_READPASSPHRASE_H

#include <stddef.h>

#define RPP_ECHO_OFF 0
#define RPP_ECHO_ON 1
#define RPP_REQUIRE_TTY 2
#define RPP_FORCELOWER 4
#define RPP_FORCEUPPER 8
#define RPP_SEVENBIT 16
#define RPP_STDIN 32

#ifdef __cplusplus
extern "C" {
#endif
/* Serialize calls and own the input, terminal settings and signal dispositions.
   Other threads must block ALRM, HUP, INT, PIPE, QUIT, TERM, TSTP, TTIN and TTOU.
   RPP_STDIN borrows stdin without changing echo or writing a prompt. */
char *readpassphrase(const char *prompt, char *buf, size_t size, int flags);
#ifdef __cplusplus
}
#endif
#endif
