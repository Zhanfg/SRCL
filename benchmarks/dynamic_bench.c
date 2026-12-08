/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#include "srcl/dynamic_index.h"
#include "srcl/index.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
static uint32_t state=0x76543210;
static uint32_t rnd(void) {state^=state<<13;state^=state>>17;state^=state<<5;return state;}
static struct srcl_request gen(void)
{
    uint64_t obj=1+rnd()%16,b=rnd()%65536,e=b+1+rnd()%64;
    return (struct srcl_request){obj,b,e,(enum srcl_access)(1+rnd()%2)};
}
static uint64_t ns(void)
{
    struct timespec t; assert(clock_gettime(CLOCK_MONOTONIC,&t)==0);
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
enum { STEPS=4000,TRIALS=3 };
struct event {size_t slot;struct srcl_request replace,query;};
int main(void)
{
    size_t sizes[]={16,128,1024,4096};
    puts("n,trial,steps,linear_ns_per_step,snapshot_ns_per_step,dynamic_ns_per_step,dynamic_node_bytes,conflicts");
    for(size_t si=0;si<sizeof(sizes)/sizeof(*sizes);++si) {
        size_t n=sizes[si];
        struct srcl_request *initial=malloc(n*sizeof(*initial)),*r=malloc(n*sizeof(*r));
        struct srcl_index_entry *s=malloc(n*sizeof(*s));
        struct srcl_dyn_node *d=calloc(n,sizeof(*d));
        struct event *ev=malloc(STEPS*sizeof(*ev));
        unsigned char *expected=malloc(STEPS);
        assert(initial && r && s && d && ev && expected);
        for(size_t i=0;i<n;++i) initial[i]=gen();
        for(size_t i=0;i<STEPS;++i) ev[i]=(struct event){rnd()%n,gen(),gen()};
        for(unsigned t=0;t<TRIALS;++t) {
            uint64_t times[3],hits=0;
            for(unsigned mode=0;mode<3;++mode) {
                struct srcl_index ix; struct srcl_dyn dx;
                memcpy(r,initial,n*sizeof(*r));
                assert(srcl_index_init(&ix,s,n)==0);
                assert(srcl_dyn_init(&dx,d,n)==0);
                if(mode==2) for(size_t i=0;i<n;++i)
                    assert(srcl_dyn_insert(&dx,&r[i],i)==0);
                uint64_t start=ns();
                for(size_t k=0;k<STEPS;++k) {
                    const struct event *e=&ev[k];size_t j=e->slot;
                    if(mode==2) assert(srcl_dyn_remove(&dx,r[j].object_id,r[j].begin,j)==0);
                    r[j]=e->replace;
                    int hit=0;
                    if(mode==0) {
                        for(size_t i=0;i<n;++i)
                            if(srcl_classify(&r[i],&e->query)==SRCL_CONFLICT) {hit=1;break;}
                        expected[k]=(unsigned char)hit;
                    } else if(mode==1) {
                        assert(srcl_index_build(&ix,r,n)==0);
                        hit=srcl_index_query(&ix,&e->query)==SRCL_CONFLICT;
                    } else {
                        assert(srcl_dyn_insert(&dx,&r[j],j)==0);
                        hit=srcl_dyn_query(&dx,&e->query)==SRCL_CONFLICT;
                    }
                    assert(hit==expected[k]);
                    if(mode==2) hits+=hit;
                }
                times[mode]=ns()-start;
                if(mode==2) assert(srcl_dyn_check(&dx));
            }
            printf("%zu,%u,%d,%.2f,%.2f,%.2f,%zu,%llu\n",n,t,STEPS,
                   (double)times[0]/STEPS,(double)times[1]/STEPS,(double)times[2]/STEPS,
                   sizeof(*d),(unsigned long long)hits);
        }
        free(initial);free(r);free(s);free(d);free(ev);free(expected);
    }
    return 0;
}
