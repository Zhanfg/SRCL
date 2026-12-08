/* SPDX-License-Identifier: GPL-2.0-only */
#include "srcl/index.h"
#include <errno.h>
#include <stdlib.h>

static int cmp(const void *a, const void *b)
{
    const struct srcl_index_entry *x=a, *y=b;
    if (x->request.object_id != y->request.object_id)
        return x->request.object_id < y->request.object_id ? -1 : 1;
    if (x->request.begin != y->request.begin)
        return x->request.begin < y->request.begin ? -1 : 1;
    return 0;
}

int srcl_index_init(struct srcl_index *ix, struct srcl_index_entry *storage,
                    size_t capacity)
{
    if (!ix || (capacity && !storage)) return EINVAL;
    *ix=(struct srcl_index){storage,0,capacity};
    return 0;
}

int srcl_index_build(struct srcl_index *ix, const struct srcl_request *r,
                     size_t n)
{
    if (!ix || n>ix->capacity || (n && !r)) return EINVAL;
    for (size_t i=0;i<n;++i)
        if (srcl_classify(&r[i],&r[i])==SRCL_INVALID) return EINVAL;
    for (size_t i=0;i<n;++i)
        ix->entries[i]=(struct srcl_index_entry){.request=r[i]};
    if (n>1) qsort(ix->entries,n,sizeof(*ix->entries),cmp);
    uint64_t all=0,writes=0;
    for (size_t i=0;i<n;++i) {
        struct srcl_index_entry *e=&ix->entries[i];
        if (!i || e->request.object_id!=ix->entries[i-1].request.object_id)
            all=writes=0;
        if (e->request.end>all) all=e->request.end;
        if (e->request.access==SRCL_WRITE && e->request.end>writes)
            writes=e->request.end;
        e->max_end=all;
        e->max_write_end=writes;
    }
    ix->count=n;
    return 0;
}

enum srcl_relation srcl_index_query(const struct srcl_index *ix,
                                    const struct srcl_request *r)
{
    if (!ix || srcl_classify(r,r)==SRCL_INVALID) return SRCL_INVALID;
    size_t lo=0,hi=ix->count;
    /* Last entry with key strictly below (object_id, query.end). */
    while (lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        const struct srcl_request *x=&ix->entries[mid].request;
        if (x->object_id<r->object_id ||
            (x->object_id==r->object_id && x->begin<r->end))
            lo=mid+1;
        else hi=mid;
    }
    if (!lo) return SRCL_COMPATIBLE;
    const struct srcl_index_entry *e=&ix->entries[lo-1];
    if (e->request.object_id!=r->object_id) return SRCL_COMPATIBLE;
    uint64_t end=r->access==SRCL_READ ? e->max_write_end : e->max_end;
    return end>r->begin ? SRCL_CONFLICT : SRCL_COMPATIBLE;
}
