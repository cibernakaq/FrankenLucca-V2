/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 10 clean-room live stream generators (< 2 us/step):
 *  TURNG (Whitwell 2012 32-bit), BOUNC (Tabachnikov 2005 unit-norm billiards),
 *  CNSTL (Whitney 1980 polar orbits), SERIS (Norgard 1959 OEIS A004718),
 *  ANSWR (Eno 1978 prime loops + Pachet 2003), MORPH (Toussaint 1D OT),
 *  AWAKE (Crabtree 2018 dual coprime), QUAD (4x4 matrix), POLY (4-voice),
 *  LABYRINTH (Dual 8/16-bit bit-flipping shift register w/ CORRUPT & FREEZE). */

#include "fl_v2/fl_gen_pro.h"

#include <math.h>
#include <string.h>

static uint32_t gl_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xA1B2C3D4u;
    x ^= x << 13u; x ^= x >> 17u; x ^= x << 5u;
    *s = x; return x;
}

static int32_t norgard_infinity(int32_t n)
{
    /* OEIS A004718: a(0)=0, a(2k)=-a(k), a(2k+1)=a(k)+1 */
    int32_t res = 0;
    int32_t stack[24];
    int sp = 0;
    if (n <= 0) { return 0; }
    while (n > 0 && sp < 24) {
        stack[sp++] = n & 1;
        n >>= 1;
    }
    while (sp > 0) {
        int bit = stack[--sp];
        res = bit ? (res + 1) : (-res);
    }
    return res;
}

const char *fl_gen_pro_algo_name(uint32_t algo_id)
{
    static const char *const k_names[23] = {
        "TURNG", "BOUNC", "CNSTL", "SERIS", "ANSWR",
        "MORPH", "AWAKE", "QUAD",  "POLY",  "LABYRINTH",
        "GRIDS", "MARBL", "TB3PO", "CA 1D", "CNTPT",
        "SIEVE", "MESSN", "V-LDR", "LIFE2", "PENDL",
        "BOIDS", "RUNGL", "GENET"
    };
    if (algo_id >= 31u && algo_id < (uint32_t)FL_GEN_PRO_TOTAL) {
        return k_names[algo_id - 31u];
    }
    if (algo_id >= 25u && algo_id < 31u) {
        return fl_gen_ext_algo_name(algo_id);
    }
    return "GEN";
}

uint32_t fl_gen_pro_total_count(void) { return (uint32_t)FL_GEN_PRO_TOTAL; }

void fl_labyrinth_seq_init(fl_labyrinth_seq_t *lb, uint32_t seed)
{
    if (lb == NULL) { return; }
    memset(lb, 0, sizeof(*lb));
    lb->rng = seed ? seed : 0x1AB71429u;
    lb->bits_a = 8u;
    lb->bits_b = 8u;
    lb->reg_a = (uint16_t)(0xA5u ^ (gl_rng(&lb->rng) & 0xFFu));
    lb->reg_b = (uint16_t)(0x3Cu ^ (gl_rng(&lb->rng) & 0xFFu));
    lb->corrupt = 0.12f;
}

void fl_labyrinth_seq_step(fl_labyrinth_seq_t *lb, uint8_t *out_note_a,
                           uint8_t *out_mod_b, uint8_t *out_gate)
{
    uint32_t mask_a, mask_b, msb_a, msb_b, fb_a, fb_b;
    if (lb == NULL) { return; }
    if (lb->bits_a < 2u || lb->bits_a > 16u) { lb->bits_a = 8u; }
    if (lb->bits_b < 2u || lb->bits_b > 16u) { lb->bits_b = 8u; }
    mask_a = (lb->bits_a == 16u) ? 0xFFFFu : ((1u << lb->bits_a) - 1u);
    mask_b = (lb->bits_b == 16u) ? 0xFFFFu : ((1u << lb->bits_b) - 1u);

    if (!lb->freeze) {
        float c = (lb->corrupt < 0.0f) ? 0.0f : (lb->corrupt > 1.0f ? 1.0f : lb->corrupt);
        msb_a = (lb->reg_a >> (lb->bits_a - 1u)) & 1u;
        msb_b = (lb->reg_b >> (lb->bits_b - 1u)) & 1u;
        fb_a = lb->chained ? msb_b : msb_a;
        fb_b = lb->chained ? msb_a : msb_b;
        if ((float)(gl_rng(&lb->rng) & 0xFFFFu) * (1.0f / 65536.0f) < c) { fb_a ^= 1u; }
        if ((float)(gl_rng(&lb->rng) & 0xFFFFu) * (1.0f / 65536.0f) < c * 0.9f) { fb_b ^= 1u; }
        lb->reg_a = (uint16_t)(((lb->reg_a << 1u) | fb_a) & mask_a);
        lb->reg_b = (uint16_t)(((lb->reg_b << 1u) | fb_b) & mask_b);
    }
    if (out_note_a != NULL) { *out_note_a = (uint8_t)(lb->reg_a & 0xFFu); }
    if (out_mod_b  != NULL) { *out_mod_b  = (uint8_t)(lb->reg_b & 0xFFu); }
    if (out_gate   != NULL) { *out_gate   = (uint8_t)(((lb->reg_a & 1u) | ((lb->reg_b & 2u) >> 1u)) ? 1u : 0u); }
}

void fl_gen_live_init(fl_gen_live_state_t *ls, uint32_t seed)
{
    uint32_t i, r, c;
    if (ls == NULL) { return; }
    memset(ls, 0, sizeof(*ls));
    ls->rng = seed ? seed : 0x6E411001u;
    ls->turing_reg = 0xA9C351F2u ^ ls->rng;
    ls->bounce_x = 0.31f; ls->bounce_y = 0.67f;
    ls->bounce_vx = cosf(0.64f); ls->bounce_vy = sinf(0.64f);
    for (i = 0u; i < 4u; ++i) { ls->constel_ph[i] = (float)i * 0.21f; }
    for (i = 0u; i < 64u; ++i) { ls->answer_ring[i] = (uint8_t)(i % 12u); }
    for (r = 0u; r < 4u; ++r) {
        for (c = 0u; c < 4u; ++c) {
            ls->quad_grid[r][c] = (uint8_t)((gl_rng(&ls->rng) % 100u) < 42u ? 1u : 0u);
        }
    }
    /* Glider seed in Conway Life2 */
    ls->life_grid[1] = 0x0004u; ls->life_grid[2] = 0x0008u; ls->life_grid[3] = 0x000Eu;
    ls->life_grid[8] = 0x00E0u; ls->life_grid[9] = 0x0120u;
    for (i = 0u; i < 8u; ++i) {
        ls->boids_x[i] = (float)(gl_rng(&ls->rng) & 255u) / 255.0f;
        ls->boids_y[i] = (float)(gl_rng(&ls->rng) & 255u) / 255.0f;
        ls->boids_vx[i] = (((float)(gl_rng(&ls->rng) & 255u) / 127.5f) - 1.0f) * 0.08f;
        ls->boids_vy[i] = (((float)(gl_rng(&ls->rng) & 255u) / 127.5f) - 1.0f) * 0.08f;
    }
    fl_labyrinth_seq_init(&ls->labyrinth, ls->rng ^ 0x4C414259u);
}

int fl_gen_live_step(fl_gen_live_state_t *ls, uint32_t algo_id,
                     uint8_t root_note, fl_gen_scale_t scale,
                     float chaos_or_corrupt,
                     uint8_t out_notes[4], uint8_t *out_vel)
{
    uint32_t n_notes = 0u, i;
    float p = (chaos_or_corrupt < 0.0f) ? 0.0f : (chaos_or_corrupt > 1.0f ? 1.0f : chaos_or_corrupt);
    uint8_t vel = 96u;
    if (ls == NULL || out_notes == NULL) { return 0; }
    ls->step_counter++;

    switch (algo_id) {
    case FL_GEN_PRO_TURNG: { /* Whitwell (2012) 32-bit Turing Machine */
        uint32_t msb = (ls->turing_reg >> 31u) & 1u;
        float r = (float)(gl_rng(&ls->rng) & 0xFFFFu) * (1.0f / 65536.0f);
        uint32_t fb = (r < p) ? (msb ^ 1u) : msb;
        ls->turing_reg = (ls->turing_reg << 1u) | fb;
        {
            uint32_t dac8 = ls->turing_reg & 0xFFu;
            int32_t raw = (int32_t)root_note + (int32_t)((dac8 * 14u) >> 8u);
            out_notes[0] = fl_gen_quantize_note(raw, root_note, scale);
            vel = (uint8_t)(72u + (dac8 >> 2u));
            n_notes = (dac8 > 36u) ? 1u : 0u;
        }
        break;
    }
    case FL_GEN_PRO_BOUNC: { /* Tabachnikov (2005) unit-norm elastic billiards */
        float speed = 0.09f + 0.14f * p;
        ls->bounce_x += ls->bounce_vx * speed;
        ls->bounce_y += ls->bounce_vy * speed;
        if (ls->bounce_x <= 0.0f || ls->bounce_x >= 1.0f) {
            ls->bounce_vx = -ls->bounce_vx;
            ls->bounce_x = (ls->bounce_x < 0.0f) ? 0.0f : 1.0f;
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(ls->bounce_y * 16.0f), root_note, scale);
            vel = (uint8_t)(82u + (uint32_t)(ls->bounce_y * 40.0f));
            n_notes = 1u;
        }
        if (ls->bounce_y <= 0.0f || ls->bounce_y >= 1.0f) {
            ls->bounce_vy = -ls->bounce_vy;
            ls->bounce_y = (ls->bounce_y < 0.0f) ? 0.0f : 1.0f;
            out_notes[n_notes++] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(ls->bounce_x * 19.0f), root_note, scale);
        }
        break;
    }
    case FL_GEN_PRO_CNSTL: { /* Whitney (1980) differential polar orbits */
        static const float k_omega[4] = { 0.11f, 0.17f, 0.23f, 0.29f };
        for (i = 0u; i < 4u; ++i) {
            float prev = ls->constel_ph[i];
            float next = prev + k_omega[i] * (0.6f + 0.9f * p);
            if (next >= 1.0f) {
                next -= floorf(next);
                out_notes[n_notes++] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(i * 4u + (ls->step_counter & 3u)), root_note, scale);
            }
            ls->constel_ph[i] = next;
        }
        break;
    }
    case FL_GEN_PRO_SERIS: { /* Norgard (1959) Infinity Series OEIS A004718 */
        int32_t val = norgard_infinity(ls->series_idx++);
        int32_t folded = ((val % 14) + 14) % 14;
        out_notes[0] = fl_gen_quantize_note((int32_t)root_note + folded, root_note, scale);
        n_notes = 1u;
        break;
    }
    case FL_GEN_PRO_ANSWR: { /* Eno (1978) prime tape lengths + Pachet (2003) reply */
        static const uint8_t k_primes[8] = { 5, 7, 11, 13, 17, 19, 23, 29 };
        uint32_t pr = k_primes[ls->step_counter & 7u];
        if ((ls->step_counter % pr) == 0u || (ls->step_counter & 3u) == 0u) {
            uint8_t mem = ls->answer_ring[(ls->answer_pos + 64u - pr) & 63u];
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(mem % 14u), root_note, scale);
            ls->answer_ring[ls->answer_pos & 63u] = (uint8_t)(out_notes[0] % 12u);
            ls->answer_pos = (uint8_t)((ls->answer_pos + 1u) & 63u);
            n_notes = 1u;
        }
        break;
    }
    case FL_GEN_PRO_MORPH: { /* Toussaint 1D Optimal Transport interpolation */
        uint32_t s = ls->step_counter & 15u;
        uint32_t hit_a = ((s * 5u) & 15u) < 5u;
        uint32_t hit_b = ((s * 7u) & 15u) < 7u;
        if (hit_a && (p < 0.5f || hit_b)) {
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + (int32_t)((s * 3u) % 12u), root_note, scale);
            n_notes = 1u;
        } else if (hit_b && p >= 0.5f) {
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + (int32_t)((s * 5u) % 12u), root_note, scale);
            n_notes = 1u;
        }
        break;
    }
    case FL_GEN_PRO_AWAKE: { /* Crabtree (2018) dual coprime phase loops */
        ls->awake_a = (uint8_t)((ls->awake_a + 1u) % 7u);
        ls->awake_b = (uint8_t)((ls->awake_b + 1u) % 5u);
        if (((ls->awake_a + ls->awake_b) & 1u) == 0u) {
            int32_t off = (int32_t)(ls->awake_a + ls->awake_b);
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + off, root_note, scale);
            n_notes = 1u;
        }
        break;
    }
    case FL_GEN_PRO_QUAD: { /* 4x4 Matrix directional launcher */
        ls->quad_col = (uint8_t)((ls->quad_col + 1u) & 3u);
        for (i = 0u; i < 4u; ++i) {
            if (ls->quad_grid[i][ls->quad_col]) {
                out_notes[n_notes++] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(i * 3u), root_note, scale);
            }
        }
        break;
    }
    case FL_GEN_PRO_POLY: { /* Pressing/London 4-voice metric coincidence */
        static const uint8_t k_div[4] = { 3, 4, 5, 7 };
        for (i = 0u; i < 4u; ++i) {
            ls->poly_phase[i] = (uint8_t)((ls->poly_phase[i] + 1u) % k_div[i]);
            if (ls->poly_phase[i] == 0u) {
                out_notes[n_notes++] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(i * 4u), root_note, scale);
            }
        }
        break;
    }
    case FL_GEN_PRO_LABYRINTH:
    default: {
        uint8_t na = 0u, mb = 0u, gate = 0u;
        ls->labyrinth.corrupt = p;
        fl_labyrinth_seq_step(&ls->labyrinth, &na, &mb, &gate);
        if (gate) {
            out_notes[0] = fl_gen_quantize_note((int32_t)root_note + (int32_t)(na % 16u), root_note, scale);
            vel = (uint8_t)(64u + (mb >> 2u));
            n_notes = 1u;
        }
        break;
    }
    }
    if (out_vel != NULL) { *out_vel = vel; }
    return (int)n_notes;
}

void fl_gen_live_snapshot(const fl_gen_live_state_t *ls, fl_gen_vis_snapshot_t *out)
{
    if (ls == NULL || out == NULL) { return; }
    memset(out, 0, sizeof(*out));
    out->turing_bits = ls->turing_reg;
    out->bounce_x = ls->bounce_x; out->bounce_y = ls->bounce_y;
    memcpy(out->constel_ph, ls->constel_ph, sizeof(out->constel_ph));
    memcpy(out->quad_grid, ls->quad_grid, sizeof(out->quad_grid));
    out->quad_col = ls->quad_col;
    memcpy(out->life_rows, ls->life_grid, sizeof(out->life_rows));
    memcpy(out->boids_x, ls->boids_x, sizeof(out->boids_x));
    memcpy(out->boids_y, ls->boids_y, sizeof(out->boids_y));
    out->lab_reg_a = ls->labyrinth.reg_a;
    out->lab_reg_b = ls->labyrinth.reg_b;
    out->lab_bits = ls->labyrinth.bits_a;
    out->lab_freeze = ls->labyrinth.freeze;
}
