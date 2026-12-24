// SPDX-License-Identifier: GPL-3.0-only
#include "test_util.h"
#include "core/audio_levels.h"

void test_audio_levels(void) {
    CHECK_EQ(audio_gain(0), 0);
    CHECK_EQ(audio_gain(50), 128);
    CHECK_EQ(audio_gain(100), 256);
    CHECK_EQ(audio_gain(101), 256);
    for (unsigned i = 0; i < 256; ++i) {
        CHECK_EQ(audio_scaled((uint8_t)i, 256), i);
        CHECK_EQ(audio_scaled((uint8_t)i, 0), 128);
        int diff = (int)audio_scaled((uint8_t)i, 128) - 128;
        CHECK(diff == ((int)i - 128) / 2);
    }
    CHECK_EQ(audio_pcm16(0, 100), 128);
    CHECK_EQ(audio_pcm16(25600, 100), 228);
    CHECK_EQ(audio_pcm16(-25600, 100), 28);
    CHECK_EQ(audio_pcm16(32767, 100), 255);
    CHECK_EQ(audio_pcm16(-32768, 100), 0);
    CHECK_EQ(audio_pcm16(32767, 150), 255);
    CHECK_EQ(audio_pcm16(-32768, 150), 0);
    CHECK_EQ(audio_pcm16(32767, 0), 128);
    CHECK_EQ(audio_pcm16(12345, 50), 152);
    CHECK_EQ(audio_pcm16(-12345, 50), 104);
    unsigned v = 55;
    CHECK(audio_level_parse("0", &v) && v == 0);
    CHECK(audio_level_parse("100", &v) && v == 100);
    CHECK(!audio_level_parse("101", &v) && v == 100);
    CHECK(!audio_level_parse("-1", &v));
    CHECK(!audio_level_parse("99999999999999999999", &v));
    CHECK(!audio_level_parse("50junk", &v));
    CHECK(!audio_level_parse("", &v));
    CHECK(!audio_level_parse(NULL, &v));
}
