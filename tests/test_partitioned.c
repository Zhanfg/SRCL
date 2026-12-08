/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/partitioned.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sched.h>
static uint32_t seed=0x91734562;
static uint32_t rnd(void) {seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static uint64_t object_for(unsigned shard)
{
    for(uint64_t i=1;;++i) if(srcl_part_shard_for(i)==shard) return i;
}
static void differential(void)
{
    struct srcl_partitioned *p=malloc(sizeof(*p));assert(p && !srcl_part_init(p));
    struct srcl_slot ref[SRCL_PART_CLIENTS]={0};
    unsigned accepted=0,rejected=0;
    for(unsigned t=0;t<30000;++t) {
        unsigned c=rnd()%SRCL_PART_CLIENTS;
        if(ref[c].count || t%1000>=800) {
            assert(srcl_part_release(p,c)==(ref[c].count?SRCL_OK:SRCL_BAD));
            ref[c].count=0;
        } else {
            struct srcl_request r[SRCL_RANGES];size_t n=1+rnd()%SRCL_RANGES;
            int conflict=0;
            for(size_t i=0;i<n;++i) {
                uint64_t b=rnd()%512;
                r[i]=(struct srcl_request){1+rnd()%16,b,b+1+rnd()%16,(enum srcl_access)(1+rnd()%2)};
                for(unsigned j=0;j<SRCL_PART_CLIENTS;++j)
                    for(size_t k=0;k<ref[j].count;++k)
                        if(srcl_classify(r+i,&ref[j].ranges[k])==SRCL_CONFLICT) conflict=1;
            }
            assert(srcl_part_admit(p,c,r,n)==(conflict?SRCL_DENIED:SRCL_OK));
            if(!conflict) {
                ref[c].count=n;
                for(size_t i=0;i<n;++i) ref[c].ranges[i]=r[i];
                ++accepted;
            } else ++rejected;
        }
        size_t expected=0,observed=0;
        for(unsigned j=0;j<SRCL_PART_CLIENTS;++j) {
            unsigned mask=0;
            for(size_t i=0;i<ref[j].count;++i) mask|=1u<<srcl_part_shard_for(ref[j].ranges[i].object_id);
            assert(p->clients[j].mask==mask);expected+=ref[j].count;
        }
        for(unsigned j=0;j<SRCL_PART_SHARDS;++j) {
            observed+=p->shards[j].count;
            for(size_t i=0;i<p->shards[j].count;++i) {
                struct srcl_part_entry *e=&p->shards[j].entries[i];
                assert(srcl_part_shard_for(e->request.object_id)==j && e->client<SRCL_PART_CLIENTS);
                int found=0;
                for(size_t k=0;k<ref[e->client].count;++k) {
                    struct srcl_request *r=&ref[e->client].ranges[k];
                    if(r->object_id==e->request.object_id && r->begin==e->request.begin &&
                       r->end==e->request.end && r->access==e->request.access) found=1;
                }
                assert(found);
            }
        }
        assert(observed==expected);
    }
    for(unsigned c=0;c<SRCL_PART_CLIENTS;++c)
        if(ref[c].count) assert(srcl_part_release(p,c)==SRCL_OK);
    assert(!srcl_part_destroy(p));free(p);
    printf("PASS: 30000 partitioned differential transitions; accepted=%u rejected=%u\n",accepted,rejected);
}
static void multiprocess(void)
{
    struct srcl_partitioned *p=mmap(NULL,sizeof(*p),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(p!=MAP_FAILED && !srcl_part_init(p));
    struct srcl_request a={object_for(0),0,1,SRCL_WRITE},b={object_for(1),0,1,SRCL_WRITE};
    int ready[2],done[2];assert(!pipe(ready) && !pipe(done));
    pid_t child=fork();assert(child>=0);
    if(!child) {
        close(ready[0]);close(done[1]);
        assert(!pthread_mutex_lock(&p->shards[1].guard));
        assert(write(ready[1],"x",1)==1);
        char c;assert(read(done[0],&c,1)==1);
        assert(!pthread_mutex_unlock(&p->shards[1].guard));_exit(0);
    }
    close(ready[1]);close(done[0]);char ch;
    assert(read(ready[0],&ch,1)==1);
    struct srcl_request batch[]={b,a};
    assert(srcl_part_admit(p,0,batch,2)==SRCL_BUSY);
    assert(srcl_part_release(p,0)==SRCL_BAD);
    assert(srcl_part_admit(p,1,&a,1)==SRCL_OK);
    assert(srcl_part_release(p,1)==SRCL_OK);
    assert(write(done[1],"x",1)==1);
    int status;assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    close(ready[0]);close(done[1]);
    assert(srcl_part_admit(p,0,batch,2)==SRCL_OK);
    assert(srcl_part_admit(p,1,&a,1)==SRCL_DENIED);
    assert(srcl_part_release(p,1)==SRCL_BAD);
    assert(srcl_part_release(p,0)==SRCL_OK);
    unsigned *counter=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(counter!=MAP_FAILED);*counter=0;
    for(unsigned c=0;c<8;++c) {
        pid_t id=fork();assert(id>=0);
        if(!id) {
            struct srcl_request pair[2]={a,b};
            if(c%2) {pair[0]=b;pair[1]=a;}
            for(unsigned i=0;i<1000;++i) {
                enum srcl_result s;
                while((s=srcl_part_admit(p,c,pair,2))!=SRCL_OK) {
                    assert(s==SRCL_BUSY || s==SRCL_DENIED);sched_yield();
                }
                ++*counter;
                while((s=srcl_part_release(p,c))!=SRCL_OK) {assert(s==SRCL_BUSY);sched_yield();}
            }
            _exit(0);
        }
    }
    for(unsigned c=0;c<8;++c) assert(wait(&status)>0 && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(*counter==8000);
    for(unsigned j=0;j<SRCL_PART_SHARDS;++j) assert(!p->shards[j].count);
    child=fork();assert(child>=0);
    if(!child) {assert(!pthread_mutex_lock(&p->shards[1].guard));_exit(0);}
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(srcl_part_admit(p,0,batch,2)==SRCL_BROKEN);
    assert(srcl_part_admit(p,1,&a,1)==SRCL_BROKEN);
    assert(!srcl_part_destroy(p));munmap(counter,4096);munmap(p,sizeof(*p));
    printf("PASS: independent shard progress, busy batch leaves no grant, 8000 reversed-order grants, owner-death detection; shared_bytes=%zu\n",sizeof(*p));
}
int main(void) {differential();multiprocess();return 0;}
