/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl_runtime.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include <time.h>
struct context { char *data; int signal[2],ready[2]; };
static int work(int fd,unsigned i,const unsigned *h,void *arg)
{
    struct context *c=arg;char x;
    assert(h[0]==h[1]);
    struct srcl_request r={h[i==1?1:0],i==2?1:0,i==2?2:1,SRCL_WRITE};
    if(i==0) {
        assert(!srcl_acquire(fd,&r,1));c->data[0]='A';
        assert(write(c->signal[1],"x",1)==1);
        assert(read(c->ready[0],&x,1)==1);
        /* Closing the connection must not release a live worker's grant. */
        close(fd);
        struct timespec delay={0,20000000};
        nanosleep(&delay,NULL);
        c->data[2]='D';
        return 1;
    }
    if(i==1) {
        assert(read(c->signal[0],&x,1)==1);
        assert(write(c->ready[1],"x",1)==1);
        assert(!srcl_acquire(fd,&r,1));assert(c->data[0]=='A' && c->data[2]=='D');c->data[0]='B';
    } else {
        assert(!srcl_acquire(fd,&r,1));c->data[1]='C';
    }
    assert(!srcl_release(fd));return 0;
}
int main(void)
{
    char path[]="/tmp/srcl-runtime-XXXXXX";
    const char *dir=getenv("TMPDIR");
    char custom[512];
    if(dir) {int n=snprintf(custom,sizeof(custom),"%s/srcl-runtime-XXXXXX",dir);assert(n>0 && (size_t)n<sizeof(custom));}
    char *name=dir?custom:path;
    int fds[2]={mkstemp(name),-1};assert(fds[0]>=0);
    fds[1]=open(name,O_RDWR);assert(fds[1]>=0 && !unlink(name) && !ftruncate(fds[0],4096));
    struct context c={0};
    c.data=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fds[0],0);
    assert(c.data!=MAP_FAILED && !pipe(c.signal) && !pipe(c.ready));
    struct srcl_rt_stats s;
    assert(!srcl_run(fds,2,3,work,&c,&s));
    assert(s.grants==3 && s.releases==2 && s.reaped_grants==1 && s.failures==1);
    assert(c.data[0]=='B' && c.data[1]=='C');
    printf("PASS: supervised native runtime; grants=%u releases=%u reaped=%u expected_worker_failures=%u\n",s.grants,s.releases,s.reaped_grants,s.failures);
    close(fds[0]);close(fds[1]);munmap(c.data,4096);
    close(c.signal[0]);close(c.signal[1]);close(c.ready[0]);close(c.ready[1]);return 0;
}
