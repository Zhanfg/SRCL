/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/runtime.h"
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <assert.h>
_Static_assert(sizeof(struct srcl_packet)==648 && sizeof(struct srcl_reply)==648,"wire layout");
struct region { dev_t dev; ino_t ino; uint64_t begin,end; uint32_t mode; };
struct srcl_job { struct srcl_job *next; unsigned n; struct region ranges[SRCL_MAX_OPS]; };
int srcl_broker_init(struct srcl_broker *b)
{
    memset(b,0,sizeof(*b));
    int e=pthread_mutex_init(&b->guard,NULL);
    if(e) return e;
    e=pthread_cond_init(&b->changed,NULL);
    if(e) pthread_mutex_destroy(&b->guard);
    return e;
}
void srcl_broker_destroy(struct srcl_broker *b)
{
    assert(!b->pending && !b->active);
    pthread_cond_destroy(&b->changed);pthread_mutex_destroy(&b->guard);
}
static int conflict(const struct srcl_job *a,const struct srcl_job *b)
{
    for(unsigned i=0;i<a->n;++i)
        for(unsigned j=0;j<b->n;++j) {
            const struct region *x=a->ranges+i,*y=b->ranges+j;
            if(x->dev==y->dev && x->ino==y->ino && x->begin<y->end &&
               y->begin<x->end && (x->mode==SRCL_IO_WRITE || y->mode==SRCL_IO_WRITE))
                return 1;
        }
    return 0;
}
static int eligible(struct srcl_broker *b,struct srcl_job *j)
{
    for(struct srcl_job *a=b->active;a;a=a->next) if(conflict(a,j)) return 0;
    for(struct srcl_job *a=b->pending;a!=j;a=a->next) if(conflict(a,j)) return 0;
    return 1;
}
static void acquire(struct srcl_broker *b,struct srcl_job *j)
{
    pthread_mutex_lock(&b->guard);
    j->next=NULL;
    if(b->tail) b->tail->next=j;else b->pending=j;
    b->tail=j;
    while(!eligible(b,j)) pthread_cond_wait(&b->changed,&b->guard);
    struct srcl_job **pp=&b->pending,*prev=NULL;
    while(*pp!=j) {prev=*pp;pp=&(*pp)->next;}
    *pp=j->next;if(b->tail==j) b->tail=prev;
    j->next=b->active;b->active=j;
    pthread_mutex_unlock(&b->guard);
}
static void release(struct srcl_broker *b,struct srcl_job *j)
{
    pthread_mutex_lock(&b->guard);
    struct srcl_job **pp=&b->active;
    while(*pp!=j) pp=&(*pp)->next;
    *pp=j->next;
    pthread_cond_broadcast(&b->changed);
    pthread_mutex_unlock(&b->guard);
}
static int validate(const struct srcl_packet *p,const int *fds,unsigned n,struct srcl_job *j)
{
    if(p->version!=1 || !p->count || p->count>SRCL_MAX_OPS || n!=p->count) return EINVAL;
    j->n=n;
    for(unsigned i=0;i<n;++i) {
        const struct srcl_io *o=p->ops+i;
        if(!o->length || o->length>SRCL_DATA || o->offset>(uint64_t)INT64_MAX-o->length ||
           (o->mode!=SRCL_IO_READ && o->mode!=SRCL_IO_WRITE)) return EINVAL;
        struct stat st;
        if(fstat(fds[i],&st)) return errno;
        if(!S_ISREG(st.st_mode) || st.st_size<0 ||
           o->offset+o->length>(uint64_t)st.st_size) return EINVAL;
        int flags=fcntl(fds[i],F_GETFL);
        if(flags<0) return errno;
        if((flags&(O_APPEND|O_PATH|O_DIRECT)) ||
           (o->mode==SRCL_IO_READ && (flags&O_ACCMODE)==O_WRONLY) ||
           (o->mode==SRCL_IO_WRITE && (flags&O_ACCMODE)==O_RDONLY)) return EACCES;
        j->ranges[i]=(struct region){st.st_dev,st.st_ino,o->offset,o->offset+o->length,o->mode};
    }
    return 0;
}
static int execute(const struct srcl_packet *p,const int *fds,struct srcl_reply *r)
{
    for(unsigned i=0;i<p->count;++i) {
        struct srcl_io *o=r->ops+i;*o=p->ops[i];
        if(o->mode==SRCL_IO_READ) memset(o->data,0,sizeof(o->data));
        size_t done=0;
        while(done<o->length) {
            ssize_t k=o->mode==SRCL_IO_READ?
                pread(fds[i],o->data+done,o->length-done,(off_t)(o->offset+done)):
                pwrite(fds[i],o->data+done,o->length-done,(off_t)(o->offset+done));
            if(k<0 && errno==EINTR) continue;
            if(k<0) return errno;
            if(!k) return EIO;
            done+=(size_t)k;
        }
        ++r->completed;
    }
    return 0;
}
static int send_packet(int fd,const void *p,size_t len)
{
    ssize_t n;
    do {n=send(fd,p,len,MSG_NOSIGNAL);} while(n<0 && errno==EINTR);
    return n==(ssize_t)len?0:n<0?errno:EIO;
}
int srcl_send_request(int fd,const struct srcl_packet *p,const int *fds)
{
    if(!p || !fds || !p->count || p->count>SRCL_MAX_OPS) return EINVAL;
    union {struct cmsghdr align;char bytes[CMSG_SPACE(SRCL_MAX_OPS*sizeof(int))];} control={0};
    struct iovec v={(void*)p,sizeof(*p)};struct msghdr m={0};
    m.msg_iov=&v;m.msg_iovlen=1;m.msg_control=control.bytes;
    m.msg_controllen=CMSG_SPACE(p->count*sizeof(int));
    struct cmsghdr *c=CMSG_FIRSTHDR(&m);
    c->cmsg_level=SOL_SOCKET;c->cmsg_type=SCM_RIGHTS;c->cmsg_len=CMSG_LEN(p->count*sizeof(int));
    memcpy(CMSG_DATA(c),fds,p->count*sizeof(int));
    ssize_t n;
    do {n=sendmsg(fd,&m,MSG_NOSIGNAL);} while(n<0 && errno==EINTR);
    return n==(ssize_t)sizeof(*p)?0:n<0?errno:EIO;
}
int srcl_receive_reply(int fd,struct srcl_reply *r)
{
    ssize_t n;
    do {n=recv(fd,r,sizeof(*r),MSG_TRUNC);} while(n<0 && errno==EINTR);
    return n==(ssize_t)sizeof(*r)?0:n<0?errno:EPROTO;
}
int srcl_serve_one(struct srcl_broker *b,int fd)
{
    struct srcl_packet p={0};struct srcl_reply r={0};struct srcl_job j={0};
    int fds[SRCL_MAX_OPS];unsigned count=0;int invalid=0;
    union {struct cmsghdr align;char bytes[CMSG_SPACE(SRCL_MAX_OPS*sizeof(int))];} control={0};
    struct iovec v={&p,sizeof(p)};struct msghdr m={0};
    m.msg_iov=&v;m.msg_iovlen=1;m.msg_control=control.bytes;m.msg_controllen=sizeof(control.bytes);
    ssize_t n;
    do {n=recvmsg(fd,&m,MSG_CMSG_CLOEXEC);} while(n<0 && errno==EINTR);
    if(n<0) return errno;
    for(struct cmsghdr *c=CMSG_FIRSTHDR(&m);c;c=CMSG_NXTHDR(&m,c)) {
        if(c->cmsg_level!=SOL_SOCKET || c->cmsg_type!=SCM_RIGHTS || c->cmsg_len<CMSG_LEN(0)) {
            invalid=1;continue;
        }
        size_t k=(c->cmsg_len-CMSG_LEN(0))/sizeof(int);
        for(size_t i=0;i<k;++i) {
            int x;memcpy(&x,(unsigned char*)CMSG_DATA(c)+i*sizeof(int),sizeof(x));
            if(count<SRCL_MAX_OPS) fds[count++]=x;else {close(x);invalid=1;}
        }
    }
    r.error=(invalid || n!=(ssize_t)sizeof(p) || (m.msg_flags&(MSG_TRUNC|MSG_CTRUNC)))?
        EPROTO:validate(&p,fds,count,&j);
    if(!r.error) {acquire(b,&j);r.error=execute(&p,fds,&r);release(b,&j);}
    for(unsigned i=0;i<count;++i) close(fds[i]);
    if(!n) return ECONNRESET;
    return send_packet(fd,&r,sizeof(r));
}
