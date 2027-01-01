/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Unit tests for 16-step Motion Lanes (1-2), 64-pt FL-AUTO interpolation,
 * and optional backward-compatible TLV tags 0x0010 / 0x0011. */

#include "fl_v2/fl_auto_lane.h"
#include "fl_v2/fl_core.h"
#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_tlv.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fails = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL: %s (%s:%d)\n", (msg), __FILE__, __LINE__); \
        ++g_fails; \
    } \
} while (0)

static void test_auto_lane_interp(void)
{
    fl_auto_lane_t lane;
    float v0, v_mid, v_end;
    uint32_t i;

    fl_auto_lane_init(&lane);
    CHECK(lane.enabled == 0u, "auto_lane default disabled");
    CHECK(fabsf(lane.points[0] - 0.5f) < 1e-6f, "auto_lane default point 0.5");

    /* Ramp 0..1 across 64 points */
    for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
        lane.points[i] = (float)i / (float)(FL_AUTO_LANE_POINTS - 1u);
    }
    lane.enabled = 1u;
    lane.rate_bars = 1.0f; /* 4 beats @ 120 BPM = 2.0 s = 96000 frames @ 48k */

    v0 = fl_auto_lane_process(&lane, 48000.0, 120.0f, 0u);
    CHECK(fabsf(v0 - 0.0f) < 1e-4f, "auto_lane start ~0.0");

    v_mid = fl_auto_lane_process(&lane, 48000.0, 120.0f, 48000u);
    CHECK(v_mid > 0.45f && v_mid < 0.56f, "auto_lane midpoint ~0.5");

    v_end = fl_auto_lane_process(&lane, 48000.0, 120.0f, 48000u);
    CHECK(v_end >= 0.0f && v_end < 0.05f, "auto_lane wraps cleanly at loop end");

    fl_auto_lane_clear(&lane);
    CHECK(fabsf(lane.points[10] - 0.5f) < 1e-6f && lane.phase == 0.0, "auto_lane clear resets");
}

static void test_core_motion_auto_tlv_roundtrip(void)
{
    fl_core_config_t cfg = fl_core_default_config(48000.0, 512u);
    fl_core_t *c1;
    fl_core_t *c2;
    uint8_t buf[4096];
    size_t sz;
    uint32_t i;
    float out_l[256], out_r[256];
    fl_tlv_status_t st;

    fl_engines_attach_config(&cfg);
    c1 = fl_core_create(&cfg);
    c2 = fl_core_create(&cfg);
    CHECK(c1 != NULL && c2 != NULL, "core instances created");
    if (c1 == NULL || c2 == NULL) {
        fl_core_destroy(c1);
        fl_core_destroy(c2);
        return;
    }

    fl_core_set_motion_config(c1, 0u, 0u, 1, 12u, 0.5f, 0.2f);
    fl_core_set_motion_config(c1, 0u, 1u, 1, 16u, 0.25f, 0.4f);
    for (i = 0u; i < 16u; ++i) {
        fl_core_set_motion_step(c1, 0u, 0u, i, -1.0f + (float)i / 7.5f);
        fl_core_set_motion_step(c1, 0u, 1u, i, (i & 1u) ? 0.75f : -0.75f);
    }

    fl_core_set_auto_lane_config(c1, 0u, 1, (uint32_t)FL_PARAM_MACRO_0, 1.0f);
    for (i = 0u; i < FL_AUTO_LANE_POINTS; ++i) {
        fl_core_set_auto_lane_point(c1, 0u, i, (float)i / (float)(FL_AUTO_LANE_POINTS - 1u));
    }

    /* Render a note to verify RT audio path processes motion + auto_lane cleanly */
    fl_core_note_on(c1, 60u, 100u);
    fl_core_process(c1, out_l, out_r, 256u);
    for (i = 0u; i < 256u; ++i) {
        CHECK(isfinite(out_l[i]) && isfinite(out_r[i]), "RT output finite with motion+auto");
    }

    sz = fl_core_save_state(c1, buf, sizeof(buf));
    CHECK(sz > FL_TLV_HEADER_BYTES && sz <= sizeof(buf), "TLV save succeeded");

    st = fl_core_load_state(c2, buf, sz);
    CHECK(st == FL_TLV_OK, "TLV load returned OK");

    CHECK(fabsf(fl_core_get_motion_step(c2, 0u, 0u, 0u) - (-1.0f)) < 1e-5f, "motion L0 step0 roundtrip");
    CHECK(fabsf(fl_core_get_motion_step(c2, 0u, 1u, 1u) - 0.75f) < 1e-5f, "motion L1 step1 roundtrip");
    CHECK(fabsf(fl_core_get_auto_lane_point(c2, 0u, 0u) - 0.0f) < 1e-5f, "auto_lane pt0 roundtrip");
    CHECK(fabsf(fl_core_get_auto_lane_point(c2, 0u, 63u) - 1.0f) < 1e-5f, "auto_lane pt63 roundtrip");

    /* Malformed bounds rejection: corrupt lane record CRC check */
    buf[sz - 1u] ^= 0x5Au;
    CHECK(fl_core_load_state(c2, buf, sz) == FL_TLV_ERR_BAD_CRC, "corrupt TLV rejected");

    fl_core_destroy(c1);
    fl_core_destroy(c2);
}

static void test_tlv_malformed_motion_bounds(void)
{
    fl_tlv_snapshot_t snap;
    uint8_t buf[256];
    uint32_t crc;

    /* Craft a minimal TLV with FL_TLV_TAG_MOTION_LANE having invalid lane index 5 */
    memset(buf, 0, sizeof(buf));
    memcpy(buf, FL_TLV_MAGIC_BYTES, 4u);
    buf[4] = (uint8_t)FL_TLV_VERSION;
    /* payload length = 80 (4 hdr + 76 data) */
    buf[8] = 80u;
    /* record tag = 0x0010, len = 76 */
    buf[16] = 0x10u; buf[17] = 0x00u;
    buf[18] = 76u;   buf[19] = 0x00u;
    buf[20] = 5u;    /* invalid lane index (>= 2) */
    buf[22] = 16u;   /* valid length */
    crc = fl_tlv_crc32(buf + 16u, 80u);
    buf[12] = (uint8_t)(crc & 0xFFu);
    buf[13] = (uint8_t)((crc >> 8u) & 0xFFu);
    buf[14] = (uint8_t)((crc >> 16u) & 0xFFu);
    buf[15] = (uint8_t)((crc >> 24u) & 0xFFu);

    CHECK(fl_tlv_decode_snapshot(buf, 96u, &snap) == FL_TLV_ERR_OUT_OF_RANGE,
          "out-of-range motion lane index rejected");
}

int main(void)
{
    test_auto_lane_interp();
    test_core_motion_auto_tlv_roundtrip();
    test_tlv_malformed_motion_bounds();
    if (g_fails != 0) {
        fprintf(stderr, "test_motion_auto_tlv: %d failure(s)\n", g_fails);
        return 1;
    }
    printf("test_motion_auto_tlv: ALL PASS\n");
    return 0;
}
