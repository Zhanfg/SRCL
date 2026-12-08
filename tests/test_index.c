/* SPDX-License-Identifier: GPL-2.0-only */
#include "srcl/index.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
static uint32_t seed=123456789;
static uint32_t rnd(void) {
    seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
    return seed;
}
static enum srcl_relation linear(const struct srcl_request *r,size_t n,
                                 const struct srcl_request *q) {
    for(size_t i=0;i<n;++i)
        if(srcl_classify(r+i,q)==SRCL_CONFLICT) return SRCL_CONFLICT;
    return SRCL_COMPATIBLE;
}
static struct srcl_request gen(void) {
    uint64_t id=1+rnd()%8, b=rnd()%128, e=b+1+rnd()%64;
    return (struct srcl_request){id,b,e,(enum srcl_access)(1+rnd()%2)};
}
int main(void) {
    struct srcl_request r[128];
    struct srcl_index_entry storage[128];
    struct srcl_index ix;
    assert(srcl_index_init(&ix,storage,128)==0);
    unsigned cases=0;
    for(unsigned i=0;i<1000;++i) {
        size_t n=rnd()%129;
        for(size_t j=0;j<n;++j) r[j]=gen();
        assert(srcl_index_build(&ix,r,n)==0);
        for(unsigned j=0;j<200;++j) {
            struct srcl_request q=gen();
            assert(srcl_index_query(&ix,&q)==linear(r,n,&q));
            ++cases;
        }
    }
    /* Long nested interval, identical start, adjacent endpoints, and
     * maximum representable end. No arithmetic on end is needed. */
    struct srcl_request edge[]={{1,0,UINT64_MAX,SRCL_READ},
        {1,0,1,SRCL_WRITE},{1,3,4,SRCL_WRITE},
        {2,UINT64_MAX-1,UINT64_MAX,SRCL_WRITE}};
    assert(srcl_index_build(&ix,edge,4)==0);
    struct srcl_request q={1,UINT64_MAX-1,UINT64_MAX,SRCL_READ};
    assert(srcl_index_query(&ix,&q)==SRCL_COMPATIBLE);
    q.access=SRCL_WRITE; assert(srcl_index_query(&ix,&q)==SRCL_CONFLICT);
    q.object_id=2; assert(srcl_index_query(&ix,&q)==SRCL_CONFLICT);
    q=(struct srcl_request){1,1,3,SRCL_READ};
    assert(srcl_index_query(&ix,&q)==SRCL_COMPATIBLE);
    struct srcl_request bad={1,4,4,SRCL_READ};
    assert(srcl_index_build(&ix,&bad,1)!=0 && ix.count==4);
    assert(srcl_index_query(&ix,&q)==SRCL_COMPATIBLE);
    assert(srcl_index_query(&ix,&bad)==SRCL_INVALID);
    assert(srcl_index_build(&ix,NULL,0)==0);
    assert(srcl_index_query(&ix,&q)==SRCL_COMPATIBLE);
    printf("PASS: %u deterministic differential queries plus boundaries; entry=%zu bytes\n",
           cases,sizeof(struct srcl_index_entry));
    return 0;
}
