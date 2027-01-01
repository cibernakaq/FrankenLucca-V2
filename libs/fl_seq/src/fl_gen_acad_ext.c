/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 by sole author cibernakaq) */
/* Clean-room ports of solo-authored academic seq kernels:
 * Factor Oracle, HMM Viterbi, Rohrmeier PCFG, Witek optimizer,
 * Schillinger resultants, Hawkes self-exciting process, Xenakis Weibull/Cauchy, Voss 1/f. */

#include "fl_gen_internal.h"
#include "fl_v2/fl_seq_kernels.h"

#include <math.h>
#include <string.h>

#ifndef FL_PI_F
#define FL_PI_F 3.14159265358979323846f
#endif

static uint32_t ac_rng(uint32_t *s)
{
    uint32_t x = (*s != 0u) ? *s : 0x9E3779B9u;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *s = x;
    return x;
}

static int32_t ac_clampi(int32_t v, int32_t lo, int32_t hi)
{
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

/* --- Factor Oracle (Assayag & Dubnov 2004) --- */
#define FL_FO_MAX_STATES 64u
#define FL_FO_ALPHA      12u

typedef struct fl_fo_state {
    uint16_t len;
    int16_t  slink[FL_FO_MAX_STATES];
    uint16_t lrs[FL_FO_MAX_STATES];
    uint8_t  sym[FL_FO_MAX_STATES];
    int16_t  trans[FL_FO_MAX_STATES][FL_FO_ALPHA];
} fl_fo_state_t;

static void fo_init(fl_fo_state_t *fo)
{
    uint32_t c;
    fo->len = 1u;
    fo->slink[0] = -1;
    fo->lrs[0] = 0u;
    fo->sym[0] = 0u;
    for (c = 0u; c < FL_FO_ALPHA; ++c) { fo->trans[0][c] = -1; }
}

static uint16_t fo_lcs(const fl_fo_state_t *fo, int32_t p, int32_t q)
{
    uint16_t k = 0u;
    while (p > 0 && q > 0 && fo->sym[p] == fo->sym[q] && k < 32u) {
        k++; p--; q--;
    }
    return k;
}

static void fo_append(fl_fo_state_t *fo, uint8_t sym)
{
    uint16_t i;
    uint8_t s;
    uint32_t c;
    int32_t k;
    if (fo->len >= FL_FO_MAX_STATES - 1u) { return; }
    i = fo->len;
    s = (uint8_t)(sym % FL_FO_ALPHA);
    fo->sym[i] = s;
    for (c = 0u; c < FL_FO_ALPHA; ++c) { fo->trans[i][c] = -1; }
    fo->trans[i - 1u][s] = (int16_t)i;
    k = fo->slink[i - 1u];
    while (k >= 0 && fo->trans[k][s] < 0) {
        fo->trans[k][s] = (int16_t)i;
        k = fo->slink[k];
    }
    if (k < 0) {
        fo->slink[i] = 0;
        fo->lrs[i] = 0u;
    } else {
        int16_t sf = fo->trans[k][s];
        fo->slink[i] = sf;
        fo->lrs[i] = fo_lcs(fo, (int32_t)i, (int32_t)sf);
    }
    fo->len = (uint16_t)(i + 1u);
}

/* --- Rohrmeier (2011) PCFG Tonal Expansion (zero heap) --- */
void fl_pcfg_expand(uint8_t sym, uint8_t depth, uint8_t sec_dom_pct, uint32_t *rng,
                    uint8_t *out, uint32_t *cnt, uint32_t max_out)
{
    uint32_t r;
    if (out == NULL || cnt == NULL || *cnt >= max_out) { return; }
    if (depth == 0u || sym >= 3u) {
        if (sym == 0u) { out[(*cnt)++] = 7u; }      /* T -> I */
        else if (sym == 1u) { out[(*cnt)++] = 6u; } /* D -> V */
        else if (sym == 2u) { out[(*cnt)++] = 5u; } /* S -> IV */
        else { out[(*cnt)++] = sym; }
        return;
    }
    r = ac_rng(rng) % 100u;
    if (sym == 0u) {
        if (r < 38u) {
            fl_pcfg_expand(0u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(1u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 68u) {
            fl_pcfg_expand(2u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(7u, 0u, sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 85u) {
            out[(*cnt)++] = 4u; /* vi */
        } else {
            out[(*cnt)++] = 7u; /* I */
        }
    } else if (sym == 1u) {
        if (r < 42u) {
            fl_pcfg_expand(2u, (uint8_t)(depth - 1u), sec_dom_pct, rng, out, cnt, max_out);
            fl_pcfg_expand(6u, 0u, sec_dom_pct, rng, out, cnt, max_out);
        } else if (r < 42u + (uint32_t)sec_dom_pct) {
            out[(*cnt)++] = 8u; /* V/V */
            if (*cnt < max_out) { out[(*cnt)++] = 6u; }
        } else {
            out[(*cnt)++] = 6u;
        }
    } else {
        if (r < 45u) { out[(*cnt)++] = 5u; }
        else if (r < 80u) { out[(*cnt)++] = 3u; } /* ii */
        else {
            out[(*cnt)++] = 5u;
            if (*cnt < max_out) { out[(*cnt)++] = 3u; }
        }
    }
}

/* --- HMM Viterbi Harmonic Decoder (Raphael & Stoddard 2004) --- */
#define FL_HMM_STATES 12u

static void hmm_viterbi_decode(const uint8_t pc_hist[16][12], uint32_t nbars, uint8_t out_path[16])
{
    static const uint16_t k_chord_mask[FL_HMM_STATES] = {
        0x0891u, 0x0A24u, 0x0890u, 0x0221u, 0x0884u, 0x0211u,
        0x0824u, 0x0244u, 0x0910u, 0x0424u, 0x0121u, 0x0111u
    };
    static const int16_t k_trans[FL_HMM_STATES][FL_HMM_STATES] = {
        { 12, 16,  8, 22, 20, 18,  6, 10, 10, 12, 10, 10 },
        {  8,  6,  4, 14, 28,  6, 12, 10,  4,  6, 12,  4 },
        {  4,  8,  4, 18,  6, 22,  4,  4, 12,  6,  4,  4 },
        { 22, 16,  4,  8, 26,  6, 10, 14,  6, 10, 14,  8 },
        { 32,  4,  4, 10,  8, 20,  4,  4,  6, 10,  6,  8 },
        { 10, 22, 10, 20, 16,  6,  4, 12,  6,  8,  8,  8 },
        { 30,  4,  4,  6, 14,  8,  4,  4,  4,  4,  4,  4 },
        {  4,  4,  4,  6, 32,  4,  4,  4,  4,  4,  4,  4 },
        {  4,  4,  4,  8,  6, 30,  4,  4,  4,  4,  4,  4 },
        { 22,  6,  4, 20, 12,  6,  4,  4,  4,  6,  8, 12 },
        { 26,  6,  4,  8, 18,  6,  4,  4,  4,  8,  6, 10 },
        { 14,  4,  4,  8, 20,  4,  4,  4,  4, 18,  8,  6 }
    };
    int32_t dp[16][FL_HMM_STATES];
    uint8_t bt[16][FL_HMM_STATES];
    uint32_t b, st, pc, pr;
    int32_t best_end = -1000000;
    uint8_t cur_st = 0u;

    if (nbars == 0u) { return; }
    if (nbars > 16u) { nbars = 16u; }
    for (b = 0u; b < nbars; ++b) {
        for (st = 0u; st < FL_HMM_STATES; ++st) {
            int32_t em = 0;
            for (pc = 0u; pc < 12u; ++pc) {
                if (!pc_hist[b][pc]) { continue; }
                em += ((k_chord_mask[st] >> pc) & 1u)
                    ? (18 * (int32_t)pc_hist[b][pc]) : (-8 * (int32_t)pc_hist[b][pc]);
            }
            if (b == 0u) {
                dp[b][st] = em + (st == 0u ? 20 : 0);
                bt[b][st] = 0u;
            } else {
                int32_t best = -1000000;
                uint8_t bp = 0u;
                for (pr = 0u; pr < FL_HMM_STATES; ++pr) {
                    int32_t sc = dp[b - 1u][pr] + (int32_t)k_trans[pr][st] + em;
                    if (sc > best) { best = sc; bp = (uint8_t)pr; }
                }
                dp[b][st] = best;
                bt[b][st] = bp;
            }
        }
    }
    for (st = 0u; st < FL_HMM_STATES; ++st) {
        int32_t sc = dp[nbars - 1u][st] + (st == 0u ? 18 : 0);
        if (sc > best_end) { best_end = sc; cur_st = (uint8_t)st; }
    }
    out_path[nbars - 1u] = cur_st;
    {
        int32_t bi;
        for (bi = (int32_t)nbars - 2; bi >= 0; --bi) {
            out_path[bi] = bt[bi + 1][out_path[bi + 1]];
        }
    }
}

uint32_t fl_witek_score_16(const uint8_t hit[16])
{
    static const int8_t k_w[16] = { 0, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3, -1, -3, -2, -3 };
    uint32_t score = 0u, i;
    for (i = 0u; i < 16u; ++i) {
        uint32_t nxt = (i + 1u) & 15u;
        if (hit[i] && !hit[nxt] && k_w[nxt] > k_w[i]) {
            score += (uint32_t)(k_w[nxt] - k_w[i]);
        }
    }
    return score;
}

static void witek_optimize(uint8_t hit[16], uint8_t dens_pct, uint8_t tgt_pct, uint32_t seed)
{
    uint32_t rng = 0x3C6EF372u ^ (seed * 2654435761u);
    uint32_t target_hits, i, tgt_sc, cur_sc, it;
    memset(hit, 0, 16u);
    target_hits = (uint32_t)ac_clampi((int32_t)dens_pct * 10 / 100, 3, 10);
    for (i = 0u; i < 16u && target_hits > 0u; ++i) {
        if ((i & 1u) == 0u) { hit[i] = 1u; target_hits--; }
    }
    tgt_sc = ((uint32_t)tgt_pct * 14u) / 100u;
    cur_sc = fl_witek_score_16(hit);
    for (it = 0u; it < 48u && cur_sc != tgt_sc; ++it) {
        uint32_t a = ac_rng(&rng) & 15u;
        uint32_t b = ac_rng(&rng) & 15u;
        uint8_t ta;
        uint32_t ns;
        int32_t d_old, d_new;
        if (a == b || hit[a] == hit[b]) { continue; }
        ta = hit[a]; hit[a] = hit[b]; hit[b] = ta;
        ns = fl_witek_score_16(hit);
        d_old = (int32_t)cur_sc - (int32_t)tgt_sc; if (d_old < 0) { d_old = -d_old; }
        d_new = (int32_t)ns - (int32_t)tgt_sc; if (d_new < 0) { d_new = -d_new; }
        if (d_new <= d_old) { cur_sc = ns; }
        else { hit[b] = hit[a]; hit[a] = ta; }
    }
}

int fl_gen_run_acad_ext(fl_seq_t *seq, uint32_t track, const fl_gen_config_t *cfg)
{
    uint32_t len, i, rng;
    if (seq == NULL || cfg == NULL || track >= FL_SEQ_MAX_TRACKS) {
        return 0;
    }
    len = fl_gen_clamp_len(cfg->length);
    rng = cfg->seed ^ (track * 0x9E3779B9u + 0x51A7u);
    fl_seq_clear_track(seq, track);
    (void)fl_seq_set_track_length(seq, track, len);

    switch (cfg->algo) {
    case FL_GEN_ALGO_VITER: {
        uint8_t hist[16][12];
        uint8_t path[16];
        static const uint8_t k_deg[FL_HMM_STATES] = { 0, 2, 4, 5, 7, 9, 11, 7, 2, 5, 9, 4 };
        memset(hist, 0, sizeof(hist));
        for (i = 0u; i < 16u; ++i) {
            uint32_t pc = (ac_rng(&rng) % 7u) * 2u % 12u;
            hist[i][pc] = 2u;
            hist[i][(pc + 7u) % 12u] = 1u;
        }
        hmm_viterbi_decode(hist, 16u, path);
        for (i = 0u; i < len; ++i) {
            fl_seq_step_t st;
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = fl_gen_quantize_note((int32_t)cfg->root_note + (int32_t)k_deg[path[i & 15u]],
                                           cfg->root_note, cfg->scale);
            st.velocity = (uint8_t)((i % 4u == 0u) ? 112u : 88u);
            st.gate_pct = 70u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            (void)fl_seq_set_step(seq, track, i, &st);
        }
        return 1;
    }
    case FL_GEN_ALGO_PCFG: {
        uint8_t funcs[32];
        uint32_t cnt = 0u;
        static const int8_t k_fdeg[9] = { 0, 2, 4, 2, 9, 5, 7, 0, 2 };
        fl_pcfg_expand(0u, 3u, 25u, &rng, funcs, &cnt, 32u);
        if (cnt == 0u) { funcs[0] = 7u; cnt = 1u; }
        for (i = 0u; i < len; ++i) {
            fl_seq_step_t st;
            uint8_t f = funcs[i % cnt];
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = fl_gen_quantize_note((int32_t)cfg->root_note + (int32_t)k_fdeg[f % 9u],
                                           cfg->root_note, cfg->scale);
            st.velocity = (uint8_t)((f == 7u) ? 114u : ((f == 6u) ? 104u : 88u));
            st.gate_pct = 75u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            (void)fl_seq_set_step(seq, track, i, &st);
        }
        return 1;
    }
    case FL_GEN_ALGO_SCHIL: {
        uint32_t a = (cfg->poly_m >= 2u && cfg->poly_m <= 9u) ? (uint32_t)cfg->poly_m : 3u;
        uint32_t b = (cfg->poly_n >= 2u && cfg->poly_n <= 9u) ? (uint32_t)cfg->poly_n : 4u;
        for (i = 0u; i < len; ++i) {
            int ha = (i % a) == 0u;
            int hb = (i % b) == 0u;
            if (ha || hb) {
                fl_seq_step_t st;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_quantize_note((int32_t)cfg->root_note + (ha && hb ? 7 : (ha ? 0 : 4)),
                                               cfg->root_note, cfg->scale);
                st.velocity = (uint8_t)((ha && hb) ? 120u : (ha ? 98u : 82u));
                st.gate_pct = 55u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
            }
        }
        return 1;
    }
    case FL_GEN_ALGO_HAWKS: {
        float exc = 0.0f;
        float mu = 0.18f + cfg->density * 0.45f;
        float alpha = 0.42f;
        float beta = 0.65f; /* alpha / beta < 1 stability invariant */
        for (i = 0u; i < len; ++i) {
            float lam, p_fire, u;
            exc *= expf(-beta);
            lam = mu + exc;
            p_fire = 1.0f - expf(-lam);
            u = (float)(ac_rng(&rng) & 0xFFFFu) * (1.0f / 65536.0f);
            if (u < p_fire) {
                fl_seq_step_t st;
                exc += alpha;
                fl_gen_step_clear(&st);
                st.active = 1u;
                st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, (int32_t)(lam * 5.0f) % 8);
                st.velocity = fl_gen_clamp_u8((int32_t)(72.0f + lam * 32.0f), 40u, 127u);
                st.gate_pct = 48u;
                st.ratchet = 1u;
                st.probability = 1.0f;
                (void)fl_seq_set_step(seq, track, i, &st);
            }
        }
        return 1;
    }
    case FL_GEN_ALGO_XENAK: {
        uint32_t pos = 0u;
        float lam = 0.45f + cfg->density * 0.85f;
        while (pos < len) {
            float u1 = ((float)(ac_rng(&rng) & 0xFFFFu) + 1.0f) / 65537.0f;
            float u2 = ((float)(ac_rng(&rng) & 0xFFFFu) + 1.0f) / 65537.0f;
            float ioi = powf(-logf(u1), 0.7f) / lam;
            float cauchy = 2.0f * tanf(FL_PI_F * (u2 - 0.5f) * 0.88f);
            int32_t deg = ac_clampi((int32_t)(7.0f + cauchy), 0, 14);
            uint32_t adv = (uint32_t)ac_clampi((int32_t)(ioi + 0.5f), 1, 6);
            fl_seq_step_t st;
            fl_gen_step_clear(&st);
            st.active = 1u;
            st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, deg - 5);
            st.velocity = fl_gen_clamp_u8((int32_t)(70.0f + u2 * 52.0f), 40u, 127u);
            st.gate_pct = 62u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            (void)fl_seq_set_step(seq, track, pos, &st);
            pos += adv;
        }
        return 1;
    }
    case FL_GEN_ALGO_VOSS1F: {
        int32_t dice[8];
        int32_t brown = 1020;
        fl_fo_state_t fo;
        uint32_t d;
        for (d = 0u; d < 8u; ++d) { dice[d] = (int32_t)(ac_rng(&rng) & 0xFFu); }
        fo_init(&fo);
        for (i = 0u; i < len; ++i) {
            uint32_t idx = i + 1u, tz = 0u;
            int32_t pink = 0, val, deg;
            fl_seq_step_t st;
            while ((idx & 1u) == 0u && tz < 8u) { idx >>= 1u; tz++; }
            if (tz < 8u) { dice[tz] = (int32_t)(ac_rng(&rng) & 0xFFu); }
            for (d = 0u; d < 8u; ++d) { pink += dice[d]; }
            brown = ac_clampi(brown + ((int32_t)(ac_rng(&rng) & 0xFFu) - 128), 0, 2040);
            val = (pink + brown) / 2;
            deg = (val / 170) - 4;
            fo_append(&fo, (uint8_t)((deg + 12) % 12));
            fl_gen_step_clear(&st);
            st.active = ((ac_rng(&rng) % 100u) < (uint32_t)(40.0f + cfg->density * 55.0f)) ? 1u : 0u;
            st.note = fl_gen_scale_degree_note(cfg->root_note, cfg->scale, deg);
            st.velocity = (uint8_t)(72u + (uint32_t)(val % 48));
            st.gate_pct = 65u;
            st.ratchet = 1u;
            st.probability = 1.0f;
            if (st.active) { (void)fl_seq_set_step(seq, track, i, &st); }
        }
        return 1;
    }
    default:
        /* Also exposes Witek helper for priority callers */
        {
            uint8_t hit[16];
            witek_optimize(hit, (uint8_t)(cfg->density * 100.0f), 65u, cfg->seed);
            for (i = 0u; i < len; ++i) {
                if (hit[i & 15u]) {
                    fl_seq_step_t st;
                    fl_gen_step_clear(&st);
                    st.active = 1u;
                    st.note = cfg->root_note;
                    st.velocity = 96u;
                    st.gate_pct = 55u;
                    st.ratchet = 1u;
                    st.probability = 1.0f;
                    (void)fl_seq_set_step(seq, track, i, &st);
                }
            }
            return 1;
        }
    }
}
