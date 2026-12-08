/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_CONFLICT_H
#define SRCL_CONFLICT_H
#include <stdint.h>
enum srcl_access { SRCL_READ = 1, SRCL_WRITE = 2 };
enum srcl_relation { SRCL_INVALID = -1, SRCL_COMPATIBLE = 0, SRCL_CONFLICT = 1 };
/* Identity is scoped to one domain. Ranges are nonempty and half-open.
 * Metadata operations and unmanaged accesses are outside this model. */
struct srcl_request {
    uint64_t object_id, begin, end;
    enum srcl_access access;
};
enum srcl_relation srcl_classify(const struct srcl_request *a,
                                 const struct srcl_request *b);
#endif
