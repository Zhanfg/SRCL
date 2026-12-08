/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl_runtime.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
enum { ACQUIRE=1, RELEASE=2, VERSION=1 };
enum { IDLE, PENDING, ACTIVE };
struct packet { uint32_t version, op, count; struct srcl_request ranges[SRCL_RT_RANGES]; };
struct response { uint32_t version; int32_t error; };
struct worker { pid_t pid; int fd, state; uint64_t ticket; struct packet request; };
static int exchange(int fd,struct packet *p)
{
    struct response r;ssize_t n;
    do n=send(fd,p,sizeof(*p),MSG_NOSIGNAL);while(n<0 && errno==EINTR);
    if(n!=(ssize_t)sizeof(*p)) return EIO;
    do n=recv(fd,&r,sizeof(r),MSG_TRUNC);while(n<0 && errno==EINTR);
    return n==(ssize_t)sizeof(r) && r.version==VERSION?r.error:EIO;
}
int srcl_acquire(int fd,const struct srcl_request *r,size_t n)
{
    if(!r || !n || n>SRCL_RT_RANGES) return EINVAL;
    struct packet p={.version=VERSION,.op=ACQUIRE,.count=(uint32_t)n};
    memcpy(p.ranges,r,n*sizeof(*r));return exchange(fd,&p);
}
int srcl_release(int fd)
{
    struct packet p={.version=VERSION,.op=RELEASE};return exchange(fd,&p);
}
static void disconnect(struct worker *w)
{
    if(w->fd>=0) close(w->fd);
    w->fd=-1;
    if(w->state==PENDING) w->state=IDLE;
    /* Never reclaim a live worker's grant from a socket event alone. */
}
static void reply(struct worker *w,int error)
{
    struct response r={VERSION,error};
    if(send(w->fd,&r,sizeof(r),MSG_NOSIGNAL|MSG_DONTWAIT)!=(ssize_t)sizeof(r))
        disconnect(w);
}
static int blocked(struct worker *w,unsigned n,unsigned i)
{
    for(unsigned j=0;j<n;++j) if(w[j].state==ACTIVE)
        for(unsigned a=0;a<w[i].request.count;++a)
            for(unsigned b=0;b<w[j].request.count;++b)
                if(srcl_classify(&w[i].request.ranges[a],&w[j].request.ranges[b])!=SRCL_COMPATIBLE) return 1;
    return 0;
}
static void schedule(struct worker *w,unsigned n,struct srcl_rt_stats *s)
{
    for(;;) {
        unsigned head=n;
        for(unsigned i=0;i<n;++i)
            if(w[i].state==PENDING && (head==n || w[i].ticket<w[head].ticket)) head=i;
        if(head==n || blocked(w,n,head)) return;
        w[head].state=ACTIVE;++s->grants;
        unsigned active=0;
        for(unsigned i=0;i<n;++i) active+=w[i].state==ACTIVE;
        if(active>s->peak_active) s->peak_active=active;
        reply(&w[head],0);
    }
}
static void receive(struct worker *w,unsigned objects,uint64_t *ticket,struct srcl_rt_stats *s)
{
    struct packet p;ssize_t n=recv(w->fd,&p,sizeof(p),MSG_TRUNC|MSG_DONTWAIT);
    if(n<0 && (errno==EAGAIN || errno==EINTR)) return;
    if(n!=(ssize_t)sizeof(p) || p.version!=VERSION) {disconnect(w);return;}
    if(p.op==RELEASE && !p.count && w->state==ACTIVE) {
        w->state=IDLE;++s->releases;reply(w,0);return;
    }
    if(w->state!=IDLE || p.op!=ACQUIRE || !p.count || p.count>SRCL_RT_RANGES) {
        reply(w,EINVAL);return;
    }
    for(unsigned i=0;i<p.count;++i)
        if(p.ranges[i].object_id>objects ||
           srcl_classify(p.ranges+i,p.ranges+i)==SRCL_INVALID) {reply(w,EINVAL);return;}
    if(*ticket==UINT64_MAX) {reply(w,EOVERFLOW);return;}
    w->request=p;w->ticket=++*ticket;w->state=PENDING;++s->queued;
}
int srcl_run(const int *fds,size_t nfds,unsigned workers,srcl_worker fn,void *arg,struct srcl_rt_stats *stats)
{
    if(!fds || !nfds || nfds>SRCL_RT_MAX || !workers || workers>SRCL_RT_MAX || !fn || !stats) return EINVAL;
    struct sigaction action;
    if(sigaction(SIGCHLD,NULL,&action)<0) return errno;
    if(action.sa_handler!=SIG_DFL || (action.sa_flags&SA_NOCLDWAIT)) return EINVAL;
    struct stat ids[SRCL_RT_MAX];
    int pins[SRCL_RT_MAX],pairs[SRCL_RT_MAX][2],sigfd=-1,error=0;
    unsigned handles[SRCL_RT_MAX],objects=0,live=0;
    struct worker w[SRCL_RT_MAX]={0};
    for(unsigned i=0;i<SRCL_RT_MAX;++i) {pins[i]=-1;pairs[i][0]=pairs[i][1]=-1;w[i].fd=-1;}
    memset(stats,0,sizeof(*stats));
    for(size_t i=0;i<nfds;++i) {
        struct stat st;
        pins[i]=fcntl(fds[i],F_DUPFD_CLOEXEC,0);
        if(pins[i]<0 || fstat(pins[i],&st)<0) {error=errno;goto end;}
        if(!S_ISREG(st.st_mode)) {error=EINVAL;goto end;}
        unsigned j=0;
        for(;j<objects;++j) if(st.st_dev==ids[j].st_dev && st.st_ino==ids[j].st_ino) break;
        if(j==objects) ids[objects++]=st;
        handles[i]=j+1;
    }
    sigset_t mask,old;
    sigemptyset(&mask);sigaddset(&mask,SIGCHLD);
    if(sigprocmask(SIG_BLOCK,&mask,&old)<0) {error=errno;goto end;}
    sigfd=signalfd(-1,&mask,SFD_CLOEXEC|SFD_NONBLOCK);
    if(sigfd<0) {error=errno;goto restore;}
    for(unsigned i=0;i<workers;++i)
        if(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pairs[i])<0) {error=errno;goto restore;}
    for(unsigned i=0;i<workers;++i) {
        pid_t pid=fork();
        if(pid<0) {error=errno;goto restore;}
        if(!pid) {
            close(sigfd);sigprocmask(SIG_SETMASK,&old,NULL);
            for(unsigned j=0;j<workers;++j) {
                close(pairs[j][0]);if(j!=i) close(pairs[j][1]);
            }
            for(size_t j=0;j<nfds;++j) close(pins[j]);
            int rc=fn(pairs[i][1],i,handles,arg);
            close(pairs[i][1]);_exit(rc?1:0);
        }
        w[i].pid=pid;w[i].fd=pairs[i][0];++live;
    }
    for(unsigned i=0;i<workers;++i) {close(pairs[i][1]);pairs[i][1]=-1;pairs[i][0]=-1;}
    uint64_t ticket=0;
    while(live) {
        struct pollfd pollfds[SRCL_RT_MAX+1];
        pollfds[0]=(struct pollfd){sigfd,POLLIN,0};
        for(unsigned i=0;i<workers;++i) pollfds[i+1]=(struct pollfd){w[i].fd,POLLIN,0};
        int rc=poll(pollfds,workers+1,-1);
        if(rc<0) {if(errno==EINTR) continue;error=errno;break;}
        if(pollfds[0].revents&POLLIN) {
            struct signalfd_siginfo si;
            while(read(sigfd,&si,sizeof(si))==(ssize_t)sizeof(si)) {}
        }
        for(unsigned i=0;i<workers;++i) if(w[i].pid>0) {
            int status;pid_t pid;
            do pid=waitpid(w[i].pid,&status,WNOHANG);while(pid<0 && errno==EINTR);
            if(pid<0) {error=errno;goto restore;}
            if(pid>0) {
                if(w[i].state==ACTIVE) ++stats->reaped_grants;
                if(!WIFEXITED(status) || WEXITSTATUS(status)) ++stats->failures;
                disconnect(&w[i]);w[i].state=IDLE;w[i].pid=0;--live;
            }
        }
        for(unsigned i=0;i<workers;++i) if(w[i].fd>=0) {
            short ev=pollfds[i+1].revents;
            if(ev&POLLIN) receive(&w[i],objects,&ticket,stats);
            if(ev&(POLLHUP|POLLERR|POLLNVAL)) disconnect(&w[i]);
        }
        schedule(w,workers,stats);
    }
restore:
    if(error) {
        for(unsigned i=0;i<workers;++i) if(w[i].pid>0) kill(w[i].pid,SIGKILL);
        for(unsigned i=0;i<workers;++i) if(w[i].pid>0)
            while(waitpid(w[i].pid,NULL,0)<0 && errno==EINTR) {}
    }
    if(sigfd>=0) close(sigfd);
    sigprocmask(SIG_SETMASK,&old,NULL);
end:
    for(unsigned i=0;i<SRCL_RT_MAX;++i) {
        if(w[i].fd>=0 && w[i].fd!=pairs[i][0]) close(w[i].fd);
        if(pairs[i][0]>=0) close(pairs[i][0]);
        if(pairs[i][1]>=0) close(pairs[i][1]);
        if(pins[i]>=0) close(pins[i]);
    }
    return error;
}
