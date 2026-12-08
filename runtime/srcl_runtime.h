/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_RUNTIME_H
#define SRCL_RUNTIME_H
#include <stddef.h>
#include <stdint.h>
#include "srcl/conflict.h"
#define SRCL_RT_MAX 16
#define SRCL_RT_RANGES 8
/* Supervised, cooperative, single-threaded workers only. No descendants,
 * transferring control sockets, or continuing access after release. */
typedef int (*srcl_worker)(int control,unsigned index,const unsigned *handles,void *arg);
struct srcl_rt_stats { unsigned grants, releases, reaped_grants, queued, peak_active, failures; };
/* Each input fd is a pinned regular-file object; aliases are deduplicated.
 * Returns 0 if supervision completed; nonzero worker exits counted in stats.
 * Must run in a single-threaded supervisor with default SIGCHLD disposition. */
int srcl_run(const int *fds,size_t nfds,unsigned workers,srcl_worker fn,void *arg,struct srcl_rt_stats *stats);
int srcl_acquire(int fd,const struct srcl_request *ranges,size_t count);
int srcl_release(int fd);
#endif
