// SPDX-License-Identifier: GPL-3.0-or-later
/* This file contains the system configuration and system headers */
/* conquer : Copyright (c) 1992 by Ed Barlow and Adam Bryant
 *
 * See the file header.h for the full copyright notice.
 *
 * THIS FILE SHOULD NOT NEED MODIFYING
 *
 * The original version of this file carried configuration for many
 * long-gone systems (SunOS 4, Ultrix, HP-UX, AIX, NeXT, VMS ...) along
 * with K&R style declarations of library functions.  It now assumes a
 * C99 compiler and a POSIX.1-2008 system with the usual BSD extensions,
 * which covers Linux (glibc and musl), macOS and the BSDs.
 *
 * If any changes should be necessary, please send such changes
 * along with the OS, and machine type, to https://github.com/vejeta/conquerv5/issues
 */

#ifndef CONQUER_SYSCONF_H
#define CONQUER_SYSCONF_H

/* standard list of definitions */
#define CRYPT		/* have crypt(): DO NOT CHANGE IF DATA IS IN PLACE */
#define MKDIR		/* system has the mkdir() function in the library */
#define LRAND48		/* system has the lrand48() function available */
#define FILELOCK	/* system has file locking (see LOCKF in header.h) */
#define SETPRIORITY	/* the setpriority() function is available */
#define SETREUID	/* the setreuid() function is available */
#define SWITCHID	/* switch uids when appropriate */
#define UNAME		/* the uname() function for host name */
#define SEARCH_PATHENV	/* use PATH to locate the (unprivileged) editor */

/* now, if LOCKF is defined, we need FILELOCK */
#ifdef LOCKF
#ifndef FILELOCK
#define FILELOCK
#endif /* FILELOCK */
#endif /* LOCKF */

/* now include the system header files */
#include <curses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/file.h>
#include <sys/resource.h>

/* crypt() lives in <crypt.h> with glibc/libxcrypt, <unistd.h> elsewhere */
#if defined(__has_include)
#if __has_include(<crypt.h>)
#include <crypt.h>
#endif
#endif

/* mark intentional switch fall through for both gcc and clang */
#if defined(__has_attribute)
#if __has_attribute(fallthrough)
#define FALLTHROUGH __attribute__((fallthrough))
#endif
#endif
#ifndef FALLTHROUGH
#define FALLTHROUGH do {} while (0)
#endif

/* turn a numeric constant into a string, e.g. for scanf() widths */
#define CQ_STR(x)	#x
#define CQ_XSTR(x)	CQ_STR(x)

/* mark a parameter that is intentionally not used */
#define UNUSED(x) ((void) (x))

/*
 * Bounded string operations on character ARRAYS.
 *
 * STRCPY, STRCAT and SPRINTF take the destination size from sizeof(),
 * and refuse to compile when the destination is a pointer (where
 * sizeof() would silently give the size of the pointer).  Use
 * cq_strlcpy(), cq_strlcat() or snprintf() with an explicit size for
 * pointer destinations.  All of them always NUL terminate.
 */
#if defined(__GNUC__) || defined(__clang__)
#define CQ_IS_ARRAY(a) \
  (!__builtin_types_compatible_p(__typeof__(a), __typeof__(&(a)[0])))
#define CQ_ARRAY_SIZE(a) (sizeof(a) + 0 * sizeof(struct { \
  unsigned int destination_must_be_an_array: CQ_IS_ARRAY(a) ? 1 : -1; }))
#else
#define CQ_ARRAY_SIZE(a) sizeof(a)
#endif
#define STRCPY(d, s)	cq_strlcpy((d), (s), CQ_ARRAY_SIZE(d))
#define STRCAT(d, s)	cq_strlcat((d), (s), CQ_ARRAY_SIZE(d))
#define SPRINTF(d, ...)	snprintf((d), CQ_ARRAY_SIZE(d), __VA_ARGS__)

/* Finally, the data customizations */

/* Data Definitions */
typedef unsigned short int uns_short;
typedef unsigned char uns_char;
typedef uns_char ntntype;

#ifdef DOUBLE_ITEMS
typedef double itemtype;
#define BIGITEM	BIGDOUBLE
#else
typedef long itemtype;
#define BIGITEM	BIGINT
#endif /* DOUBLE_ITEMS */

#ifdef MANY_UNITS
typedef uns_short idtype;
#else
typedef uns_char idtype;
#endif /* MANY_UNITS */

#ifdef HUGE_MAP
typedef uns_short maptype;
#else
typedef uns_char maptype;
#endif /* HUGE_MAP */

/* Make sure that the number of bits per byte is set */
#ifndef NBBY
#define NBBY	8	/* should be set by system, otherwise assume 8 */
#endif /* NBBY */

/* Data Constants */
#define MAX_MAPTYPE	((1L<<(sizeof(maptype) * NBBY)) - 1L)
#define MAX_IDTYPE	((1L<<(sizeof(idtype) * NBBY)) - 1L)
#define MAX_NTNTYPE	((1L<<(sizeof(ntntype) * NBBY)) - 1L)
#define TIME_DEAD 3600	/* ifndef FILELOCK how old a dead file must be	*/

#endif /* CONQUER_SYSCONF_H */
