/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Deep Engine Parity defaults, deterministic generators & little-endian TLV codec. */

#include "fl_v2/fl_deep_parity.h"

#include <math.h>
#include <string.h>

static uint32_t dp_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xD339A717u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static void dp_init_wseq_slot(fl_wseq_user_cfg_t *w, uint32_t slot)
{
    uint32_t i;
    w->sync_div = (uint8_t)(2u + (slot & 3u));
    w->dice_seed = 0x57530001u + slot * 0x101u;
    w->wave.length = 16u; w->wave.dir = (uint8_t)(slot & 3u);
    w->timing.length = (uint8_t)(12u + (slot & 3u)); w->timing.dir = 0u;
    w->pitch.length = (uint8_t)(10u + ((slot * 2u) % 7u)); w->pitch.fit_scale = 1u;
    w->shape.length = 8u; w->shape.dir = 2u;
    w->prob.length = 12u; w->prob.dir = 0u;
    for (i = 0u; i < FL_DEEP_WSEQ_STEPS; ++i) {
        w->wave.val[i] = (uint8_t)((i * 2u + slot * 4u) & 31u);
        w->timing.val[i] = (uint8_t)(1u + ((i + slot) % 5u));
        w->pitch.val[i] = (uint8_t)(24u + (int)((i * 3u) % 13u));
        w->shape.val[i] = (uint8_t)((i + slot) & 3u);
        w->prob.val[i] = (uint8_t)(75u + ((i * 7u) % 26u));
    }
}

void fl_deep_parity_init(fl_deep_parity_state_t *st)
{
    uint32_t i;
    if (st == NULL) { return; }
    memset(st, 0, sizeof(*st));
    for (i = 0u; i < FL_DEEP_WSEQ_SLOTS; ++i) {
        dp_init_wseq_slot(&st->wseq[i], i);
    }
    st->slice.active_slices = 16u;
    st->slice.time_lock = 1u;
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        st->slice.slices[i].gain_q7 = 110u;
        st->slice.slices[i].start_pct = (uint8_t)((i * 100u) / FL_DEEP_SLICE_COUNT);
        st->slice.slices[i].choke_grp = (uint8_t)((i == 5u || i == 7u) ? 1u : 0u);
    }
    st->b3.bars[0] = 8u; st->b3.bars[1] = 8u; st->b3.bars[2] = 8u;
    st->b3.bars[3] = 4u; st->b3.bars[4] = 2u; st->b3.bars[5] = 0u;
    st->b3.bars[6] = 0u; st->b3.bars[7] = 0u; st->b3.bars[8] = 0u;
    st->subh.div[0] = 2u; st->subh.div[1] = 3u; st->subh.div[2] = 5u; st->subh.div[3] = 7u;
    st->subh.lvl[0] = 110u; st->subh.lvl[1] = 88u; st->subh.lvl[2] = 64u; st->subh.lvl[3] = 48u;
    st->seeds.traj_mode = 1u;
    st->seeds.wp_x[0] = 0.15f; st->seeds.wp_y[0] = 0.20f;
    st->seeds.wp_x[1] = 0.85f; st->seeds.wp_y[1] = 0.25f;
    st->seeds.wp_x[2] = 0.78f; st->seeds.wp_y[2] = 0.82f;
    st->seeds.wp_x[3] = 0.22f; st->seeds.wp_y[3] = 0.78f;
    st->vec.loop_mode = 2u;
    st->vec.stage_x[0] = -0.8f; st->vec.stage_y[0] = -0.6f; st->vec.stage_ms[0] = 240u;
    st->vec.stage_x[1] =  0.8f; st->vec.stage_y[1] = -0.4f; st->vec.stage_ms[1] = 420u;
    st->vec.stage_x[2] =  0.6f; st->vec.stage_y[2] =  0.8f; st->vec.stage_ms[2] = 650u;
    st->vec.stage_x[3] = -0.5f; st->vec.stage_y[3] =  0.7f; st->vec.stage_ms[3] = 500u;
}

void fl_deep_parity_wseq_dice(fl_wseq_user_cfg_t *cfg, uint32_t seed)
{
    uint32_t rng = seed ? seed : 0xD1CE2027u;
    uint32_t i;
    if (cfg == NULL) { return; }
    cfg->dice_seed = rng;
    for (i = 0u; i < FL_DEEP_WSEQ_STEPS; ++i) {
        cfg->wave.val[i] = (uint8_t)(dp_rng(&rng) & 31u);
        cfg->timing.val[i] = (uint8_t)(1u + (dp_rng(&rng) % 6u));
        cfg->pitch.val[i] = (uint8_t)(12u + (dp_rng(&rng) % 25u));
        cfg->shape.val[i] = (uint8_t)(dp_rng(&rng) & 3u);
        cfg->prob.val[i] = (uint8_t)(55u + (dp_rng(&rng) % 46u));
    }
}

void fl_deep_parity_slice_auto_chop(fl_slice_pro_cfg_t *cfg, uint32_t num_slices)
{
    uint32_t n = (num_slices >= 2u && num_slices <= FL_DEEP_SLICE_COUNT) ? num_slices : FL_DEEP_SLICE_COUNT;
    uint32_t i;
    if (cfg == NULL) { return; }
    cfg->active_slices = (uint8_t)n;
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        cfg->slices[i].start_pct = (i < n) ? (uint8_t)((i * 100u) / n) : 99u;
        cfg->slices[i].pitch_st = 0;
        cfg->slices[i].gain_q7 = 112u;
        cfg->slices[i].reverse = 0u;
    }
}

static void dp_wr_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8u); }
static void dp_wr_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8u) & 0xFFu);
    p[2] = (uint8_t)((v >> 16u) & 0xFFu); p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}
static uint16_t dp_rd_u16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8u)); }
static uint32_t dp_rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) | ((uint32_t)p[2] << 16u) | ((uint32_t)p[3] << 24u);
}

size_t fl_deep_parity_save_tlv(const fl_deep_parity_state_t *st, uint8_t *buf, size_t cap)
{
    size_t pos = 0u;
    uint32_t s, i;
    if (st == NULL || buf == NULL || cap < 560u) { return 0u; }
    dp_wr_u16(buf + pos, (uint16_t)FL_DEEP_PARITY_TAG); pos += 2u;
    dp_wr_u16(buf + pos, 1u); pos += 2u; /* version 1 */
    buf[pos++] = st->wseq_active_slot;
    for (s = 0u; s < FL_DEEP_WSEQ_SLOTS; ++s) {
        const fl_wseq_user_cfg_t *w = &st->wseq[s];
        const fl_wseq_lane_cfg_t *lanes[5] = { &w->wave, &w->timing, &w->pitch, &w->shape, &w->prob };
        uint32_t l;
        buf[pos++] = w->sync_div;
        dp_wr_u32(buf + pos, w->dice_seed); pos += 4u;
        for (l = 0u; l < 5u; ++l) {
            buf[pos++] = lanes[l]->length;
            buf[pos++] = lanes[l]->loop_start;
            buf[pos++] = lanes[l]->dir;
            buf[pos++] = lanes[l]->fit_scale;
            memcpy(buf + pos, lanes[l]->val, FL_DEEP_WSEQ_STEPS);
            pos += FL_DEEP_WSEQ_STEPS;
        }
    }
    buf[pos++] = st->slice.time_lock;
    buf[pos++] = st->slice.lazy_chop;
    buf[pos++] = st->slice.active_slices;
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        buf[pos++] = (uint8_t)st->slice.slices[i].pitch_st;
        buf[pos++] = st->slice.slices[i].gain_q7;
        buf[pos++] = st->slice.slices[i].reverse;
        buf[pos++] = st->slice.slices[i].choke_grp;
        buf[pos++] = st->slice.slices[i].start_pct;
    }
    buf[pos++] = st->b3.custom_en;
    memcpy(buf + pos, st->b3.bars, FL_DEEP_B3_BARS); pos += FL_DEEP_B3_BARS;
    buf[pos++] = st->b3.cv_mode;
    buf[pos++] = st->b3.leslie_mic;
    buf[pos++] = st->subh.custom_en;
    memcpy(buf + pos, st->subh.div, FL_DEEP_SUBH_DIVS); pos += FL_DEEP_SUBH_DIVS;
    memcpy(buf + pos, st->subh.lvl, FL_DEEP_SUBH_DIVS); pos += FL_DEEP_SUBH_DIVS;
    buf[pos++] = st->seeds.traj_mode;
    buf[pos++] = st->seeds.env_mode;
    for (i = 0u; i < FL_DEEP_SEED_WPS; ++i) {
        buf[pos++] = (uint8_t)(fminf(fmaxf(st->seeds.wp_x[i], 0.0f), 1.0f) * 255.0f);
        buf[pos++] = (uint8_t)(fminf(fmaxf(st->seeds.wp_y[i], 0.0f), 1.0f) * 255.0f);
    }
    buf[pos++] = st->vec.loop_mode;
    for (i = 0u; i < FL_DEEP_VEC_STAGES; ++i) {
        buf[pos++] = (uint8_t)(fminf(fmaxf(0.5f * (st->vec.stage_x[i] + 1.0f), 0.0f), 1.0f) * 255.0f);
        buf[pos++] = (uint8_t)(fminf(fmaxf(0.5f * (st->vec.stage_y[i] + 1.0f), 0.0f), 1.0f) * 255.0f);
        dp_wr_u16(buf + pos, st->vec.stage_ms[i]); pos += 2u;
    }
    return pos;
}

int fl_deep_parity_load_tlv(fl_deep_parity_state_t *st, const uint8_t *buf, size_t len)
{
    size_t pos = 0u;
    uint32_t s, i;
    if (st == NULL || buf == NULL || len < 540u) { return -1; }
    if (dp_rd_u16(buf + pos) != (uint16_t)FL_DEEP_PARITY_TAG) { return -2; }
    pos += 2u;
    if (dp_rd_u16(buf + pos) != 1u) { return -3; }
    pos += 2u;
    st->wseq_active_slot = (uint8_t)(buf[pos++] % FL_DEEP_WSEQ_SLOTS);
    for (s = 0u; s < FL_DEEP_WSEQ_SLOTS; ++s) {
        fl_wseq_user_cfg_t *w = &st->wseq[s];
        fl_wseq_lane_cfg_t *lanes[5] = { &w->wave, &w->timing, &w->pitch, &w->shape, &w->prob };
        uint32_t l;
        w->sync_div = (uint8_t)(buf[pos++] & 7u);
        w->dice_seed = dp_rd_u32(buf + pos); pos += 4u;
        for (l = 0u; l < 5u; ++l) {
            uint8_t ln = buf[pos++];
            lanes[l]->length = (ln >= 1u && ln <= FL_DEEP_WSEQ_STEPS) ? ln : 16u;
            lanes[l]->loop_start = (uint8_t)(buf[pos++] & 15u);
            lanes[l]->dir = (uint8_t)(buf[pos++] & 3u);
            lanes[l]->fit_scale = (uint8_t)(buf[pos++] ? 1u : 0u);
            memcpy(lanes[l]->val, buf + pos, FL_DEEP_WSEQ_STEPS);
            pos += FL_DEEP_WSEQ_STEPS;
        }
    }
    st->slice.time_lock = (uint8_t)(buf[pos++] ? 1u : 0u);
    st->slice.lazy_chop = (uint8_t)(buf[pos++] ? 1u : 0u);
    {
        uint8_t ac = buf[pos++];
        st->slice.active_slices = (ac >= 1u && ac <= FL_DEEP_SLICE_COUNT) ? ac : 16u;
    }
    for (i = 0u; i < FL_DEEP_SLICE_COUNT; ++i) {
        int8_t pt = (int8_t)buf[pos++];
        if (pt < -24) { pt = -24; }
        if (pt > 24) { pt = 24; }
        st->slice.slices[i].pitch_st = pt;
        st->slice.slices[i].gain_q7 = (uint8_t)(buf[pos++] & 127u);
        st->slice.slices[i].reverse = (uint8_t)(buf[pos++] ? 1u : 0u);
        st->slice.slices[i].choke_grp = (uint8_t)(buf[pos++] % 5u);
        {
            uint8_t sp = buf[pos++];
            st->slice.slices[i].start_pct = (sp <= 99u) ? sp : 99u;
        }
    }
    st->b3.custom_en = (uint8_t)(buf[pos++] ? 1u : 0u);
    for (i = 0u; i < FL_DEEP_B3_BARS; ++i) {
        uint8_t b = buf[pos++];
        st->b3.bars[i] = (b <= 8u) ? b : 8u;
    }
    st->b3.cv_mode = (uint8_t)(buf[pos++] & 7u);
    st->b3.leslie_mic = (uint8_t)(buf[pos++] & 3u);
    st->subh.custom_en = (uint8_t)(buf[pos++] ? 1u : 0u);
    for (i = 0u; i < FL_DEEP_SUBH_DIVS; ++i) {
        uint8_t d = buf[pos++];
        st->subh.div[i] = (d >= 1u && d <= 16u) ? d : 1u;
    }
    for (i = 0u; i < FL_DEEP_SUBH_DIVS; ++i) {
        st->subh.lvl[i] = (uint8_t)(buf[pos++] & 127u);
    }
    st->seeds.traj_mode = (uint8_t)(buf[pos++] % 3u);
    st->seeds.env_mode = (uint8_t)(buf[pos++] & 3u);
    for (i = 0u; i < FL_DEEP_SEED_WPS; ++i) {
        st->seeds.wp_x[i] = (float)buf[pos++] * (1.0f / 255.0f);
        st->seeds.wp_y[i] = (float)buf[pos++] * (1.0f / 255.0f);
    }
    st->vec.loop_mode = (uint8_t)(buf[pos++] % 3u);
    for (i = 0u; i < FL_DEEP_VEC_STAGES; ++i) {
        st->vec.stage_x[i] = (float)buf[pos++] * (2.0f / 255.0f) - 1.0f;
        st->vec.stage_y[i] = (float)buf[pos++] * (2.0f / 255.0f) - 1.0f;
        {
            uint16_t ms = dp_rd_u16(buf + pos); pos += 2u;
            st->vec.stage_ms[i] = (ms < 10u) ? 10u : ((ms > 4000u) ? 4000u : ms);
        }
    }
    return 0;
}
