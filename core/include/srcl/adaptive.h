/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_ADAPTIVE_H
#define SRCL_ADAPTIVE_H
#include "srcl/admission.h"
#include "srcl/dynamic_index.h"
#define SRCL_ADAPTIVE_CLIENTS 64
#define SRCL_ADAPTIVE_CAPACITY (SRCL_ADAPTIVE_CLIENTS * SRCL_RANGES)
enum srcl_adaptive_mode { SRCL_SCAN, SRCL_TREE };
/* Shared metadata contains no process-local pointers. Native pthread mutex
 * layout is platform-specific, so all clients need the same native ABI.
 * Trusted cooperating clients only; no security boundary. */
struct srcl_adaptive {
    pthread_mutex_t guard;
    int poisoned;
    enum srcl_adaptive_mode mode;
    size_t low, high, active, root, free_head, indexed;
    uint64_t promotions, demotions;
    struct srcl_slot slots[SRCL_ADAPTIVE_CLIENTS];
    struct srcl_dyn_node nodes[SRCL_ADAPTIVE_CAPACITY];
};
struct srcl_adaptive_stats {
    enum srcl_adaptive_mode mode;
    size_t active;
    uint64_t promotions, demotions;
};
int srcl_adaptive_init(struct srcl_adaptive *a,size_t low,size_t high);
int srcl_adaptive_destroy(struct srcl_adaptive *a);
enum srcl_result srcl_adaptive_admit(struct srcl_adaptive *a,unsigned client,
                                     const struct srcl_request *r,size_t n);
enum srcl_result srcl_adaptive_release(struct srcl_adaptive *a,unsigned client);
enum srcl_result srcl_adaptive_stats(struct srcl_adaptive *a,struct srcl_adaptive_stats *out);
#endif
