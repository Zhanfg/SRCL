/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/adaptive.h"
#include <errno.h>
#include <string.h>

int srcl_adaptive_init(struct srcl_adaptive *a,size_t low,size_t high)
{
    if(!a || low>=high || high>SRCL_ADAPTIVE_CAPACITY) return EINVAL;
    memset(a,0,sizeof(*a));
    a->low=low; a->high=high;
    pthread_mutexattr_t attr;
    int e=pthread_mutexattr_init(&attr);
    if(e) return e;
    if(!(e=pthread_mutexattr_setpshared(&attr,PTHREAD_PROCESS_SHARED)) &&
       !(e=pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST)))
        e=pthread_mutex_init(&a->guard,&attr);
    pthread_mutexattr_destroy(&attr);
    return e;
}
int srcl_adaptive_destroy(struct srcl_adaptive *a)
{
    return a?pthread_mutex_destroy(&a->guard):EINVAL;
}
static enum srcl_result enter(struct srcl_adaptive *a)
{
    int e=pthread_mutex_trylock(&a->guard);
    if(e==EBUSY) return SRCL_BUSY;
    if(e==EOWNERDEAD) {
        a->poisoned=1;
        pthread_mutex_consistent(&a->guard);
        pthread_mutex_unlock(&a->guard);
        return SRCL_BROKEN;
    }
    if(e) return SRCL_BROKEN;
    if(a->poisoned) {
        pthread_mutex_unlock(&a->guard);
        return SRCL_BROKEN;
    }
    return SRCL_OK;
}
static enum srcl_result leave(struct srcl_adaptive *a,enum srcl_result s)
{
    return pthread_mutex_unlock(&a->guard)?SRCL_BROKEN:s;
}
static enum srcl_result broken(struct srcl_adaptive *a)
{
    a->poisoned=1;
    return leave(a,SRCL_BROKEN);
}
/* Reconstruct process-local view; only integer metadata is persisted. */
static struct srcl_dyn view(struct srcl_adaptive *a)
{
    return (struct srcl_dyn){a->nodes,a->root,a->free_head,a->indexed,SRCL_ADAPTIVE_CAPACITY};
}
static void save(struct srcl_adaptive *a,const struct srcl_dyn *d)
{
    a->root=d->root; a->free_head=d->free_head; a->indexed=d->count;
}
static uint64_t tag(unsigned c,size_t i)
{
    return (uint64_t)c*SRCL_RANGES+i;
}
static int promote(struct srcl_adaptive *a)
{
    struct srcl_dyn d;
    if(srcl_dyn_init(&d,a->nodes,SRCL_ADAPTIVE_CAPACITY)) return -1;
    for(unsigned c=0;c<SRCL_ADAPTIVE_CLIENTS;++c)
        for(size_t i=0;i<a->slots[c].count;++i)
            if(srcl_dyn_insert(&d,&a->slots[c].ranges[i],tag(c,i))) return -1;
    if(d.count!=a->active) return -1;
    save(a,&d); a->mode=SRCL_TREE; ++a->promotions;
    return 0;
}
static int conflicts(struct srcl_adaptive *a,const struct srcl_request *r,size_t n)
{
    if(a->mode==SRCL_TREE) {
        struct srcl_dyn d=view(a);
        for(size_t i=0;i<n;++i)
            if(srcl_dyn_query(&d,r+i)!=SRCL_COMPATIBLE) return 1;
    } else {
        for(unsigned c=0;c<SRCL_ADAPTIVE_CLIENTS;++c)
            for(size_t j=0;j<a->slots[c].count;++j)
                for(size_t i=0;i<n;++i)
                    if(srcl_classify(r+i,&a->slots[c].ranges[j])!=SRCL_COMPATIBLE) return 1;
    }
    return 0;
}
enum srcl_result srcl_adaptive_admit(struct srcl_adaptive *a,unsigned client,
                                     const struct srcl_request *r,size_t n)
{
    struct srcl_request local[SRCL_RANGES];
    if(!a || !r || client>=SRCL_ADAPTIVE_CLIENTS || !n || n>SRCL_RANGES) return SRCL_BAD;
    memcpy(local,r,n*sizeof(*r));
    for(size_t i=0;i<n;++i)
        if(srcl_classify(local+i,local+i)==SRCL_INVALID) return SRCL_BAD;
    enum srcl_result s=enter(a);
    if(s!=SRCL_OK) return s;
    struct srcl_slot *slot=&a->slots[client];
    if(slot->count) return leave(a,SRCL_BAD);
    if(conflicts(a,local,n)) return leave(a,SRCL_DENIED);
    if(a->mode==SRCL_TREE) {
        struct srcl_dyn d=view(a);
        for(size_t i=0;i<n;++i)
            if(srcl_dyn_insert(&d,local+i,tag(client,i))) return broken(a);
        save(a,&d);
    }
    memcpy(slot->ranges,local,n*sizeof(*local));
    slot->count=n; a->active+=n;
    if(a->mode==SRCL_SCAN && a->active>=a->high && promote(a)) return broken(a);
    return leave(a,SRCL_OK);
}
enum srcl_result srcl_adaptive_release(struct srcl_adaptive *a,unsigned client)
{
    if(!a || client>=SRCL_ADAPTIVE_CLIENTS) return SRCL_BAD;
    enum srcl_result s=enter(a);
    if(s!=SRCL_OK) return s;
    struct srcl_slot *slot=&a->slots[client];
    if(!slot->count) return leave(a,SRCL_BAD);
    if(a->mode==SRCL_TREE) {
        struct srcl_dyn d=view(a);
        for(size_t i=0;i<slot->count;++i) {
            struct srcl_request *r=&slot->ranges[i];
            if(srcl_dyn_remove(&d,r->object_id,r->begin,tag(client,i))) return broken(a);
        }
        save(a,&d);
    }
    a->active-=slot->count; slot->count=0;
    if(a->mode==SRCL_TREE && a->active<=a->low) {
        a->mode=SRCL_SCAN; a->indexed=0; ++a->demotions;
    }
    return leave(a,SRCL_OK);
}
enum srcl_result srcl_adaptive_stats(struct srcl_adaptive *a,struct srcl_adaptive_stats *out)
{
    if(!a || !out) return SRCL_BAD;
    enum srcl_result s=enter(a);
    if(s!=SRCL_OK) return s;
    *out=(struct srcl_adaptive_stats){a->mode,a->active,a->promotions,a->demotions};
    return leave(a,SRCL_OK);
}
