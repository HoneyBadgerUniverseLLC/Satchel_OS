#include "core/dmesg_ring.h"
#include "test_util.h"
#include <string.h>

void test_dmesg_ring(void) {
    dmesg_ring_t ring = {0};
    CHECK_EQ(dmesg_ring_count(&ring), 0);
    CHECK(dmesg_ring_get(&ring, 0) == NULL);
    dmesg_ring_push(&ring, 0, NULL);
    CHECK_EQ(dmesg_ring_count(&ring), 0);
    for (unsigned i = 0; i < DMESG_RING_LINES * 3; ++i)
        dmesg_ring_push(&ring, i, "log");
    CHECK_EQ(dmesg_ring_count(&ring), DMESG_RING_LINES);
    for (size_t i = 0; i < DMESG_RING_LINES; ++i) {
        const dmesg_entry_t *entry = dmesg_ring_get(&ring, i);
        CHECK(entry != NULL);
        CHECK_EQ(entry->timestamp, DMESG_RING_LINES * 2 + i);
        CHECK_STR_EQ(entry->message, "log");
    }
    CHECK(dmesg_ring_get(&ring, DMESG_RING_LINES) == NULL);
    char long_message[200];
    memset(long_message, 'x', sizeof long_message - 1);
    long_message[sizeof long_message - 1] = '\0';
    dmesg_ring_push(&ring, 1234, long_message);
    CHECK_EQ(strlen(dmesg_ring_get(&ring, DMESG_RING_LINES - 1)->message), DMESG_RING_LINE_SZ - 1);
    CHECK_EQ(dmesg_ring_get(&ring, DMESG_RING_LINES - 1)->timestamp, 1234);
}
