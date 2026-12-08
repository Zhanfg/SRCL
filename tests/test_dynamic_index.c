/* SPDX-License-Identifier: GPL-2.0-only */
#include "srcl/dynamic_index.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
static uint32_t state=0x2468ace1;
static uint32_t rnd(void) { state^=state<<13;state^=state>>17;state^=state<<5;return state; }
static struct srcl_request gen(void)
{
    uint64_t obj=1+rnd()%7,b=rnd()%64,e=b+1+rnd()%128;
    return (struct srcl_request){obj,b,e,(enum srcl_access)(1+rnd()%2)};
}
enum { N=128 };
int main(void)
{
    struct srcl_dyn_node nodes[N]={0};
    struct srcl_dyn d;
    struct srcl_request r[N];
    unsigned active[N]={0},changes=0,queries=0;
    assert(srcl_dyn_init(&d,nodes,N)==0 && srcl_dyn_check(&d));
    for(unsigned step=0;step<20000;++step) {
        unsigned slot=rnd()%N;
        if(active[slot]) {
            assert(srcl_dyn_remove(&d,r[slot].object_id,r[slot].begin,slot)==0);
            assert(srcl_dyn_remove(&d,r[slot].object_id,r[slot].begin,slot)==ENOENT);
            active[slot]=0;
        } else {
            r[slot]=gen(); assert(srcl_dyn_insert(&d,&r[slot],slot)==0);
            assert(srcl_dyn_insert(&d,&r[slot],slot)==EEXIST);
            active[slot]=1;
        }
        ++changes;
        assert(srcl_dyn_check(&d));
        for(unsigned k=0;k<16;++k) {
            struct srcl_request q=gen();
            enum srcl_relation expected=SRCL_COMPATIBLE;
            for(unsigned j=0;j<N;++j)
                if(active[j] && srcl_classify(&r[j],&q)==SRCL_CONFLICT)
                    expected=SRCL_CONFLICT;
            assert(srcl_dyn_query(&d,&q)==expected); ++queries;
        }
    }
    for(unsigned j=0;j<N;++j)
        if(active[j]) assert(srcl_dyn_remove(&d,r[j].object_id,r[j].begin,j)==0);
    assert(!d.count && srcl_dyn_check(&d));
    for(unsigned j=0;j<N;++j) {
        struct srcl_request x={1,j,j+1,SRCL_WRITE};
        assert(srcl_dyn_insert(&d,&x,j)==0 && srcl_dyn_check(&d));
    }
    struct srcl_request edge={2,UINT64_MAX-1,UINT64_MAX,SRCL_WRITE};
    assert(srcl_dyn_insert(&d,&edge,N)==ENOSPC);
    for(unsigned j=0;j<N;++j)
        assert(srcl_dyn_remove(&d,1,j,j)==0 && srcl_dyn_check(&d));
    assert(srcl_dyn_insert(&d,&edge,0)==0);
    assert(srcl_dyn_query(&d,&edge)==SRCL_CONFLICT);
    struct srcl_request x={2,0,UINT64_MAX-1,SRCL_READ};
    assert(srcl_dyn_query(&d,&x)==SRCL_COMPATIBLE);
    x.begin=x.end; assert(srcl_dyn_insert(&d,&x,1)==EINVAL);
    assert(srcl_dyn_query(&d,&x)==SRCL_INVALID);
    printf("PASS: %u mutations, %u differential queries; node=%zu bytes\n",
           changes,queries,sizeof(*nodes));
    return 0;
}
