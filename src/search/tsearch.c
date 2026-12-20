#include <search.h>
#include <stdlib.h>

/* AVL tree. */

struct node {
  const void *key;
  struct node *child[2];
  int height;
};

/* An AVL tree of 2^64 nodes is less than 93 levels deep. */
#define MAX_DEPTH 96

static int height(const struct node *n) { return n ? n->height : 0; }

static void update(struct node *n) {
  int l = height(n->child[0]), r = height(n->child[1]);
  n->height = (l > r ? l : r) + 1;
}

/* Lift the child on side `side` above *link. */
static void rotate(struct node **link, int side) {
  struct node *n = *link, *c = n->child[side];
  n->child[side] = c->child[!side];
  c->child[!side] = n;
  update(n);
  update(c);
  *link = c;
}

static void rebalance(struct node **link) {
  struct node *n = *link;
  int diff = height(n->child[1]) - height(n->child[0]);
  if (diff >= -1 && diff <= 1) {
    update(n);
    return;
  }
  int side = diff > 0;
  struct node *c = n->child[side];
  if (height(c->child[!side]) > height(c->child[side]))
    rotate(&n->child[side], !side);
  rotate(link, side);
}

void *tsearch(const void *key, void **rootp,
              int (*compar)(const void *, const void *)) {
  if (!rootp)
    return NULL;
  struct node **path[MAX_DEPTH];
  int depth = 0;
  struct node **link = (struct node **)rootp;
  while (*link) {
    int c = compar(key, (*link)->key);
    if (c == 0)
      return *link;
    path[depth++] = link;
    link = &(*link)->child[c > 0];
  }
  struct node *n = malloc(sizeof *n);
  if (!n)
    return NULL;
  *n = (struct node){.key = key, .height = 1};
  *link = n;
  while (depth)
    rebalance(path[--depth]);
  return n;
}

void *tfind(const void *key, void *const *rootp,
            int (*compar)(const void *, const void *)) {
  if (!rootp)
    return NULL;
  struct node *n = *rootp;
  while (n) {
    int c = compar(key, n->key);
    if (c == 0)
      break;
    n = n->child[c > 0];
  }
  return n;
}

/* Returns the parent of the deleted node, or some non-null pointer when the
   root was deleted. */
void *tdelete(const void *restrict key, void **restrict rootp,
              int (*compar)(const void *, const void *)) {
  if (!rootp)
    return NULL;
  struct node **path[MAX_DEPTH];
  int depth = 0;
  struct node **link = (struct node **)rootp;
  for (;;) {
    if (!*link)
      return NULL;
    int c = compar(key, (*link)->key);
    if (c == 0)
      break;
    path[depth++] = link;
    link = &(*link)->child[c > 0];
  }
  struct node *n = *link;
  void *parent = depth ? (void *)*path[depth - 1] : (void *)rootp;

  if (n->child[0] && n->child[1]) {
    /* Move the successor's key here and unlink the successor instead. */
    path[depth++] = link;
    link = &n->child[1];
    while ((*link)->child[0]) {
      path[depth++] = link;
      link = &(*link)->child[0];
    }
    n->key = (*link)->key;
    n = *link;
  }
  *link = n->child[0] ? n->child[0] : n->child[1];
  free(n);
  while (depth)
    rebalance(path[--depth]);
  return parent;
}

static void walk(const struct node *n, void (*action)(const void *, VISIT, int),
                 int depth) {
  if (!n->child[0] && !n->child[1]) {
    action(n, leaf, depth);
    return;
  }
  action(n, preorder, depth);
  if (n->child[0])
    walk(n->child[0], action, depth + 1);
  action(n, postorder, depth);
  if (n->child[1])
    walk(n->child[1], action, depth + 1);
  action(n, endorder, depth);
}

void twalk(const void *root,
           void (*action)(const void *nodep, VISIT which, int depth)) {
  if (root && action)
    walk(root, action, 0);
}
