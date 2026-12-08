/* SPDX-License-Identifier: GPL-2.0-only */
#include "srcl/conflict.h"
static int valid(const struct srcl_request *r)
{
    return r && r->object_id && r->begin < r->end &&
           (r->access == SRCL_READ || r->access == SRCL_WRITE);
}
enum srcl_relation srcl_classify(const struct srcl_request *a,
                                 const struct srcl_request *b)
{
    if (!valid(a) || !valid(b))
        return SRCL_INVALID;
    if (a->object_id != b->object_id ||
        a->end <= b->begin || b->end <= a->begin ||
        (a->access == SRCL_READ && b->access == SRCL_READ))
        return SRCL_COMPATIBLE;
    return SRCL_CONFLICT;
}
