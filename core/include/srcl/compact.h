/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_COMPACT_H
#define SRCL_COMPACT_H
#include "srcl/partitioned.h"
#define SRCL_COMPACT_CAPACITY SRCL_PART_CAPACITY
/* One record per participant/range slot, independent of shard count.
 * Shards own the referenced records while a grant is active. */
struct srcl_compact_record {
    struct srcl_request request;
    uint64_t max_end, max_write_end;
};
struct srcl_compact_shard {
    pthread_mutex_t guard;
    size_t count;
    unsigned sorted;
    uint64_t promotions, demotions;
    uint16_t refs[SRCL_COMPACT_CAPACITY];
};
struct srcl_compact {
    _Atomic unsigned poisoned;
    size_t low, high;
    struct srcl_part_client clients[SRCL_PART_CLIENTS];
    struct srcl_compact_shard shards[SRCL_PART_SHARDS];
    struct srcl_compact_record records[SRCL_COMPACT_CAPACITY];
};
int srcl_compact_init(struct srcl_compact *p,size_t low,size_t high);
int srcl_compact_destroy(struct srcl_compact *p);
enum srcl_result srcl_compact_admit(struct srcl_compact *p,unsigned client,
                                    const struct srcl_request *r,size_t n);
enum srcl_result srcl_compact_release(struct srcl_compact *p,unsigned client);
#endif
