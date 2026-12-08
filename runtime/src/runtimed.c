/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/runtime.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
enum { WORKERS=8 };
struct server {int fd;struct srcl_broker broker;};
static void *worker(void *arg)
{
    struct server *s=arg;
    for(;;) {
        int fd=accept4(s->fd,NULL,NULL,SOCK_CLOEXEC);
        if(fd<0) {if(errno==EINTR) continue;return NULL;}
        struct ucred peer;socklen_t len=sizeof(peer);struct timeval timeout={5,0};
        if(!getsockopt(fd,SOL_SOCKET,SO_PEERCRED,&peer,&len) && len==sizeof(peer) &&
           peer.uid==geteuid() && !setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)) &&
           !setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout)))
            (void)srcl_serve_one(&s->broker,fd);
        close(fd);
    }
}
int main(int argc,char **argv)
{
    if(argc!=2 || geteuid()==0) {fprintf(stderr,"usage: unprivileged runtimed PRIVATE_DIR/socket\n");return 2;}
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    if(strlen(argv[1])>=sizeof(addr.sun_path)) return 2;
    strcpy(addr.sun_path,argv[1]);
    char *slash=strrchr(addr.sun_path,'/');
    if(!slash || slash==addr.sun_path || !slash[1]) return 2;
    char dir[sizeof(addr.sun_path)];size_t n=(size_t)(slash-addr.sun_path);
    memcpy(dir,addr.sun_path,n);dir[n]=0;
    struct stat st;
    if(lstat(dir,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&0077)) return 2;
    umask(0077);
    struct server s;
    s.fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0);
    if(s.fd<0 || bind(s.fd,(struct sockaddr*)&addr,sizeof(addr)) || listen(s.fd,WORKERS) ||
       srcl_broker_init(&s.broker)) return 1;
    pthread_t t[WORKERS];
    for(unsigned i=0;i<WORKERS;++i) if(pthread_create(t+i,NULL,worker,&s)) return 1;
    for(unsigned i=0;i<WORKERS;++i) pthread_join(t[i],NULL);
    close(s.fd);srcl_broker_destroy(&s.broker);unlink(addr.sun_path);
    return 0;
}
