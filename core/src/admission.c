/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/admission.h"
#include <errno.h>
#include <string.h>
int srcl_init(struct srcl_admission *a)
{
    pthread_mutexattr_t attr;
    int e;
    if (!a) return EINVAL;
    memset(a,0,sizeof(*a));
    if ((e=pthread_mutexattr_init(&attr))) return e;
    if (!(e=pthread_mutexattr_setpshared(&attr,PTHREAD_PROCESS_SHARED)) &&
        !(e=pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST)))
        e=pthread_mutex_init(&a->guard,&attr);
    pthread_mutexattr_destroy(&attr);
    return e;
}
int srcl_destroy(struct srcl_admission *a)
{
    return a ? pthread_mutex_destroy(&a->guard) : EINVAL;
}
static enum srcl_result enter(struct srcl_admission *a)
{
    int e=pthread_mutex_trylock(&a->guard);
    if (e==EBUSY) return SRCL_BUSY;
    if (e==EOWNERDEAD) {
        /* No automatic grant recovery: fail closed until quiescent reset. */
        a->poisoned=1;
        pthread_mutex_consistent(&a->guard);
        pthread_mutex_unlock(&a->guard);
        return SRCL_BROKEN;
    }
    if (e) return SRCL_BROKEN;
    if (a->poisoned) {
        pthread_mutex_unlock(&a->guard);
        return SRCL_BROKEN;
    }
    return SRCL_OK;
}
static enum srcl_result leave(struct srcl_admission *a, enum srcl_result r)
{
    return pthread_mutex_unlock(&a->guard) ? SRCL_BROKEN : r;
}
enum srcl_result srcl_try_admit(struct srcl_admission *a,unsigned client,
                               const struct srcl_request *r,size_t n)
{
    struct srcl_request local[SRCL_RANGES];
    if (!a || !r || client>=SRCL_CLIENTS || !n || n>SRCL_RANGES)
        return SRCL_BAD;
    /* The caller must keep its input stable until this copy completes. */
    memcpy(local,r,n*sizeof(*r));
    for (size_t i=0;i<n;++i)
        if (srcl_classify(&local[i],&local[i])==SRCL_INVALID) return SRCL_BAD;
    enum srcl_result status=enter(a);
    if (status!=SRCL_OK) return status;
    if (a->slots[client].count) return leave(a,SRCL_BAD);
    for (unsigned c=0;c<SRCL_CLIENTS;++c)
        for (size_t j=0;j<a->slots[c].count;++j)
            for (size_t i=0;i<n;++i)
                if (srcl_classify(&local[i],&a->slots[c].ranges[j])!=SRCL_COMPATIBLE)
                    return leave(a,SRCL_DENIED);
    memcpy(a->slots[client].ranges,local,n*sizeof(*r));
    a->slots[client].count=n;
    return leave(a,SRCL_OK);
}
enum srcl_result srcl_try_release(struct srcl_admission *a,unsigned client)
{
    if (!a || client>=SRCL_CLIENTS) return SRCL_BAD;
    enum srcl_result status=enter(a);
    if (status!=SRCL_OK) return status;
    if (!a->slots[client].count) return leave(a,SRCL_BAD);
    a->slots[client].count=0;
    return leave(a,SRCL_OK);
}
