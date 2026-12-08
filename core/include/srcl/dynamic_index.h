/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_DYNAMIC_INDEX_H
#define SRCL_DYNAMIC_INDEX_H
#include <stddef.h>
#include <stdint.h>
#include "srcl/conflict.h"
/* Ordered key: (object_id, begin, tag). A tag distinguishes equal starts.
 * Removal uses the original key, not a node address. No internal allocation.
 * All calls require external synchronization; not a concurrent container. */
struct srcl_dyn_node {
    struct srcl_request request;
    uint64_t tag, last_object, last_end, last_write_end;
    size_t left, right;
    unsigned height;
};
struct srcl_dyn {
    struct srcl_dyn_node *nodes;
    size_t root, free_head, count, capacity;
};
int srcl_dyn_init(struct srcl_dyn *d, struct srcl_dyn_node *storage, size_t capacity);
int srcl_dyn_insert(struct srcl_dyn *d, const struct srcl_request *r, uint64_t tag);
int srcl_dyn_remove(struct srcl_dyn *d, uint64_t object_id, uint64_t begin, uint64_t tag);
enum srcl_relation srcl_dyn_query(const struct srcl_dyn *d, const struct srcl_request *r);
/* Expensive structural audit, intended for tests. */
int srcl_dyn_check(const struct srcl_dyn *d);
#endif
