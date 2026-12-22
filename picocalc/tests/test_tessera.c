#include "test_util.h"
#include "core/tessera_session.h"

void test_tessera(void) {
    static tg_grid g, loaded;
    tg_rule(&g, 0);
    g.wrap = 1;
    tg_pattern_load(&g, 0);
    tg_step(&g);
    CHECK_EQ(g.population, 4u);
    tg_pattern_load(&g, 1);
    CHECK_EQ(g.population, 3u);
    unsigned count = 0;
    for (unsigned y = 0; y < TG_N; y++)
        for (unsigned x = 0; x < TG_N; x++)
            count += tg_get(&g, x, y);
    CHECK_EQ(count, 3u);
    tg_step(&g);
    CHECK_EQ(g.population, 3u);
    static tg_tracker tracker;
    tg_pattern_load(&g, 4);
    tg_track_reset(&tracker, &g);
    for (unsigned i = 0; i < 4; i++) {
        tg_step(&g);
        tg_track_observe(&tracker, &g);
    }
    CHECK_EQ(tracker.period, 4u);
    CHECK_EQ(tracker.dx, 1);
    CHECK_EQ(tracker.dy, 1);
    for (unsigned p = 0; p < TG_PATTERN_COUNT; p++) {
        tg_pattern_load(&g, p);
        CHECK(g.population > 0);
    }
    tg_random(&g, 42);
    tg_random(&loaded, 42);
    CHECK(!memcmp(g.cells, loaded.cells, TG_BYTES));
    g.birth = 1;
    g.survive = 511;
    g.wrap = 0;
    tg_step(&g);
    char rule[22];
    tg_rule_text(511, 511, rule);
    CHECK(!strcmp(rule, "B012345678/S012345678"));
    uint8_t data[TG_SAVE_BYTES];
    tg_save_encode(&g, data);
    CHECK(tg_save_decode(&loaded, data, sizeof data));
    CHECK(!memcmp(g.cells, loaded.cells, TG_BYTES));
    CHECK_EQ(g.generation, loaded.generation);
    CHECK_EQ(g.population, loaded.population);
    CHECK_EQ(g.birth, loaded.birth);
    CHECK_EQ(g.survive, loaded.survive);
    CHECK_EQ(g.wrap, loaded.wrap);
    CHECK(!tg_save_decode(&loaded, data, sizeof data - 1));
    data[20] ^= 1;
    CHECK(!tg_save_decode(&loaded, data, sizeof data));
    CHECK(!memcmp(g.cells, loaded.cells, TG_BYTES));
    data[20] ^= 1;
    data[9] = 32;
    CHECK(!tg_save_decode(&loaded, data, sizeof data));
}
