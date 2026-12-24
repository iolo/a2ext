#pragma once
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

// One producer and one consumer per direction. Publish whole send commands
// together and retire input only after a confirmed register read.
enum { MAIL_SIZE = 256 };
typedef struct {
    atomic_uint head, tail;
    uint8_t data[MAIL_SIZE];
} mailbox_t;

static inline unsigned mail_count(const mailbox_t *q) {
    return atomic_load_explicit(&q->head, memory_order_acquire) -
           atomic_load_explicit(&q->tail, memory_order_acquire);
}

static inline bool mail_write(mailbox_t *q, const uint8_t *bytes, unsigned n) {
    unsigned h = atomic_load_explicit(&q->head, memory_order_relaxed);
    if (n > MAIL_SIZE - (h - atomic_load_explicit(&q->tail, memory_order_acquire))) return false;
    for (unsigned i=0; i<n; ++i) q->data[(h+i) % MAIL_SIZE] = bytes[i];
    atomic_store_explicit(&q->head, h+n, memory_order_release);
    return true;
}

static inline unsigned mail_read(mailbox_t *q, uint8_t *bytes, unsigned limit) {
    unsigned t = atomic_load_explicit(&q->tail, memory_order_relaxed);
    unsigned n = atomic_load_explicit(&q->head, memory_order_acquire) - t;
    if (n > limit) n = limit;
    for (unsigned i=0; i<n; ++i) bytes[i] = q->data[(t+i) % MAIL_SIZE];
    if (n) atomic_store_explicit(&q->tail, t+n, memory_order_release);
    return n;
}

extern mailbox_t to_apple, from_apple;
