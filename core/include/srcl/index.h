/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_INDEX_H
#define SRCL_INDEX_H
#include <stddef.h>
#include "srcl/conflict.h"
/* Caller-owned storage. No internal allocation. External synchronization
 * is mandatory for build vs query; this is not a concurrent container. */
struct srcl_index_entry {
    struct srcl_request request;
    uint64_t max_end, max_write_end;
};
struct srcl_index {
    struct srcl_index_entry *entries;
    size_t count, capacity;
};
int srcl_index_init(struct srcl_index *ix, struct srcl_index_entry *storage,
                    size_t capacity);
/* Replaces a snapshot. Invalid input leaves the previous snapshot unchanged.
 * Input must not overlap index storage; caller guarantees stable input. */
int srcl_index_build(struct srcl_index *ix, const struct srcl_request *r,
                     size_t n);
enum srcl_relation srcl_index_query(const struct srcl_index *ix,
                                    const struct srcl_request *r);
#endif
