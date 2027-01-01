#ifndef DMESG_RING_H
#define DMESG_RING_H

#include <stdint.h>
#include <stddef.h>

#define DMESG_RING_LINES 32
#define DMESG_RING_LINE_SZ 96

typedef struct {
    uint32_t timestamp;
    char message[DMESG_RING_LINE_SZ];
} dmesg_entry_t;

typedef struct {
    dmesg_entry_t entries[DMESG_RING_LINES];
    uint32_t head;
    uint32_t count;
} dmesg_ring_t;

void dmesg_ring_push(dmesg_ring_t *ring, uint32_t timestamp, const char *msg);
const dmesg_entry_t *dmesg_ring_get(const dmesg_ring_t *ring, size_t index);
size_t dmesg_ring_count(const dmesg_ring_t *ring);

#endif // DMESG_RING_H
