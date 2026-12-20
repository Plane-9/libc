#pragma once

#include <stddef.h>

typedef enum { preorder, postorder, endorder, leaf } VISIT;

/* A node's first member is the key pointer: *(T **)node is the key. */
void *tsearch(const void *key, void **rootp,
              int (*compar)(const void *, const void *));
void *tfind(const void *key, void *const *rootp,
            int (*compar)(const void *, const void *));
void *tdelete(const void *restrict key, void **restrict rootp,
              int (*compar)(const void *, const void *));
void twalk(const void *root,
           void (*action)(const void *nodep, VISIT which, int depth));
