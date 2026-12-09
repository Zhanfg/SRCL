/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/runtime.h"
#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct context { struct srcl_broker *broker; int fd; };
static void *serve(void *arg)
{
    struct context *c=arg;
    assert(srcl_serve_one(c->broker,c->fd)==0);
    close(c->fd);
    return NULL;
}
static unsigned count_fds(void)
{
    DIR *d=opendir("/proc/self/fd");
    assert(d);
    unsigned n=0;
    while(readdir(d)) ++n;
    closedir(d);
    return n;
}
static void check(struct srcl_broker *b,struct srcl_packet *p,int *fds,unsigned n,size_t bytes,int expected)
{
    int s[2];assert(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,s)==0);
    struct context c={b,s[1]};pthread_t t;
    assert(pthread_create(&t,NULL,serve,&c)==0);
    union {struct cmsghdr align;char bytes[CMSG_SPACE(32*sizeof(int))];} ctrl={0};
    struct iovec v={p,bytes};
    struct msghdr m={.msg_iov=&v,.msg_iovlen=1};
    if(n) {
        m.msg_control=ctrl.bytes;m.msg_controllen=CMSG_SPACE(n*sizeof(int));
        struct cmsghdr *h=CMSG_FIRSTHDR(&m);
        h->cmsg_level=SOL_SOCKET;h->cmsg_type=SCM_RIGHTS;
        h->cmsg_len=CMSG_LEN(n*sizeof(int));
        memcpy(CMSG_DATA(h),fds,n*sizeof(int));
    }
    assert(sendmsg(s[0],&m,MSG_NOSIGNAL)==(ssize_t)bytes);
    struct srcl_reply r;
    assert(srcl_receive_reply(s[0],&r)==0);
    assert(r.error==expected && r.completed==(expected?0:p->count));
    close(s[0]);assert(pthread_join(t,NULL)==0);
}
int main(void)
{
    char path[]="/tmp/srcl-edge-XXXXXX";int fd=mkstemp(path);assert(fd>=0);
    assert(ftruncate(fd,4096)==0);
    int ro=open(path,O_RDONLY),ap=open(path,O_RDWR|O_APPEND),pf[2];
    assert(ro>=0 && ap>=0 && pipe(pf)==0);
    int dir=open("/tmp",O_RDONLY|O_DIRECTORY);assert(dir>=0);
    int pathfd=open(path,O_PATH);assert(pathfd>=0);
    assert(unlink(path)==0);
    struct srcl_broker b;assert(srcl_broker_init(&b)==0);
    struct srcl_packet p={.version=1,.count=1,.ops={{.offset=0,.length=1,.mode=SRCL_IO_WRITE,.data={42}}}};
    struct srcl_packet base=p;
    int many[32];for(unsigned i=0;i<32;++i) many[i]=fd;
    unsigned before=count_fds();
    for(unsigned i=0;i<100;++i) {
        p=base;p.version=2;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.count=0;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.count=9;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;check(&b,&p,&fd,0,sizeof(p),EINVAL);
        check(&b,&p,many,2,sizeof(p),EINVAL);
        check(&b,&p,many,32,sizeof(p),EPROTO);
        check(&b,&p,&fd,1,sizeof(p)-1,EPROTO);
        p=base;p.ops[0].length=0;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.ops[0].length=65;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.ops[0].offset=UINT64_MAX;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.ops[0].offset=4096;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;p.ops[0].mode=99;check(&b,&p,&fd,1,sizeof(p),EINVAL);
        p=base;check(&b,&p,&ro,1,sizeof(p),EACCES);
        check(&b,&p,&ap,1,sizeof(p),EACCES);
        check(&b,&p,&pf[0],1,sizeof(p),EINVAL);
        check(&b,&p,&dir,1,sizeof(p),EINVAL);
        check(&b,&p,&pathfd,1,sizeof(p),EACCES);
        p=base;p.ops[0].offset=4095;check(&b,&p,&fd,1,sizeof(p),0);
    }
    assert(count_fds()==before);
    unsigned char value=0;
    assert(pread(fd,&value,1,0)==1 && value==0);
    assert(pread(fd,&value,1,4095)==1 && value==42);
    srcl_broker_destroy(&b);
    close(fd);close(ro);close(ap);close(pf[0]);close(pf[1]);close(dir);close(pathfd);
    puts("PASS: 1800 broker cases (1700 rejected, 100 valid); descriptor count unchanged");
    return 0;
}
