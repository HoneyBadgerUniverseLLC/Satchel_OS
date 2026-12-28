#include "core/dmesg_ring.h"
#include <string.h>
#include <stdint.h>

void dmesg_ring_push(dmesg_ring_t *ring, uint32_t timestamp, const char *msg) {
    if (!ring || !msg) return;

    // Calculate the next slot
    size_t slot = ring->head;
    ring->head = (ring->head + 1) % DMESG_RING_LINES;

    // If we're overwriting an existing entry, increment count only if we weren't full
    if (ring->count < DMESG_RING_LINES) {
        ring->count++;
    }

    // Store the timestamp
    ring->entries[slot].timestamp = timestamp;

    // Copy message with truncation at 95 characters to ensure null termination
    size_t len = strlen(msg);
    if (len >= DMESG_RING_LINE_SZ - 1) {
        len = DMESG_RING_LINE_SZ - 1;
    }
    memcpy(ring->entries[slot].message, msg, len);
    ring->entries[slot].message[len] = '\0';
}

const dmesg_entry_t *dmesg_ring_get(const dmesg_ring_t *ring, size_t index) {
    if (!ring || index >= ring->count) return NULL;

    // Convert oldest-first index to internal array index
    size_t internal_index = (ring->head + DMESG_RING_LINES - ring->count + index) % DMESG_RING_LINES;
    return &ring->entries[internal_index];
}

size_t dmesg_ring_count(const dmesg_ring_t *ring) {
    if (!ring) return 0;
    return ring->count;
}
