/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SRCL_ADMISSION_H
#define SRCL_ADMISSION_H
#include <pthread.h>
#include <stddef.h>
#include "srcl/conflict.h"
#define SRCL_CLIENTS 16
#define SRCL_RANGES 8
enum srcl_result { SRCL_OK, SRCL_BUSY, SRCL_DENIED, SRCL_BAD, SRCL_BROKEN };
struct srcl_slot { size_t count; struct srcl_request ranges[SRCL_RANGES]; };
/* Trusted cooperating clients only; IDs are assigned out of band.
 * Initialization/destruction require exclusive access to the entire object. */
struct srcl_admission {
    pthread_mutex_t guard;
    int poisoned;
    struct srcl_slot slots[SRCL_CLIENTS];
};
int srcl_init(struct srcl_admission *a);
int srcl_destroy(struct srcl_admission *a);
enum srcl_result srcl_try_admit(struct srcl_admission *a, unsigned client,
                               const struct srcl_request *r, size_t n);
enum srcl_result srcl_try_release(struct srcl_admission *a, unsigned client);
#endif
