/* SPDX-License-Identifier: GPL-2.0-only */
#define _GNU_SOURCE
#include "srcl/admission.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
static void put(int fd) { assert(write(fd,"x",1)==1); }
static void get(int fd) { char c; assert(read(fd,&c,1)==1); }
int main(void)
{
    struct srcl_admission *a=mmap(NULL,sizeof(*a),PROT_READ|PROT_WRITE,
                                 MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(a!=MAP_FAILED && srcl_init(a)==0);
    char path[]="/tmp/srcl-test-XXXXXX";
    int fd=mkstemp(path);
    assert(fd>=0 && ftruncate(fd,4096)==0);
    char *data=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(data!=MAP_FAILED);
    int p[2],q[2]; assert(pipe(p)==0 && pipe(q)==0);
    struct srcl_request left={1,0,1,SRCL_WRITE},right={1,1,2,SRCL_WRITE};
    struct srcl_request readboth={1,0,2,SRCL_READ};
    pid_t pid=fork(); assert(pid>=0);
    if (pid==0) {
        close(p[1]); close(q[0]);
        int other=open(path,O_RDWR); assert(other>=0);
        char *view=mmap(NULL,4096,PROT_READ|PROT_WRITE,MAP_SHARED,other,0);
        assert(view!=MAP_FAILED);
        get(p[0]);
        assert(srcl_try_admit(a,1,&right,1)==SRCL_OK);
        view[1]='B'; put(q[1]); get(p[0]);
        assert(srcl_try_release(a,1)==SRCL_OK);
        assert(srcl_try_admit(a,1,&readboth,1)==SRCL_OK);
        assert(view[0]=='A' && view[1]=='B');
        put(q[1]); get(p[0]);
        assert(srcl_try_release(a,1)==SRCL_OK);
        munmap(view,4096); close(other); _exit(0);
    }
    close(p[0]); close(q[1]);
    assert(srcl_try_admit(a,0,&left,1)==SRCL_OK);
    data[0]='A'; put(p[1]); get(q[0]);
    struct srcl_request batch[2]={{1,2,3,SRCL_WRITE},right};
    assert(srcl_try_admit(a,2,batch,2)==SRCL_DENIED);
    assert(srcl_try_release(a,2)==SRCL_BAD);
    assert(srcl_try_admit(a,2,batch,1)==SRCL_OK);
    assert(srcl_try_release(a,2)==SRCL_OK);
    assert(srcl_try_admit(a,0,&right,1)==SRCL_BAD);
    assert(srcl_try_release(a,0)==SRCL_OK);
    put(p[1]); get(q[0]);
    assert(srcl_try_admit(a,0,&readboth,1)==SRCL_OK);
    assert(data[0]=='A' && data[1]=='B');
    assert(srcl_try_admit(a,2,&left,1)==SRCL_DENIED);
    assert(srcl_try_release(a,0)==SRCL_OK);
    put(p[1]); int status;
    assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    close(p[1]); close(q[0]); munmap(data,4096); close(fd); unlink(path);
    /* A failed process inside the bookkeeping mutex poisons the domain. */
    pid=fork(); assert(pid>=0);
    if (!pid) { assert(pthread_mutex_lock(&a->guard)==0); _exit(0); }
    assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    assert(srcl_try_admit(a,0,&left,1)==SRCL_BROKEN);
    assert(srcl_try_admit(a,0,&left,1)==SRCL_BROKEN);
    assert(srcl_destroy(a)==0); munmap(a,sizeof(*a));
    puts("PASS: independent file opens, disjoint writes, shared reads, complete admission and fail-closed guard");
    return 0;
}
