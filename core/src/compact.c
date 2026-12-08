/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/compact.h"
#include <errno.h>
#include <string.h>
#define BIT(i) (1u<<(i))
_Static_assert(SRCL_COMPACT_CAPACITY<=UINT16_MAX,"slot references");
_Static_assert(SRCL_PART_SHARDS < sizeof(unsigned)*8,"shard mask");
static pthread_mutex_t *lock_at(struct srcl_compact *p,unsigned i)
{
    return i<SRCL_PART_CLIENTS?&p->clients[i].guard:
                               &p->shards[i-SRCL_PART_CLIENTS].guard;
}
int srcl_compact_init(struct srcl_compact *p,size_t low,size_t high)
{
    if(!p || low>=high || high>SRCL_COMPACT_CAPACITY) return EINVAL;
    memset(p,0,sizeof(*p));atomic_init(&p->poisoned,0);p->low=low;p->high=high;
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
int srcl_compact_destroy(struct srcl_compact *p)
{
    if(!p) return EINVAL;
    int error=0;
    for(unsigned i=0;i<SRCL_PART_CLIENTS+SRCL_PART_SHARDS;++i) {
        int e=pthread_mutex_destroy(lock_at(p,i));
        if(e && !error) error=e;
    }
    return error;
}
static void poison(struct srcl_compact *p)
{
    atomic_store_explicit(&p->poisoned,1,memory_order_release);
}
static int poisoned(struct srcl_compact *p)
{
    return atomic_load_explicit(&p->poisoned,memory_order_acquire)!=0;
}
static enum srcl_result take(struct srcl_compact *p,pthread_mutex_t *m)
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
static enum srcl_result drop(struct srcl_compact *p,pthread_mutex_t *m,
                             enum srcl_result s)
{
    if(pthread_mutex_unlock(m)) {poison(p);return SRCL_BROKEN;}
    return s;
}
static enum srcl_result finish(struct srcl_compact *p,unsigned client,
                               unsigned held,enum srcl_result s)
{
    for(unsigned i=SRCL_PART_SHARDS;i>0;--i)
        if(held&BIT(i-1)) s=drop(p,&p->shards[i-1].guard,s);
    return drop(p,&p->clients[client].guard,s);
}
static enum srcl_result take_shards(struct srcl_compact *p,unsigned mask,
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
/* Key order is independent of mapping address. */
static int before(struct srcl_compact *p,uint16_t a,uint16_t b)
{
    const struct srcl_request *x=&p->records[a].request,*y=&p->records[b].request;
    if(x->object_id!=y->object_id) return x->object_id<y->object_id;
    if(x->begin!=y->begin) return x->begin<y->begin;
    return a<b;
}
static void refresh(struct srcl_compact *p,struct srcl_compact_shard *s)
{
    uint64_t obj=0,end=0,writes=0;
    for(size_t i=0;i<s->count;++i) {
        struct srcl_compact_record *v=&p->records[s->refs[i]];
        if(v->request.object_id!=obj) {obj=v->request.object_id;end=writes=0;}
        if(v->request.end>end) end=v->request.end;
        if(v->request.access==SRCL_WRITE && v->request.end>writes) writes=v->request.end;
        v->max_end=end;v->max_write_end=writes;
    }
}
static void insert_ref(struct srcl_compact *p,struct srcl_compact_shard *s,uint16_t id)
{
    size_t pos=s->count;
    if(s->sorted) {
        size_t lo=0,hi=pos;
        while(lo<hi) {
            size_t mid=lo+(hi-lo)/2;
            if(before(p,s->refs[mid],id)) lo=mid+1;else hi=mid;
        }
        pos=lo;
        memmove(s->refs+pos+1,s->refs+pos,(s->count-pos)*sizeof(*s->refs));
    }
    s->refs[pos]=id;++s->count;
}
static void update_mode(struct srcl_compact *p,struct srcl_compact_shard *s)
{
    if(!s->sorted && s->count>=p->high) {
        for(size_t i=1;i<s->count;++i) {
            uint16_t x=s->refs[i];size_t j=i;
            while(j && before(p,x,s->refs[j-1])) {s->refs[j]=s->refs[j-1];--j;}
            s->refs[j]=x;
        }
        s->sorted=1;++s->promotions;
    } else if(s->sorted && s->count<=p->low) {
        s->sorted=0;++s->demotions;
    }
    if(s->sorted) refresh(p,s);
}
static int conflict(struct srcl_compact *p,struct srcl_compact_shard *s,const struct srcl_request *r)
{
    if(!s->sorted) {
        for(size_t i=0;i<s->count;++i)
            if(srcl_classify(r,&p->records[s->refs[i]].request)!=SRCL_COMPATIBLE) return 1;
        return 0;
    }
    size_t lo=0,hi=s->count;
    while(lo<hi) {
        size_t mid=lo+(hi-lo)/2;
        const struct srcl_request *x=&p->records[s->refs[mid]].request;
        if(x->object_id<r->object_id ||
           (x->object_id==r->object_id && x->begin<r->end)) lo=mid+1;
        else hi=mid;
    }
    if(!lo) return 0;
    const struct srcl_compact_record *v=&p->records[s->refs[lo-1]];
    if(v->request.object_id!=r->object_id) return 0;
    return (r->access==SRCL_READ?v->max_write_end:v->max_end)>r->begin;
}
enum srcl_result srcl_compact_admit(struct srcl_compact *p,unsigned c,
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
        struct srcl_compact_shard *a=&p->shards[j];
        if(a->count>SRCL_PART_CAPACITY || need[j]>SRCL_PART_CAPACITY-a->count) {
            poison(p);return finish(p,c,held,SRCL_BROKEN);
        }
        for(size_t i=0;i<n;++i)
            if(where[i]==j && conflict(p,a,local+i))
                return finish(p,c,held,SRCL_DENIED);
    }
    for(size_t i=0;i<n;++i) {
        struct srcl_compact_shard *a=&p->shards[where[i]];
        uint16_t id=(uint16_t)(c*SRCL_RANGES+i);
        p->records[id]=(struct srcl_compact_record){.request=local[i]};
        insert_ref(p,a,id);
    }
    for(unsigned j=0;j<SRCL_PART_SHARDS;++j) if(need[j]) update_mode(p,&p->shards[j]);
    p->clients[c].mask=mask;
    return finish(p,c,held,SRCL_OK);
}
enum srcl_result srcl_compact_release(struct srcl_compact *p,unsigned c)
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
        struct srcl_compact_shard *a=&p->shards[j];
        size_t keep=0;
        for(size_t k=0;k<a->count;++k)
            if((unsigned)a->refs[k]/SRCL_RANGES!=c) a->refs[keep++]=a->refs[k];
        a->count=keep;
        update_mode(p,a);
    }
    p->clients[c].mask=0;
    return finish(p,c,held,SRCL_OK);
}
