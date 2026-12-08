/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/partitioned.h"
#include <errno.h>
#include <string.h>
#define BIT(i) (1u<<(i))
_Static_assert(SRCL_PART_SHARDS < sizeof(unsigned)*8,"shard mask");
unsigned srcl_part_shard_for(uint64_t id)
{
    id ^= id >> 33;
    id *= UINT64_C(0xff51afd7ed558ccd);
    id ^= id >> 33;
    return (unsigned)(id % SRCL_PART_SHARDS);
}
static pthread_mutex_t *lock_at(struct srcl_partitioned *p,unsigned i)
{
    return i<SRCL_PART_CLIENTS?&p->clients[i].guard:
                               &p->shards[i-SRCL_PART_CLIENTS].guard;
}
int srcl_part_init(struct srcl_partitioned *p)
{
    if(!p) return EINVAL;
    memset(p,0,sizeof(*p));atomic_init(&p->poisoned,0);
    if(!atomic_is_lock_free(&p->poisoned)) return ENOTSUP;
    pthread_mutexattr_t attr;
    int e=pthread_mutexattr_init(&attr);
    if(e) return e;
    unsigned i=0;
    if(!(e=pthread_mutexattr_setpshared(&attr,PTHREAD_PROCESS_SHARED)) &&
       !(e=pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST))) {
        for(;i<SRCL_PART_CLIENTS+SRCL_PART_SHARDS;++i)
            if((e=pthread_mutex_init(lock_at(p,i),&attr))) break;
    }
    if(e) while(i) pthread_mutex_destroy(lock_at(p,--i));
    pthread_mutexattr_destroy(&attr);return e;
}
int srcl_part_destroy(struct srcl_partitioned *p)
{
    if(!p) return EINVAL;
    int error=0;
    for(unsigned i=0;i<SRCL_PART_CLIENTS+SRCL_PART_SHARDS;++i) {
        int e=pthread_mutex_destroy(lock_at(p,i));
        if(e && !error) error=e;
    }
    return error;
}
static void poison(struct srcl_partitioned *p)
{
    atomic_store_explicit(&p->poisoned,1,memory_order_release);
}
static int poisoned(struct srcl_partitioned *p)
{
    return atomic_load_explicit(&p->poisoned,memory_order_acquire)!=0;
}
static enum srcl_result take(struct srcl_partitioned *p,pthread_mutex_t *m)
{
    int e=pthread_mutex_trylock(m);
    if(!e) return SRCL_OK;
    if(e==EBUSY) return SRCL_BUSY;
    poison(p);
    if(e==EOWNERDEAD) {
        pthread_mutex_consistent(m);
        pthread_mutex_unlock(m);
    }
    return SRCL_BROKEN;
}
static enum srcl_result drop(struct srcl_partitioned *p,pthread_mutex_t *m,
                             enum srcl_result s)
{
    if(pthread_mutex_unlock(m)) {poison(p);return SRCL_BROKEN;}
    return s;
}
static enum srcl_result finish(struct srcl_partitioned *p,unsigned client,
                               unsigned held,enum srcl_result s)
{
    for(unsigned i=SRCL_PART_SHARDS;i>0;--i)
        if(held&BIT(i-1)) s=drop(p,&p->shards[i-1].guard,s);
    return drop(p,&p->clients[client].guard,s);
}
static enum srcl_result take_shards(struct srcl_partitioned *p,unsigned mask,
                                    unsigned *held)
{
    *held=0;
    for(unsigned i=0;i<SRCL_PART_SHARDS;++i) {
        if(!(mask&BIT(i))) continue;
        enum srcl_result s=take(p,&p->shards[i].guard);
        if(s!=SRCL_OK) return s;
        *held|=BIT(i);
    }
    return poisoned(p)?SRCL_BROKEN:SRCL_OK;
}
enum srcl_result srcl_part_admit(struct srcl_partitioned *p,unsigned c,
                                 const struct srcl_request *r,size_t n)
{
    if(!p || !r || c>=SRCL_PART_CLIENTS || !n || n>SRCL_RANGES) return SRCL_BAD;
    struct srcl_request local[SRCL_RANGES];
    unsigned where[SRCL_RANGES],need[SRCL_PART_SHARDS]={0},mask=0,held=0;
    memcpy(local,r,n*sizeof(*r));
    for(size_t i=0;i<n;++i) {
        if(srcl_classify(local+i,local+i)==SRCL_INVALID) return SRCL_BAD;
        where[i]=srcl_part_shard_for(local[i].object_id);
        ++need[where[i]];mask|=BIT(where[i]);
    }
    if(poisoned(p)) return SRCL_BROKEN;
    enum srcl_result s=take(p,&p->clients[c].guard);
    if(s!=SRCL_OK) return s;
    if(poisoned(p)) return finish(p,c,0,SRCL_BROKEN);
    if(p->clients[c].mask) return finish(p,c,0,SRCL_BAD);
    s=take_shards(p,mask,&held);
    if(s!=SRCL_OK) return finish(p,c,held,s);
    /* Validate every shard before making any visible mutation. */
    for(unsigned j=0;j<SRCL_PART_SHARDS;++j) if(need[j]) {
        struct srcl_part_shard *a=&p->shards[j];
        if(a->count>SRCL_PART_CAPACITY || need[j]>SRCL_PART_CAPACITY-a->count) {
            poison(p);return finish(p,c,held,SRCL_BROKEN);
        }
        for(size_t k=0;k<a->count;++k)
            for(size_t i=0;i<n;++i)
                if(where[i]==j && srcl_classify(local+i,&a->entries[k].request)!=SRCL_COMPATIBLE)
                    return finish(p,c,held,SRCL_DENIED);
    }
    for(size_t i=0;i<n;++i) {
        struct srcl_part_shard *a=&p->shards[where[i]];
        a->entries[a->count++]=(struct srcl_part_entry){local[i],c};
    }
    p->clients[c].mask=mask;
    return finish(p,c,held,SRCL_OK);
}
enum srcl_result srcl_part_release(struct srcl_partitioned *p,unsigned c)
{
    if(!p || c>=SRCL_PART_CLIENTS) return SRCL_BAD;
    if(poisoned(p)) return SRCL_BROKEN;
    enum srcl_result s=take(p,&p->clients[c].guard);
    if(s!=SRCL_OK) return s;
    if(poisoned(p)) return finish(p,c,0,SRCL_BROKEN);
    unsigned mask=p->clients[c].mask,held=0;
    if(!mask) return finish(p,c,0,SRCL_BAD);
    s=take_shards(p,mask,&held);
    if(s!=SRCL_OK) return finish(p,c,held,s);
    for(unsigned j=0;j<SRCL_PART_SHARDS;++j) if(mask&BIT(j)) {
        struct srcl_part_shard *a=&p->shards[j];
        size_t k=0;
        while(k<a->count) {
            if(a->entries[k].client==c) a->entries[k]=a->entries[--a->count];
            else ++k;
        }
    }
    p->clients[c].mask=0;
    return finish(p,c,held,SRCL_OK);
}
