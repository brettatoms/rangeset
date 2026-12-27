/* The part of Emacs that itree.c needs. run.sh installs this as lisp.h.
 *
 * itree.c is licensed under GPL-3.0-or-later, so a program that contains the
 * compiled result is too. It's not part of the rangeset library. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef void *Lisp_Object;
typedef bool bool_bf;

#define INLINE static inline
#define INLINE_HEADER_BEGIN
#define INLINE_HEADER_END
#define eassert(condition) ((void)0)
#define emacs_abort abort
#define xmalloc malloc
#define xrealloc realloc
#define xfree free
#define max(a, b) ((a) > (b) ? (a) : (b))
#define min(a, b) ((a) < (b) ? (a) : (b))
