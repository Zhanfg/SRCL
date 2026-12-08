/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#include "srcl/index.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <assert.h>
static uint32_t rng=0x31415926;
static uint32_t next(void) { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
static uint64_t ns(void) {
    struct timespec t;
    assert(clock_gettime(CLOCK_MONOTONIC,&t)==0);
    return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;
}
static enum srcl_relation scan(const struct srcl_request *r,size_t n,
                               const struct srcl_request *q) {
    for(size_t i=0;i<n;++i)
        if(srcl_classify(r+i,q)==SRCL_CONFLICT) return SRCL_CONFLICT;
    return SRCL_COMPATIBLE;
}
enum { Q=20000, REBUILD=100, TRIALS=3 };
int main(void) {
    puts("n,objects,trial,query_count,linear_ns_per_query,index_ns_per_query,build_ns_per_snapshot,entry_bytes,conflicts");
    size_t sizes[]={16,128,1024,4096};
    for(size_t s=0;s<sizeof(sizes)/sizeof(sizes[0]);++s) {
        size_t n=sizes[s];
        struct srcl_request *r=malloc(n*sizeof(*r)),*q=malloc(Q*sizeof(*q));
        struct srcl_index_entry *e=malloc(n*sizeof(*e));
        assert(r && q && e);
        struct srcl_index ix; assert(srcl_index_init(&ix,e,n)==0);
        for(unsigned objects=1;objects<=16;objects*=16) {
            for(size_t i=0;i<n;++i) {
                uint64_t b=next()%65536;
                r[i]=(struct srcl_request){1+next()%objects,b,b+1+next()%64,
                    (enum srcl_access)(1+next()%2)};
            }
            for(size_t i=0;i<Q;++i) {
                uint64_t b=next()%65536;
                q[i]=(struct srcl_request){1+next()%objects,b,b+1+next()%64,
                    (enum srcl_access)(1+next()%2)};
            }
            assert(srcl_index_build(&ix,r,n)==0);
            for(size_t i=0;i<Q;++i)
                assert(scan(r,n,&q[i])==srcl_index_query(&ix,&q[i]));
            for(unsigned t=0;t<TRIALS;++t) {
                uint64_t start=ns(), l=0,k=0;
                for(size_t i=0;i<Q;++i) l+=scan(r,n,&q[i])==SRCL_CONFLICT;
                uint64_t lt=ns()-start; start=ns();
                for(size_t i=0;i<Q;++i) k+=srcl_index_query(&ix,&q[i])==SRCL_CONFLICT;
                uint64_t it=ns()-start; start=ns();
                for(unsigned i=0;i<REBUILD;++i) assert(srcl_index_build(&ix,r,n)==0);
                uint64_t bt=ns()-start;
                assert(l==k);
                printf("%zu,%u,%u,%d,%.2f,%.2f,%.2f,%zu,%llu\n",n,objects,t,Q,
                    (double)lt/Q,(double)it/Q,(double)bt/REBUILD,sizeof(*e),
                    (unsigned long long)l);
            }
        }
        free(r);free(q);free(e);
    }
    return 0;
}
