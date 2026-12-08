/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_PARTITIONED_H
#define SRCL_PARTITIONED_H
#include <stdatomic.h>
#include "srcl/admission.h"
#define SRCL_PART_CLIENTS 64
#define SRCL_PART_SHARDS 8
#define SRCL_PART_CAPACITY (SRCL_PART_CLIENTS * SRCL_RANGES)
struct srcl_part_entry {
    struct srcl_request request;
    unsigned client;
};
struct srcl_part_shard {
    pthread_mutex_t guard;
    size_t count;
    struct srcl_part_entry entries[SRCL_PART_CAPACITY];
};
struct srcl_part_client {
    pthread_mutex_t guard;
    unsigned mask;
};
struct srcl_partitioned {
    _Atomic unsigned poisoned;
    struct srcl_part_client clients[SRCL_PART_CLIENTS];
    struct srcl_part_shard shards[SRCL_PART_SHARDS];
};
/* Same native ABI, cooperating callers, exclusive init/destroy.
 * Stable input; one logical grant per client; no nested acquisition. */
int srcl_part_init(struct srcl_partitioned *p);
int srcl_part_destroy(struct srcl_partitioned *p);
unsigned srcl_part_shard_for(uint64_t object_id);
enum srcl_result srcl_part_admit(struct srcl_partitioned *p,unsigned client,
                                 const struct srcl_request *r,size_t n);
enum srcl_result srcl_part_release(struct srcl_partitioned *p,unsigned client);
#endif
