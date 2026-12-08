/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/adaptive.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sched.h>

static uint32_t seed=0x93572468;
static uint32_t rnd(void) { seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed; }
static void send_byte(int fd) { assert(write(fd,"x",1)==1); }
static void recv_byte(int fd) { char c; assert(read(fd,&c,1)==1); }
static void stats(struct srcl_adaptive *a,enum srcl_adaptive_mode m,size_t n)
{
    struct srcl_adaptive_stats s;
    assert(srcl_adaptive_stats(a,&s)==SRCL_OK && s.mode==m && s.active==n);
}
static void different_addresses(void)
{
    char tmp[]="/tmp/srcl-adaptive-XXXXXX";
    int fd=mkstemp(tmp); assert(fd>=0); unlink(tmp);
    size_t bytes=sizeof(struct srcl_adaptive)+4096;
    assert(ftruncate(fd,(off_t)bytes)==0);
    struct srcl_adaptive *a=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(a!=MAP_FAILED && srcl_adaptive_init(a,1,2)==0);
    char *data=(char*)a+sizeof(*a);
    int p[2],q[2]; assert(!pipe(p) && !pipe(q));
    struct srcl_request l={1,0,1,SRCL_WRITE},r={1,1,2,SRCL_WRITE};
    pid_t child=fork();assert(child>=0);
    if(!child) {
        close(p[1]);close(q[0]);
        struct srcl_adaptive *b=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        assert(b!=MAP_FAILED && b!=a);
        assert(munmap(a,bytes)==0);
        char *d=(char*)b+sizeof(*b);
        recv_byte(p[0]);
        assert(srcl_adaptive_admit(b,1,&r,1)==SRCL_OK);
        stats(b,SRCL_TREE,2); d[1]='B';
        send_byte(q[1]);recv_byte(p[0]);
        assert(srcl_adaptive_release(b,1)==SRCL_OK);
        stats(b,SRCL_SCAN,1);send_byte(q[1]);
        assert(munmap(b,bytes)==0);_exit(0);
    }
    close(p[0]);close(q[1]);
    assert(srcl_adaptive_admit(a,0,&l,1)==SRCL_OK);data[0]='A';
    send_byte(p[1]);recv_byte(q[0]);stats(a,SRCL_TREE,2);
    struct srcl_request batch[2]={{1,2,3,SRCL_WRITE},r};
    assert(srcl_adaptive_admit(a,2,batch,2)==SRCL_DENIED);
    assert(srcl_adaptive_release(a,2)==SRCL_BAD);
    assert(srcl_adaptive_admit(a,2,batch,1)==SRCL_OK);
    assert(srcl_adaptive_release(a,2)==SRCL_OK);
    send_byte(p[1]);recv_byte(q[0]);stats(a,SRCL_SCAN,1);
    assert(data[0]=='A' && data[1]=='B');
    assert(srcl_adaptive_admit(a,2,&l,1)==SRCL_DENIED);
    assert(srcl_adaptive_release(a,0)==SRCL_OK);
    int status;assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    close(p[1]);close(q[0]);
    child=fork();assert(child>=0);
    if(!child) {assert(!pthread_mutex_lock(&a->guard));_exit(0);}
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(srcl_adaptive_admit(a,0,&l,1)==SRCL_BROKEN);
    assert(srcl_adaptive_release(a,0)==SRCL_BROKEN);
    assert(!srcl_adaptive_destroy(a));munmap(a,bytes);close(fd);
}
static void differential(void)
{
    struct srcl_adaptive *a=malloc(sizeof(*a));assert(a);
    assert(!srcl_adaptive_init(a,20,40));
    struct srcl_slot ref[SRCL_ADAPTIVE_CLIENTS]={0};
    unsigned admitted=0,denied=0;
    for(unsigned t=0;t<50000;++t) {
        unsigned c=rnd()%SRCL_ADAPTIVE_CLIENTS;
        if(t%1000>=800 || ref[c].count) {
            enum srcl_result want=ref[c].count?SRCL_OK:SRCL_BAD;
            assert(srcl_adaptive_release(a,c)==want);ref[c].count=0;
        } else {
            struct srcl_request r[SRCL_RANGES];
            size_t n=1+rnd()%SRCL_RANGES;
            for(size_t i=0;i<n;++i) {
                uint64_t b=rnd()%512;
                r[i]=(struct srcl_request){1+rnd()%16,b,b+1+rnd()%16,(enum srcl_access)(1+rnd()%2)};
            }
            int hit=0;
            for(unsigned j=0;j<SRCL_ADAPTIVE_CLIENTS;++j)
                for(size_t k=0;k<ref[j].count;++k)
                    for(size_t i=0;i<n;++i)
                        if(srcl_classify(r+i,&ref[j].ranges[k])==SRCL_CONFLICT) hit=1;
            assert(srcl_adaptive_admit(a,c,r,n)==(hit?SRCL_DENIED:SRCL_OK));
            if(!hit) {
                for(size_t i=0;i<n;++i) ref[c].ranges[i]=r[i];
                ref[c].count=n;++admitted;
            } else ++denied;
        }
        size_t count=0;
        for(unsigned j=0;j<SRCL_ADAPTIVE_CLIENTS;++j) count+=ref[j].count;
        struct srcl_adaptive_stats s;assert(srcl_adaptive_stats(a,&s)==SRCL_OK && s.active==count);
        if(s.mode==SRCL_TREE) {
            struct srcl_dyn d={a->nodes,a->root,a->free_head,a->indexed,SRCL_ADAPTIVE_CAPACITY};
            assert(d.count==count && srcl_dyn_check(&d));
        }
    }
    for(unsigned c=0;c<SRCL_ADAPTIVE_CLIENTS;++c)
        if(ref[c].count) assert(srcl_adaptive_release(a,c)==SRCL_OK);
    struct srcl_adaptive_stats s;assert(srcl_adaptive_stats(a,&s)==SRCL_OK);
    assert(s.active==0 && s.mode==SRCL_SCAN && s.promotions>0 && s.promotions==s.demotions);
    printf("PASS: 50000 differential transitions; admitted=%u denied=%u promotions=%llu demotions=%llu shared_bytes=%zu\n",
           admitted,denied,(unsigned long long)s.promotions,(unsigned long long)s.demotions,sizeof(*a));
    assert(!srcl_adaptive_destroy(a));free(a);
}
static void contention(void)
{
    enum { CHILDREN=8, ITER=1000 };
    struct srcl_adaptive *a=mmap(NULL,sizeof(*a),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(a!=MAP_FAILED && !srcl_adaptive_init(a,1,2));
    unsigned *counter=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(counter!=MAP_FAILED);*counter=0;
    for(unsigned c=0;c<CHILDREN;++c) {
        pid_t p=fork();assert(p>=0);
        if(!p) {
            struct srcl_request r[2]={{1,0,1,SRCL_WRITE},{2,c,c+1,SRCL_WRITE}};
            for(unsigned i=0;i<ITER;++i) {
                enum srcl_result s;
                while((s=srcl_adaptive_admit(a,c,r,2))!=SRCL_OK) {
                    assert(s==SRCL_BUSY || s==SRCL_DENIED);sched_yield();
                }
                unsigned old=*counter; *counter=old+1;
                while((s=srcl_adaptive_release(a,c))!=SRCL_OK) {
                    assert(s==SRCL_BUSY);sched_yield();
                }
            }
            _exit(0);
        }
    }
    for(unsigned c=0;c<CHILDREN;++c) {
        int status;assert(wait(&status)>0 && WIFEXITED(status) && !WEXITSTATUS(status));
    }
    assert(*counter==CHILDREN*ITER);stats(a,SRCL_SCAN,0);
    assert(!srcl_adaptive_destroy(a));munmap(a,sizeof(*a));munmap(counter,4096);
    printf("PASS: %u contended complete-set grants across %u processes\n",CHILDREN*ITER,CHILDREN);
}
int main(void)
{
    differential();different_addresses();contention();
    puts("PASS: independent mapping addresses, promotion/demotion, conflict rejection and fail-closed owner death");
    return 0;
}
