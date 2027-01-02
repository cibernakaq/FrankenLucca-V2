/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 mosaic_kernel.h) */
/* #68 MOSAIC vtable adapter: corpus-based concatenative granular synthesis. */

#include "fl_mosaic_internal.h"
#include "fl_v2/fl_engines.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float fl_mosaic_flushf(float x)
{
    if (!(x >= -16.0f && x <= 16.0f)) {
        return 0.0f;
    }
    return flm_flush(x);
}

static float fl_mosaic_window(float u, float tukey01)
{
    float uc = flm_clampf(u, 0.0f, 1.0f);
    float hann = 0.5f - 0.5f * flm_cosf(FLM_TAU * uc);
    float tuk = 1.0f;
    if (uc < 0.175f) {
        tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * (uc / 0.175f));
    } else if (uc > 0.825f) {
        tuk = 0.5f - 0.5f * flm_cosf(FLM_PI * ((1.0f - uc) / 0.175f));
    }
    return hann + (tuk - hann) * flm_clampf(tukey01, 0.0f, 1.0f);
}

static void fl_mosaic_spawn_grain(fl_mosaic_voice_t *vs, uint8_t bank_src,
                                  const fl_mosaic_atom_t *atoms,
                                  float fs, float qx, float qy, float rad01,
                                  float atom_len_ms, float ov_est, float f_target,
                                  uint32_t lock_mode, float spread01)
{
    uint32_t slot = 0u;
    uint32_t i;
    float max_ph = -1.0f;

    for (i = 0u; i < FL_MOSAIC_VOX_GRAINS; ++i) {
        if (!vs->g[i].active) {
            slot = i;
            break;
        }
        if (vs->g[i].env_ph > max_ph) {
            max_ph = vs->g[i].env_ph;
            slot = i;
        }
    }

    {
        uint16_t a_idx = fl_mosaic_knn_pick(atoms, qx, qy, rad01, &vs->rng, &vs->rr_k, vs->last_atom);
        const fl_mosaic_atom_t *at = &atoms[a_idx];
        float grain_s = flm_clampf(atom_len_ms * 0.001f * fs, 128.0f, 4096.0f);
        float f_atom = 65.406f * flm_exp2f(at->f0_est * 5.0f);
        float ratio_lock = flm_clampf(f_target / (f_atom > 20.0f ? f_atom : 220.0f), 0.25f, 4.0f);
        float inc = 1.0f;
        float pan = spread01 * fl_mosaic_rand_bi(&vs->rng) * 0.85f;
        float ang = (pan + 1.0f) * 0.25f;
        float atom_norm = 0.25f / (at->rms > 0.05f ? at->rms : 0.05f);
        float ov_comp = 1.15f / flm_sqrtf(flm_clampf(ov_est * 0.375f, 0.38f, 3.8f));
        float jit_inc = 1.0f + 0.015f * rad01 * fl_mosaic_rand_bi(&vs->rng);

        if (atom_norm > 4.2f) {
            atom_norm = 4.2f;
        }
        if (lock_mode == FL_MOSAIC_LOCK_HARD) {
            inc = ratio_lock * jit_inc;
        } else if (lock_mode == FL_MOSAIC_LOCK_SOFT) {
            inc = flm_exp2f(0.5f * flm_log2f(ratio_lock)) * jit_inc;
        } else {
            inc = 1.0f + 0.04f * rad01 * fl_mosaic_rand_bi(&vs->rng);
        }

        vs->last_atom = (uint8_t)a_idx;
        vs->g[slot].pos = 0.0f;
        vs->g[slot].inc = flm_clampf(inc, 0.20f, 4.20f);
        vs->g[slot].env_ph = 0.0f;
        vs->g[slot].env_inc = 1.0f / grain_s;
        vs->g[slot].gain = atom_norm * ov_comp;
        vs->g[slot].pan_l = flm_cosf(ang * FLM_TAU);
        vs->g[slot].pan_r = flm_sin_turns(ang);
        vs->g[slot].atom_idx = a_idx;
        vs->g[slot].bank_src = bank_src;
        vs->g[slot].active = 1u;
    }
}

static void fl_mosaic_note_on_impl(fl_mosaic_voice_t *vs, const fl_mosaic_atom_t *atoms,
                                   const fl_orig_voice_in_t *in, uint32_t age,
                                   uint32_t vi, uint8_t bank_src)
{
    float fs = (in->sample_rate >= 8000.0f) ? in->sample_rate : 48000.0f;
    float vel_raw = (in->vel_raw > 0.0f) ? in->vel_raw : (in->vel > 0.0f ? (in->vel * 127.0f) : 100.0f);
    float vel01 = flm_clampf(vel_raw, 1.0f, 127.0f) * (1.0f / 127.0f);
    float qx = flm_clampf((float)flm_clampi((int32_t)in->p[1], 0, 127) * (1.0f / 127.0f) + 0.14f * (vel01 - 0.5f), 0.0f, 1.0f);
    float qy = flm_clampf((float)flm_clampi((int32_t)in->p[2], 0, 127) * (1.0f / 127.0f), 0.0f, 1.0f);
    float len_ms = 15.0f + 60.0f * ((float)flm_clampi((int32_t)in->p[3], 0, 127) * (1.0f / 127.0f));
    float dens01 = (float)flm_clampi((int32_t)in->p[4], 0, 127) * (1.0f / 127.0f);
    float rad01 = (float)flm_clampi((int32_t)in->p[5], 0, 127) * (1.0f / 127.0f);
    uint32_t lock_m = (uint32_t)flm_clampi((int32_t)in->p[6], 0, (int32_t)FL_MOSAIC_LOCK_N - 1);
    float spread01 = (float)flm_clampi((int32_t)in->p[7], 0, 127) * (1.0f / 127.0f);
    float f_tgt = 440.0f * flm_exp2f(((float)in->note - 69.0f) * (1.0f / 12.0f));
    float ov_est = (16.0f + 78.0f * dens01) * (len_ms * 0.001f);

    memset(vs, 0, sizeof(*vs));
    vs->rng = (age * 2654435761u) ^ ((vi + 1u) * 0x85EBCA6Bu) ^ 0x4D4F5331u;
    flm_adaa2_init(&vs->adaa_l);
    flm_adaa2_init(&vs->adaa_s);
    vs->cur_x = qx;
    vs->cur_y = qy;
    vs->walk_x = qx;
    vs->walk_y = qy;
    vs->walk_ph1 = fl_mosaic_rand01(&vs->rng);
    vs->walk_ph2 = fl_mosaic_rand01(&vs->rng);
    fl_mosaic_spawn_grain(vs, bank_src, atoms, fs, qx, qy, rad01,
                          len_ms, ov_est, f_tgt, lock_m, spread01);
    vs->inited = 1u;
}

static void fl_mosaic_fill_in(const fl_engine_render_ctx_t *ctx, fl_orig_voice_in_t *in)
{
    uint32_t bank = (uint32_t)(flm_clampf(ctx->macro[0], 0.0f, 0.999f) * (float)FL_MOSAIC_BANKS);
    uint32_t lock = (uint32_t)(flm_clampf(ctx->macro[6], 0.0f, 0.999f) * (float)FL_MOSAIC_LOCK_N);
    memset(in, 0, sizeof(*in));
    in->sample_rate = (float)(ctx->sample_rate >= 8000.0 ? ctx->sample_rate : 48000.0);
    in->freq_hz = ctx->freq_hz > 20.0f ? ctx->freq_hz : 220.0f;
    in->pitch_mul = 1.0f;
    in->vel = flm_clampf(ctx->velocity, 0.0f, 1.0f);
    in->vel_raw = flm_clampf(ctx->velocity * 127.0f, 1.0f, 127.0f);
    in->aftertouch = ctx->aftertouch;
    in->note = ctx->note;
    in->gate = ctx->gate;
    in->p[0] = (int16_t)flm_clampi((int32_t)bank, 0, (int32_t)FL_MOSAIC_BANKS - 1);
    in->p[1] = (int16_t)(flm_clampf(ctx->macro[1], 0.0f, 1.0f) * 127.0f);
    in->p[2] = (int16_t)(flm_clampf(ctx->macro[2], 0.0f, 1.0f) * 127.0f);
    in->p[3] = (int16_t)(flm_clampf(ctx->macro[3], 0.0f, 1.0f) * 127.0f);
    in->p[4] = (int16_t)(flm_clampf(ctx->macro[4], 0.0f, 1.0f) * 127.0f);
    in->p[5] = (int16_t)(flm_clampf(ctx->macro[5], 0.0f, 1.0f) * 127.0f);
    in->p[6] = (int16_t)flm_clampi((int32_t)lock, 0, (int32_t)FL_MOSAIC_LOCK_N - 1);
    in->p[7] = (int16_t)(flm_clampf(ctx->macro[7], 0.0f, 1.0f) * 127.0f);
}

static void mosaic_shared_init(void *shared, double sample_rate)
{
    fl_mosaic_shared_t *sh = (fl_mosaic_shared_t *)shared;
    float fs = (float)(sample_rate >= 8000.0 ? sample_rate : 48000.0);
    uint32_t b;
    if (sh == NULL) {
        return;
    }
    for (b = 0u; b < FL_MOSAIC_BANKS; ++b) {
        fl_mosaic_synth_bank(b, sh->bank_pcm[b], sh->bank_atoms[b], fs);
    }
}

static void mosaic_v_init(void *state, const void *shared, double sample_rate)
{
    (void)shared;
    (void)sample_rate;
    if (state != NULL) {
        memset(state, 0, sizeof(fl_mosaic_voice_t));
    }
}

static void mosaic_v_note_on(void *state, const void *shared,
                             const fl_engine_render_ctx_t *ctx, uint32_t age)
{
    fl_mosaic_voice_t *vs = (fl_mosaic_voice_t *)state;
    const fl_mosaic_shared_t *sh = (const fl_mosaic_shared_t *)shared;
    fl_orig_voice_in_t in;
    uint8_t bank;
    if (vs == NULL || sh == NULL || ctx == NULL) {
        return;
    }
    fl_mosaic_fill_in(ctx, &in);
    bank = (uint8_t)in.p[0];
    fl_mosaic_note_on_impl(vs, sh->bank_atoms[bank], &in, age, ctx->voice_index, bank);
}

static void mosaic_v_render(void *state, const void *shared,
                            const fl_engine_render_ctx_t *ctx,
                            float *out_l, float *out_r, uint32_t frames)
{
    fl_mosaic_voice_t *vs = (fl_mosaic_voice_t *)state;
    const fl_mosaic_shared_t *sh = (const fl_mosaic_shared_t *)shared;
    fl_orig_voice_in_t in;
    uint8_t bank;
    const int16_t *pcm;
    const fl_mosaic_atom_t *atoms;
    float fs, vel01, tgt_x, tgt_y, atom_len_ms, dens01, rad01, spread01;
    float spawn_hz, spawn_dt, ov_est, tukey_morph, f_target;
    uint32_t lock_m, i, g;
    int has_stereo;
    float dc_x, dc_y, dc_xs, dc_ys;

    if (out_l == NULL || out_r == NULL || frames == 0u) {
        return;
    }
    memset(out_l, 0, frames * sizeof(float));
    memset(out_r, 0, frames * sizeof(float));
    if (vs == NULL || sh == NULL || ctx == NULL) {
        return;
    }

    fl_mosaic_fill_in(ctx, &in);
    bank = (uint8_t)in.p[0];
    pcm = sh->bank_pcm[bank];
    atoms = sh->bank_atoms[bank];
    if (!vs->inited) {
        fl_mosaic_note_on_impl(vs, atoms, &in, 1u, ctx->voice_index, bank);
    }

    fs = in.sample_rate;
    vel01 = flm_clampf(in.vel_raw, 1.0f, 127.0f) * (1.0f / 127.0f);
    tgt_x = flm_clampf((float)in.p[1] * (1.0f / 127.0f) + 0.12f * (vel01 - 0.5f), 0.0f, 1.0f);
    tgt_y = flm_clampf((float)in.p[2] * (1.0f / 127.0f), 0.0f, 1.0f);
    atom_len_ms = 15.0f + 60.0f * ((float)in.p[3] * (1.0f / 127.0f));
    dens01 = (float)in.p[4] * (1.0f / 127.0f);
    rad01 = (float)in.p[5] * (1.0f / 127.0f);
    lock_m = (uint32_t)in.p[6];
    spread01 = (float)in.p[7] * (1.0f / 127.0f);
    f_target = flm_clampf(in.freq_hz, 27.5f, 8000.0f);

    spawn_hz = 16.0f + 78.0f * dens01;
    spawn_dt = spawn_hz / fs;
    ov_est = spawn_hz * (atom_len_ms * 0.001f);
    tukey_morph = flm_clampf(0.25f + 0.55f * ((atom_len_ms - 15.0f) / 60.0f), 0.0f, 0.85f);
    has_stereo = (spread01 > 0.01f);

    {
        float lock_mul = (lock_m == FL_MOSAIC_LOCK_FREE) ? 1.35f : (lock_m == FL_MOSAIC_LOCK_SOFT ? 1.15f : 0.65f);
        float swarm_drive = rad01 * (0.35f + 0.65f * spread01) * lock_mul;
        float orbit_amp = flm_clampf(swarm_drive * 0.34f, 0.0f, 0.42f);
        float dt_blk = (float)frames / fs;
        float w_r1 = (0.37f + 0.07f * (float)(ctx->voice_index % 5u)) * (0.65f + 0.90f * dens01);
        float w_r2 = (0.6180339887f * (0.85f + 0.11f * (float)(ctx->voice_index % 3u))) * (0.65f + 0.90f * dens01);
        float ox, oy, wx, wy;
        vs->walk_ph1 += w_r1 * dt_blk;
        if (vs->walk_ph1 >= 1.0f) { vs->walk_ph1 -= flm_floorf(vs->walk_ph1); }
        vs->walk_ph2 += w_r2 * dt_blk;
        if (vs->walk_ph2 >= 1.0f) { vs->walk_ph2 -= flm_floorf(vs->walk_ph2); }
        vs->brown_x = flm_clampf(vs->brown_x * 0.96f + 0.08f * fl_mosaic_rand_bi(&vs->rng), -1.0f, 1.0f);
        vs->brown_y = flm_clampf(vs->brown_y * 0.96f + 0.08f * fl_mosaic_rand_bi(&vs->rng), -1.0f, 1.0f);
        ox = orbit_amp * (0.72f * flm_cosf(FLM_TAU * vs->walk_ph1) + 0.28f * vs->brown_x);
        oy = orbit_amp * (0.72f * flm_sin_turns(vs->walk_ph2) + 0.28f * vs->brown_y);
        wx = flm_clampf(tgt_x + ox, 0.0f, 1.0f);
        wy = flm_clampf(tgt_y + oy, 0.0f, 1.0f);
        vs->walk_x += 0.22f * (wx - vs->walk_x);
        vs->walk_y += 0.22f * (wy - vs->walk_y);
    }
    vs->cur_x = vs->walk_x;
    vs->cur_y = vs->walk_y;

    dc_x = vs->dc_x;
    dc_y = vs->dc_y;
    dc_xs = vs->dc_xs;
    dc_ys = vs->dc_ys;

    for (i = 0u; i < frames; ++i) {
        float sum_l = 0.0f;
        float sum_r = 0.0f;
        float mid_in, side_in, mid_dc, y_mid, m_out, s_out = 0.0f;
        float g_vfs = 24000.0f / 32768.0f;
        float l, r;

        vs->spawn_ph += spawn_dt;
        if (vs->spawn_ph >= 1.0f) {
            vs->spawn_ph -= flm_floorf(vs->spawn_ph);
            fl_mosaic_spawn_grain(vs, bank, atoms, fs, vs->cur_x, vs->cur_y, rad01,
                                  atom_len_ms, ov_est, f_target, lock_m, spread01);
        }

        for (g = 0u; g < FL_MOSAIC_VOX_GRAINS; ++g) {
            fl_mosaic_grain_t *gr = &vs->g[g];
            const fl_mosaic_atom_t *at;
            float w, smp;
            if (!gr->active) {
                continue;
            }
            at = &atoms[gr->atom_idx % FL_MOSAIC_ATOMS];
            w = fl_mosaic_window(gr->env_ph, tukey_morph);
            smp = fl_mosaic_read_atom(pcm, 0u, at, gr->pos) * w * gr->gain;
            sum_l += smp * gr->pan_l;
            sum_r += smp * gr->pan_r;
            gr->pos += gr->inc;
            gr->env_ph += gr->env_inc;
            if (gr->env_ph >= 1.0f) {
                gr->active = 0u;
            }
        }

        mid_in = flm_clampf(has_stereo ? (0.5f * (sum_l + sum_r)) : (0.7071f * (sum_l + sum_r)), -2.0f, 2.0f);
        side_in = flm_clampf(has_stereo ? (0.36f * (sum_r - sum_l)) : 0.0f, -2.0f, 2.0f);
        mid_dc = mid_in - dc_x + 0.9965f * dc_y;
        dc_x = mid_in;
        dc_y = mid_dc;
        y_mid = flm_clampf(flm_tanh_adaa2(mid_dc * 1.55f, &vs->adaa_l), -0.90f, 0.90f);
        m_out = y_mid * (26000.0f / 32768.0f) * g_vfs;

        if (has_stereo) {
            float side_dc = side_in - dc_xs + 0.9965f * dc_ys;
            float y_side;
            dc_xs = side_in;
            dc_ys = side_dc;
            y_side = flm_clampf(flm_tanh_adaa2(side_dc * 1.45f, &vs->adaa_s), -0.86f, 0.86f);
            s_out = y_side * (18500.0f / 32768.0f) * g_vfs;
        }

        l = flm_clampf(m_out - s_out, -1.0f, 1.0f);
        r = flm_clampf(m_out + s_out, -1.0f, 1.0f);
        out_l[i] = isfinite(l) ? l : 0.0f;
        out_r[i] = isfinite(r) ? r : 0.0f;
    }

    vs->dc_x = fl_mosaic_flushf(dc_x);
    vs->dc_y = fl_mosaic_flushf(dc_y);
    vs->dc_xs = fl_mosaic_flushf(dc_xs);
    vs->dc_ys = fl_mosaic_flushf(dc_ys);
}

const fl_engine_vtable_t fl_vtable_mosaic = {
    FL_ENGINE_ABI_VERSION,
    "fl.mosaic",
    "MOSAIC",
    sizeof(fl_mosaic_shared_t),
    sizeof(fl_mosaic_voice_t),
    mosaic_shared_init,
    mosaic_v_init,
    mosaic_v_note_on,
    mosaic_v_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_mosaic_vtable(void)
{
    return &fl_vtable_mosaic;
}
