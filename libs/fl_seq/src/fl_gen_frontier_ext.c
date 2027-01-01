/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room ports of solo-authored frontier seq kernels:
 * MAP-Elites 6x6 QD archive, Kuramoto Chimera / Izhikevich SNN,
 * Hilbert curve d2xy Tonnetz walk, and concurrent 12-place Petri Net. */

#include "fl_gen_internal.h"

#include <math.h>
#include <string.h>

#ifndef FL_TAU_F
#define FL_TAU_F 6.28318530717958647692f
#endif

extern uint32_t fl_witek_score_16(const uint8_t hit[16]);

#define FL_ME_BINS 6u

typedef struct fl_me_cell {
    uint8_t valid;
    int16_t fitness;
    uint8_t hit[16];
    uint8_t deg[16];
} fl_me_cell_t;

static uint32_t fr_rng(uint32_t *s)
{
    uint32_t x = (*s != 0u) ? *s : 0xA3C59AC3u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static int16_t me_fitness(const uint8_t hit[16], const uint8_t deg[16])
{
    int16_t fit = 0;
    int32_t prev = -1;
    uint32_t i;
    for (i = 0u; i < 16u; ++i) {
        if (!hit[i]) { continue; }
        if ((i & 3u) == 0u) { fit += 8; }
        if (deg[i] == 0u || deg[i] == 4u) { fit += 6; }
        if (prev >= 0) {
            int32_t iv = (int32_t)deg[i] - prev;
            if (iv < 0) { iv = -iv; }
            if (iv >= 1 && iv <= 2) { fit += 9; }
            else if (iv >= 5) { fit -= 4; }
        }
        prev = (int32_t)deg[i];
    }
    return fit;
}

static void me_populate(fl_me_cell_t archive[FL_ME_BINS][FL_ME_BINS], uint32_t iters, uint32_t seed)
{
    uint32_t rng = 0x517CC1B7u ^ (seed * 2654435761u);
    uint32_t it;
    memset(archive, 0, sizeof(fl_me_cell_t) * FL_ME_BINS * FL_ME_BINS);
    for (it = 0u; it < iters; ++it) {
        uint8_t hit[16], deg[16];
        uint32_t rx = fr_rng(&rng) % FL_ME_BINS;
        uint32_t ry = fr_rng(&rng) % FL_ME_BINS;
        uint32_t nhits = 0u, p, dbin, sc, sbin;
        int16_t fit;
        if (archive[rx][ry].valid && (fr_rng(&rng) % 100u) < 60u) {
            uint32_t k = 1u + (fr_rng(&rng) % 4u), m;
            memcpy(hit, archive[rx][ry].hit, 16u);
            memcpy(deg, archive[rx][ry].deg, 16u);
            for (m = 0u; m < k; ++m) {
                uint32_t idx = fr_rng(&rng) & 15u;
                hit[idx] ^= 1u;
                deg[idx] = (uint8_t)((deg[idx] + (fr_rng(&rng) % 3u) + 6u) % 7u);
            }
        } else {
            uint32_t dens = 15u + (fr_rng(&rng) % 75u);
            for (p = 0u; p < 16u; ++p) {
                hit[p] = ((fr_rng(&rng) % 100u) < dens) ? 1u : 0u;
                deg[p] = (uint8_t)(fr_rng(&rng) % 7u);
            }
        }
        for (p = 0u; p < 16u; ++p) { nhits += hit[p]; }
        dbin = (nhits * (FL_ME_BINS - 1u)) / 16u;
        sc = fl_witek_score_16(hit);
        sbin = (sc >= 15u) ? (FL_ME_BINS - 1u) : ((sc * (FL_ME_BINS - 1u)) / 15u);
        fit = me_fitness(hit, deg);
        if (!archive[dbin][sbin].valid || fit > archive[dbin][sbin].fitness) {
            archive[dbin][sbin].valid = 1u;
            archive[dbin][sbin].fitness = fit;
            memcpy(archive[dbin][sbin].hit, hit, 16u);
            memcpy(archive[dbin][sbin].deg, deg, 16u);
        }
    }
}

static const fl_me_cell_t *me_pick_nearest(const fl_me_cell_t archive[FL_ME_BINS][FL_ME_BINS],
                                           uint32_t bx, uint32_t by)
{
    const fl_me_cell_t *pick = &archive[bx % FL_ME_BINS][by % FL_ME_BINS];
    if (!pick->valid) {
        int32_t best_d = 999;
        uint32_t x, y;
        for (x = 0u; x < FL_ME_BINS; ++x) {
            for (y = 0u; y < FL_ME_BINS; ++y) {
                int32_t dx, dy;
                if (!archive[x][y].valid) { continue; }
                dx = (int32_t)x - (int32_t)(bx % FL_ME_BINS); if (dx < 0) { dx = -dx; }
                dy = (int32_t)y - (int32_t)(by % FL_ME_BINS); if (dy < 0) { dy = -dy; }
                if (dx + dy < best_d) { best_d = dx + dy; pick = &archive[x][y]; }
            }
        }
    }
    return pick;
}

static void hilbert_d2xy(uint32_t n, uint32_t d, uint32_t *x, uint32_t *y)
{
    uint32_t s, t = d;
    *x = 0u; *y = 0u;
    for (s = 1u; s < n; s <<= 1u) {
        uint32_t rx = 1u & (t >> 1u);
        uint32_t ry = 1u & (t ^ rx);
        if (ry == 0u) {
            uint32_t tmp;
            if (rx == 1u) { *x = s - 1u - *x; *y = s - 1u - *y; }
            tmp = *x; *x = *y; *y = tmp;
        }
        *x += s * rx;
        *y += s * ry;
        t >>= 2u;
    }
}

int fl_gen_run_frontier_ext(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len, i, rng;
    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    len = fl_gen_clamp_len(cfg->length);
    rng = cfg->seed ^ (track * 0x27D4EB2Du + 0x71D3u);
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);

    switch (cfg->algo) {
    case FL_GEN_ALGO_MAPEL: {
        fl_me_cell_t arch[FL_ME_BINS][FL_ME_BINS];
        const fl_me_cell_t *cell;
        uint32_t db = (uint32_t)(cfg->density * (float)(FL_ME_BINS - 1u));
        uint32_t sb = (uint32_t)(cfg->groove_amount * (float)(FL_ME_BINS - 1u));
        me_populate(arch, 96u, cfg->seed);
        cell = me_pick_nearest(arch, db, sb);
        for (i = 0u; i < len; ++i) {
            if (cell->hit[i & 15u]) {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, (int32_t)cell->deg[i & 15u]);
                st.velocity = (uint8_t)((i % 4u == 0u) ? 114u : 90u);
                st.gate_pct = 55u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
            }
        }
        return 1;
    }
    case FL_GEN_ALGO_CHIMR: {
        float ph[8], dph[8];
        float v = -65.0f, u = -13.0f;
        uint32_t k, j;
        for (k = 0u; k < 8u; ++k) { ph[k] = FL_TAU_F * (float)k / 8.0f + 0.1f * (float)(track & 3u); }
        for (i = 0u; i < len; ++i) {
            uint32_t hits = 0u;
            int spiked = 0;
            uint32_t sub;
            for (k = 0u; k < 8u; ++k) {
                float sum = 0.0f;
                for (j = 0u; j < 8u; ++j) {
                    float g = 1.0f + 0.99f * cosf(FL_TAU_F * (float)j / 8.0f);
                    sum += g * sinf(ph[(k + j) & 7u] - ph[k] - 1.45f);
                }
                dph[k] = 0.25f + 0.14f * sum;
            }
            for (k = 0u; k < 8u; ++k) {
                float prev = ph[k];
                ph[k] += dph[k];
                if (floorf(prev / FL_TAU_F) != floorf(ph[k] / FL_TAU_F)) { hits |= (1u << k); }
            }
            for (sub = 0u; sub < 8u; ++sub) {
                float I = 8.0f + cfg->density * 6.0f + ((float)(fr_rng(&rng) & 15u) - 7.0f) * 0.2f;
                v += 0.5f * (0.04f * v * v + 5.0f * v + 140.0f - u + I);
                u += 0.5f * (0.02f * (0.20f * v - u));
                if (v >= 30.0f) { v = -65.0f; u += 8.0f; spiked = 1; }
                if (!(v >= -120.0f && v <= 120.0f)) { v = -65.0f; u = -13.0f; }
            }
            if ((hits != 0u) || spiked) {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, (int32_t)((hits + i) % 8u));
                st.velocity = spiked ? 116u : 84u;
                st.gate_pct = 52u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
            }
        }
        return 1;
    }
    case FL_GEN_ALGO_HILBR: {
        for (i = 0u; i < len; ++i) {
            uint32_t hx = 0u, hy = 0u;
            fl_seq_step_t st;
            hilbert_d2xy(8u, i & 63u, &hx, &hy);
            fl_gen_step_clear(&st);
            st.active = (((hx + hy) & 1u) == 0u) || ((fr_rng(&rng) % 100u) < (uint32_t)(cfg->density * 60.0f));
            st.note = fl_gen_quantize_note((int32_t)cfg->root_note + (int32_t)(hx * 7u + hy * 4u) % 24,
                                           cfg->root_note, cfg->scale);
            st.velocity = (uint8_t)(64u + hy * 8u);
            st.gate_pct = 60u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            if (st.active) { (void)fl_seq_set_step(seq, track, i, &st); }
        }
        return 1;
    }
    case FL_GEN_ALGO_PETRI: {
        uint8_t mark[12];
        uint8_t next_m[12];
        uint32_t p;
        memset(mark, 0, sizeof(mark));
        mark[0] = 1u; mark[4] = 1u; mark[8] = 1u;
        for (i = 0u; i < len; ++i) {
            uint8_t fired = 0u;
            memcpy(next_m, mark, sizeof(mark));
            for (p = 0u; p < 12u; ++p) {
                uint32_t dst;
                if (!mark[p]) { continue; }
                if ((fr_rng(&rng) % 100u) >= 72u) { continue; }
                next_m[p]--;
                dst = (p + 1u + (track % 3u) + ((fr_rng(&rng) & 1u) ? 1u : 0u)) % 12u;
                next_m[dst]++;
                fired |= (uint8_t)(1u << (dst & 7u));
            }
            memcpy(mark, next_m, sizeof(mark));
            if (fired != 0u) {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, (int32_t)(fired % 7u));
                st.velocity = (uint8_t)(76u + (fired & 31u));
                st.gate_pct = 50u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
            }
        }
        return 1;
    }
    default:
        return 0;
    }
}
