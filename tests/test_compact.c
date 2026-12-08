/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/compact.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sched.h>
#include <fcntl.h>
static uint32_t rng=0x27182818;
static uint32_t rnd(void) {rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint64_t obj(unsigned shard) {
    for(uint64_t i=1;;++i) if(srcl_part_shard_for(i)==shard) return i;
}
static void audit(struct srcl_compact *p,struct srcl_slot *ref)
{
    unsigned seen[SRCL_COMPACT_CAPACITY]={0};
    for(unsigned s=0;s<SRCL_PART_SHARDS;++s) {
        struct srcl_compact_shard *a=&p->shards[s];
        uint64_t last=0,begin=0,max_end=0,max_write=0;
        assert(a->count<=SRCL_COMPACT_CAPACITY);
        assert(a->sorted?a->count>p->low:a->count<p->high);
        for(size_t i=0;i<a->count;++i) {
            unsigned id=a->refs[i], c=id/SRCL_RANGES,k=id%SRCL_RANGES;
            assert(id<SRCL_COMPACT_CAPACITY && !seen[id]++);
            assert(k<ref[c].count);
            struct srcl_compact_record *v=&p->records[id];
            struct srcl_request *r=&ref[c].ranges[k];
            assert(v->request.object_id==r->object_id && v->request.begin==r->begin &&
                   v->request.end==r->end && v->request.access==r->access);
            assert(srcl_part_shard_for(r->object_id)==s);
            if(a->sorted) {
                assert(r->object_id>=last);
                if(r->object_id==last) assert(r->begin>=begin);
                else max_end=max_write=0;
                last=r->object_id;begin=r->begin;
                if(r->end>max_end) max_end=r->end;
                if(r->access==SRCL_WRITE && r->end>max_write) max_write=r->end;
                assert(v->max_end==max_end && v->max_write_end==max_write);
            }
        }
    }
    for(unsigned c=0;c<SRCL_PART_CLIENTS;++c) {
        unsigned mask=0;
        for(size_t k=0;k<ref[c].count;++k)
            mask|=1u<<srcl_part_shard_for(ref[c].ranges[k].object_id);
        assert(p->clients[c].mask==mask);
        for(unsigned k=0;k<SRCL_RANGES;++k)
            assert(seen[c*SRCL_RANGES+k]==(unsigned)(k<ref[c].count));
    }
}
static void differential(void)
{
    struct srcl_compact *p=malloc(sizeof(*p));assert(p && !srcl_compact_init(p,3,8));
    struct srcl_slot ref[SRCL_PART_CLIENTS]={0};
    unsigned accepted=0,denied=0;
    for(unsigned t=0;t<40000;++t) {
        unsigned c=rnd()%SRCL_PART_CLIENTS;
        if(t%1000>=750 || ref[c].count) {
            assert(srcl_compact_release(p,c)==(ref[c].count?SRCL_OK:SRCL_BAD));
            ref[c].count=0;
        } else {
            struct srcl_request r[SRCL_RANGES];size_t n=1+rnd()%SRCL_RANGES;
            int hit=0;
            for(size_t i=0;i<n;++i) {
                uint64_t b=rnd()%512;
                r[i]=(struct srcl_request){1+rnd()%16,b,b+1+rnd()%16,(enum srcl_access)(1+rnd()%2)};
                for(unsigned j=0;j<SRCL_PART_CLIENTS;++j)
                    for(size_t k=0;k<ref[j].count;++k)
                        if(srcl_classify(r+i,&ref[j].ranges[k])==SRCL_CONFLICT) hit=1;
            }
            assert(srcl_compact_admit(p,c,r,n)==(hit?SRCL_DENIED:SRCL_OK));
            if(!hit) {
                for(size_t i=0;i<n;++i) ref[c].ranges[i]=r[i];
                ref[c].count=n;++accepted;
            } else ++denied;
        }
        audit(p,ref);
    }
    for(unsigned c=0;c<SRCL_PART_CLIENTS;++c) if(ref[c].count) {
        assert(srcl_compact_release(p,c)==SRCL_OK);ref[c].count=0;
    }
    audit(p,ref);
    uint64_t up=0,down=0;
    for(unsigned s=0;s<SRCL_PART_SHARDS;++s) {
        up+=p->shards[s].promotions;down+=p->shards[s].demotions;
    }
    assert(up>0 && up==down);
    /* Worst-case skew: all 512 entries in one shard, including identical starts. */
    struct srcl_request same[SRCL_RANGES];
    for(unsigned i=0;i<SRCL_RANGES;++i) same[i]=(struct srcl_request){obj(0),0,UINT64_MAX,SRCL_READ};
    for(unsigned c=0;c<SRCL_PART_CLIENTS;++c) {
        assert(srcl_compact_admit(p,c,same,SRCL_RANGES)==SRCL_OK);
        ref[c].count=SRCL_RANGES;
        for(unsigned i=0;i<SRCL_RANGES;++i) ref[c].ranges[i]=same[i];
    }
    audit(p,ref);assert(p->shards[0].count==SRCL_COMPACT_CAPACITY);
    for(unsigned c=0;c<SRCL_PART_CLIENTS;++c) {
        assert(srcl_compact_release(p,c)==SRCL_OK);ref[c].count=0;
    }
    audit(p,ref);
    printf("PASS: 40000 compact differential transitions; accepted=%u denied=%u promotions=%llu demotions=%llu; full skew=512; compact_bytes=%zu baseline_bytes=%zu\n",
           accepted,denied,(unsigned long long)up,(unsigned long long)down,sizeof(*p),sizeof(struct srcl_partitioned));
    assert(!srcl_compact_destroy(p));free(p);
}
static void multiprocess(void)
{
    char path[]="/tmp/srcl-compact-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);unlink(path);
    size_t bytes=sizeof(struct srcl_compact);
    assert(!ftruncate(fd,(off_t)bytes));
    struct srcl_compact *p=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(p!=MAP_FAILED && !srcl_compact_init(p,1,2));
    unsigned *counter=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(counter!=MAP_FAILED);*counter=0;
    struct srcl_request a={obj(0),0,1,SRCL_WRITE},b={obj(1),0,1,SRCL_WRITE};
    /* A second range on shard 0 causes promotion; shard 1 remains in scan mode. */
    struct srcl_request batch[]={a,b,{a.object_id,2,3,SRCL_WRITE}};
    assert(!pthread_mutex_lock(&p->shards[1].guard));
    assert(srcl_compact_admit(p,0,batch,3)==SRCL_BUSY);
    assert(srcl_compact_release(p,0)==SRCL_BAD);
    assert(srcl_compact_admit(p,1,&a,1)==SRCL_OK);
    assert(srcl_compact_release(p,1)==SRCL_OK);
    assert(!pthread_mutex_unlock(&p->shards[1].guard));
    assert(srcl_compact_admit(p,0,batch,3)==SRCL_OK);
    assert(p->shards[0].sorted && !p->shards[1].sorted);
    assert(srcl_compact_admit(p,1,&a,1)==SRCL_DENIED);
    assert(srcl_compact_release(p,0)==SRCL_OK);
    for(unsigned c=0;c<8;++c) {
        pid_t id=fork();assert(id>=0);
        if(!id) {
            struct srcl_compact *v=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
            assert(v!=MAP_FAILED && v!=p && !munmap(p,bytes));
            struct srcl_request pair[3]={a,b,batch[2]};
            if(c%2) {pair[0]=b;pair[1]=a;}
            for(unsigned i=0;i<1000;++i) {
                enum srcl_result s;
                while((s=srcl_compact_admit(v,c,pair,3))!=SRCL_OK) {
                    assert(s==SRCL_BUSY || s==SRCL_DENIED);sched_yield();
                }
                ++*counter;
                while((s=srcl_compact_release(v,c))!=SRCL_OK) {assert(s==SRCL_BUSY);sched_yield();}
            }
            _exit(0);
        }
    }
    int status;
    for(unsigned c=0;c<8;++c) assert(wait(&status)>0 && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(*counter==8000);
    for(unsigned s=0;s<SRCL_PART_SHARDS;++s) assert(!p->shards[s].count && !p->shards[s].sorted);
    pid_t id=fork();assert(id>=0);
    if(!id) {assert(!pthread_mutex_lock(&p->shards[1].guard));_exit(0);}
    assert(waitpid(id,&status,0)==id && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(srcl_compact_admit(p,0,batch,3)==SRCL_BROKEN);
    assert(srcl_compact_admit(p,1,&a,1)==SRCL_BROKEN);
    assert(!srcl_compact_destroy(p));munmap(p,bytes);munmap(counter,4096);close(fd);
    puts("PASS: 8000 compact multiprocess grants, distinct mappings, independent modes and owner death");
}
int main(void) {differential();multiprocess();return 0;}
