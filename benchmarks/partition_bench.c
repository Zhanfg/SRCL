/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/compact.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sched.h>

enum { WORKERS=8, STEPS=3000, BACKGROUND=32 };
struct result { uint64_t busy,denied; };
static uint64_t ns(void)
{
    struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec;
}
static uint64_t obj(unsigned shard)
{
    for(uint64_t i=1;;++i) if(srcl_part_shard_for(i)==shard) return i;
}
static enum srcl_result admit(void *p,unsigned mode,unsigned c,struct srcl_request *r,size_t n)
{
    return mode?srcl_compact_admit(p,c,r,n):srcl_part_admit(p,c,r,n);
}
static enum srcl_result release(void *p,unsigned mode,unsigned c)
{
    return mode?srcl_compact_release(p,c):srcl_part_release(p,c);
}
static void run(unsigned mode,unsigned scenario,unsigned trial)
{
    size_t bytes=mode?sizeof(struct srcl_compact):sizeof(struct srcl_partitioned);
    void *p=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    struct result *res=mmap(NULL,WORKERS*sizeof(*res),PROT_READ|PROT_WRITE,
                           MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(p!=MAP_FAILED && res!=MAP_FAILED);
    assert(!(mode?srcl_compact_init(p,mode==1?4:511,mode==1?8:512):srcl_part_init(p)));
    /* Fixed compatible background grants stress lookup at stable occupancy. */
    for(unsigned c=0;c<BACKGROUND;++c) {
        struct srcl_request r[SRCL_RANGES];
        for(unsigned k=0;k<SRCL_RANGES;++k) {
            uint64_t b=4096+c*SRCL_RANGES+k;
            r[k]=(struct srcl_request){obj(scenario==0?c%8:0),b,b+1,SRCL_READ};
        }
        assert(admit(p,mode,c,r,SRCL_RANGES)==SRCL_OK);
    }
    int ready[2],start[2];assert(!pipe(ready) && !pipe(start));
    for(unsigned w=0;w<WORKERS;++w) {
        pid_t id=fork();assert(id>=0);
        if(!id) {
            close(ready[0]);close(start[1]);
            unsigned c=BACKGROUND+w;
            struct srcl_request r[2]={{obj(scenario==0?w:0),0,1,SRCL_WRITE},
                                      {obj(scenario==0?w:1),2,3,SRCL_WRITE}};
            size_t n=scenario==2?2:1;
            /* Alternate declared order in the cross-shard scenario. */
            if(scenario==2 && w%2) {struct srcl_request x=r[0];r[0]=r[1];r[1]=x;}
            char x;assert(write(ready[1],"x",1)==1 && read(start[0],&x,1)==1);
            for(unsigned k=0;k<STEPS;++k) {
                enum srcl_result s;
                while((s=admit(p,mode,c,r,n))!=SRCL_OK) {
                    assert(s==SRCL_BUSY || s==SRCL_DENIED);
                    if(s==SRCL_BUSY) ++res[w].busy;else ++res[w].denied;
                    sched_yield();
                }
                while((s=release(p,mode,c))!=SRCL_OK) {
                    assert(s==SRCL_BUSY);++res[w].busy;sched_yield();
                }
            }
            _exit(0);
        }
    }
    close(ready[1]);close(start[0]);
    for(unsigned w=0;w<WORKERS;++w) {char x;assert(read(ready[0],&x,1)==1);}
    uint64_t begin=ns();
    for(unsigned w=0;w<WORKERS;++w) assert(write(start[1],"x",1)==1);
    for(unsigned w=0;w<WORKERS;++w) {
        int s;assert(wait(&s)>0 && WIFEXITED(s) && !WEXITSTATUS(s));
    }
    uint64_t elapsed=ns()-begin,busy=0,denied=0;
    for(unsigned w=0;w<WORKERS;++w) {busy+=res[w].busy;denied+=res[w].denied;}
    for(unsigned c=0;c<BACKGROUND;++c) assert(release(p,mode,c)==SRCL_OK);
    assert(!(mode?srcl_compact_destroy(p):srcl_part_destroy(p)));
    printf("%u,%u,%u,%u,%.2f,%llu,%llu,%zu\n",mode,scenario,trial,WORKERS*STEPS,
           (double)(WORKERS*STEPS)*1e9/(double)elapsed,
           (unsigned long long)busy,(unsigned long long)denied,bytes);
    close(ready[0]);close(start[1]);munmap(p,bytes);munmap(res,WORKERS*sizeof(*res));
}
int main(void)
{
    puts("mode,scenario,trial,grants,grants_per_second,busy_retries,conflict_retries,shared_bytes");
    for(unsigned s=0;s<3;++s)
        for(unsigned t=0;t<3;++t)
            for(unsigned k=0;k<3;++k) run((k+t)%3,s,t);
    return 0;
}
