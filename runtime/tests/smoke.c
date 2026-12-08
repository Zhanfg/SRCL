/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/runtime.h"
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <string.h>
struct worker {struct srcl_broker *b;int fd;};
static void *serve(void *arg)
{
    struct worker *w=arg;int e=srcl_serve_one(w->b,w->fd);
    assert(!e || e==EPIPE || e==ECONNRESET);close(w->fd);return NULL;
}
static void client(int fd,const char *path,unsigned mode,uint64_t offset,char byte,int disconnect)
{
    int file=open(path,mode==SRCL_IO_READ?O_RDONLY:O_RDWR);assert(file>=0);
    struct srcl_packet p={.version=1,.count=1};
    p.ops[0]=(struct srcl_io){.offset=offset,.length=1,.mode=mode,.data={(unsigned char)byte}};
    assert(!srcl_send_request(fd,&p,&file));close(file);
    if(!disconnect) {
        struct srcl_reply r;assert(!srcl_receive_reply(fd,&r) && !r.error && r.completed==1);
        if(mode==SRCL_IO_READ) assert(r.ops[0].data[0]==(unsigned char)byte);
    }
    close(fd);
}
int main(int argc,char **argv)
{
    const char *dir=argc>1?argv[1]:"/tmp";char path[512];
    int n=snprintf(path,sizeof(path),"%s/srcl-broker-XXXXXX",dir);
    assert(n>0 && (size_t)n<sizeof(path));
    int file=mkstemp(path);assert(file>=0 && !ftruncate(file,4096));close(file);
    struct srcl_broker b;assert(!srcl_broker_init(&b));
    int s[2][2];for(unsigned i=0;i<2;++i) assert(!socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,s[i]));
    pid_t p[2];
    for(unsigned i=0;i<2;++i) {
        p[i]=fork();assert(p[i]>=0);
        if(!p[i]) {
            for(unsigned k=0;k<2;++k) {close(s[k][0]);if(k!=i) close(s[k][1]);}
            client(s[i][1],path,SRCL_IO_WRITE,i,(char)('A'+i),i==1);_exit(0);
        }
    }
    pthread_t t[2];struct worker w[2];
    for(unsigned i=0;i<2;++i) {close(s[i][1]);w[i]=(struct worker){&b,s[i][0]};assert(!pthread_create(t+i,NULL,serve,w+i));}
    for(unsigned i=0;i<2;++i) {
        int status;assert(waitpid(p[i],&status,0)==p[i] && WIFEXITED(status) && !WEXITSTATUS(status));
        assert(!pthread_join(t[i],NULL));
    }
    file=open(path,O_RDONLY);char bytes[2];assert(file>=0 && pread(file,bytes,2,0)==2);
    assert(!memcmp(bytes,"AB",2));close(file);
    int q[2];assert(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,q));
    struct worker w3={&b,q[0]};assert(!pthread_create(t,NULL,serve,&w3));
    client(q[1],path,SRCL_IO_READ,1,'B',0);assert(!pthread_join(t[0],NULL));
    assert(!socketpair(AF_UNIX,SOCK_SEQPACKET,0,q));
    w3=(struct worker){&b,q[0]};assert(!pthread_create(t,NULL,serve,&w3));
    struct srcl_packet req={.version=1,.count=2,
        .ops={{.offset=0,.length=1,.mode=SRCL_IO_WRITE,.data={'X'}},
              {.offset=1,.length=1,.mode=SRCL_IO_WRITE,.data={'Y'}}}};
    int fds[]={open(path,O_RDWR),open(path,O_RDONLY)};assert(fds[0]>=0 && fds[1]>=0);
    assert(!srcl_send_request(q[1],&req,fds));struct srcl_reply r;
    assert(!srcl_receive_reply(q[1],&r) && r.error==EACCES && !r.completed);
    close(fds[0]);close(fds[1]);close(q[1]);assert(!pthread_join(t[0],NULL));
    file=open(path,O_RDONLY);assert(file>=0 && pread(file,bytes,2,0)==2 && !memcmp(bytes,"AB",2));close(file);
    srcl_broker_destroy(&b);unlink(path);
    puts("PASS: independent processes, SCM_RIGHTS, same file, disconnected client completion, invalid batch rejection");
    return 0;
}
