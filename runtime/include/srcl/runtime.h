/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_RUNTIME_H
#define SRCL_RUNTIME_H
#include <pthread.h>
#include <stdint.h>
#define SRCL_MAX_OPS 8u
#define SRCL_DATA 64u
enum { SRCL_IO_READ=1, SRCL_IO_WRITE=2 };
struct srcl_io { uint64_t offset; uint32_t length,mode; unsigned char data[SRCL_DATA]; };
struct srcl_packet { uint32_t version,count; struct srcl_io ops[SRCL_MAX_OPS]; };
struct srcl_reply { int32_t error; uint32_t completed; struct srcl_io ops[SRCL_MAX_OPS]; };
struct srcl_job;
struct srcl_broker {
    pthread_mutex_t guard;
    pthread_cond_t changed;
    struct srcl_job *pending,*tail,*active;
};
int srcl_broker_init(struct srcl_broker *);
void srcl_broker_destroy(struct srcl_broker *);
int srcl_serve_one(struct srcl_broker *,int);
int srcl_send_request(int,const struct srcl_packet *,const int *);
int srcl_receive_reply(int,struct srcl_reply *);
#endif
