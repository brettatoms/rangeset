/* The part of Neovim that marktree.c and its hash map need. neovim_prepare.py
 * installs this in place of most of Neovim's headers. The types have the same
 * size as in Neovim 0.13.0. */
#pragma once

#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

#define xmalloc malloc
#define xcalloc calloc
#define xrealloc realloc
#define xfree free
/* The cast is needed because one caller passes a const pointer. */
#define XFREE_CLEAR(p)              \
    do {                            \
        void **pp = (void **)&(p);  \
        free(*pp);                  \
        *pp = NULL;                 \
    } while (0)
static inline void *xmemdup(const void *p, size_t n) {
    return memcpy(malloc(n), p, n);
}

#define FUNC_ATTR_NONNULL_ALL
#define FUNC_ATTR_NONNULL_ARG(...)
#define FUNC_ATTR_NONNULL_RET
#define FUNC_ATTR_ALWAYS_INLINE
#define FUNC_ATTR_UNUSED
#define FUNC_ATTR_WARN_UNUSED_RESULT
#define REAL_FATTR_NONNULL_ALL
#define REAL_FATTR_NONNULL_RET
#define REAL_FATTR_ALWAYS_INLINE

/* From types_defs.h and pos_defs.h. */
typedef int colnr_T;
typedef struct mtnode_s MTNode;
typedef struct {
    MTNode *old, *new;
    int old_i, new_i;
} MTDamage;
typedef struct {
    MTDamage start;
    MTDamage end;
} MTDamagePair;
#define MTDAMAGE_INIT {.old = NULL, .new = NULL, .old_i = 0, .new_i = 0}
#define MTDAMAGE_PAIR_INIT {.start = MTDAMAGE_INIT, .end = MTDAMAGE_INIT}

/* From decoration_defs.h. */
typedef struct {
    uint16_t flags;
    uint16_t priority;
    int hl_id;
    uint32_t conceal_char;
} DecorHighlightInline;
#define DECOR_HIGHLIGHT_INLINE_INIT {0, 0x1000, 0, 0}
typedef struct DecorVirtText DecorVirtText;
typedef struct {
    uint32_t sh_idx;
    DecorVirtText *vt;
} DecorExt;
typedef union {
    DecorHighlightInline hl;
    DecorExt ext;
} DecorInlineData;
typedef struct {
    bool ext;
    DecorInlineData data;
} DecorInline;
