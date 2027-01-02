/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Engine 68: ROMPLER-SF — Multi-zone Hermite-interpolated acoustic/SF2 rompler engine.
 * Ships 8 built-in procedural multi-zone instruments (Grand Piano, Chamber Strings,
 * Concert Flute, Tenor Sax, Vibraphone, Pipe Organ, Concert Harp, Pizzicato) with
 * zero mutable globals and zero RT heap allocations; external CC0/SF2/SFZ/WAV banks
 * decoded on the control thread are attached via fl_rompler_sf_set_bank() using a
 * lock-free atomic reader-refcount slot (zero UAF, zero dangling globals). */

#include "fl_v2/fl_engines.h"
#include "fl_v2/fl_spsc.h"

#include <math.h>
#include <string.h>

#define FL_RSF_TAU          6.28318530717958647692f
#define FL_RSF_INST_N       8u
#define FL_RSF_ZONES        3u
#define FL_RSF_TBL_LEN      256u
#define FL_RSF_TBL_MASK     (FL_RSF_TBL_LEN - 1u)
#define FL_RSF_MAX_EXT      128u

/* Packed atomic bank state: [31:30]=state, [29:0]=active RT reader refcount. */
#define FL_RSF_ST_NONE      (0u << 30)
#define FL_RSF_ST_ACTIVE    (1u << 30)
#define FL_RSF_ST_RETIRING  (2u << 30)
#define FL_RSF_ST_MASK      (3u << 30)
#define FL_RSF_REF_MASK     (0x3FFFFFFFu)
#define FL_RSF_RETIRE_SPINS (20000000u)

typedef struct fl_rsf_shared {
    float                   table[FL_RSF_INST_N][FL_RSF_ZONES][FL_RSF_TBL_LEN];
    float                   body_hz[FL_RSF_INST_N];
    float                   decay_tau[FL_RSF_INST_N];
    float                   atk_burst[FL_RSF_INST_N];
    uint8_t                 ready;
    FL_ATOMIC(uint32_t)     ext_state;
    uint32_t                ext_zone_count;
    fl_rompler_zone_view_t  ext_zones[FL_RSF_MAX_EXT];
} fl_rsf_shared_t;

typedef struct fl_rsf_voice {
    float    phase_l;
    float    phase_r;
    double   ext_pos;
    uint32_t ext_zone_idx;
    float    vib_phase;
    float    env_amp;
    float    env_atk;
    float    lp_z_l;
    float    lp_z_r;
    float    dc_lx, dc_ly;
    float    dc_rx, dc_ry;
    float    body_z_l;
    float    body_z_r;
    float    body_v_l;
    float    body_v_r;
    uint32_t rng;
    float    velocity;
} fl_rsf_voice_t;

static float rsf_clamp01(float v, float fb)
{
    if (!isfinite(v)) { return fb; }
    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }
    return v;
}

static float rsf_noise(uint32_t *state)
{
    uint32_t x = (*state != 0u) ? *state : 0xA53C9E1Du;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    *state = x;
    return ((float)(x & 0xFFFFu) / 32767.5f) - 1.0f;
}

/* 4-point Catmull-Rom / Hermite cubic interpolation (Niemitalo 2001). */
static float rsf_hermite_read(const float *tbl, float idx)
{
    int32_t i1 = (int32_t)floorf(idx);
    float frac = idx - (float)i1;
    float y0 = tbl[(uint32_t)(i1 - 1) & FL_RSF_TBL_MASK];
    float y1 = tbl[(uint32_t)i1 & FL_RSF_TBL_MASK];
    float y2 = tbl[(uint32_t)(i1 + 1) & FL_RSF_TBL_MASK];
    float y3 = tbl[(uint32_t)(i1 + 2) & FL_RSF_TBL_MASK];
    float c0 = y1;
    float c1 = 0.5f * (y2 - y0);
    float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

static float rsf_hermite_pcm(const float *pcm, uint32_t frames, double pos,
                             uint8_t loop_en, uint32_t loop_start, uint32_t loop_end)
{
    int64_t i1;
    float frac, y0, y1, y2, y3, c0, c1, c2, c3;
    uint32_t idx0, idx1, idx2, idx3;
    if (pcm == NULL || frames == 0u || !isfinite(pos) || pos < 0.0) { return 0.0f; }
    i1 = (int64_t)floor(pos);
    frac = (float)(pos - (double)i1);
    if (i1 >= (int64_t)frames) {
        return 0.0f;
    }
    if (loop_en && loop_end > loop_start && loop_end <= frames) {
        uint32_t llen = loop_end - loop_start;
        idx1 = (uint32_t)i1;
        idx0 = (idx1 > loop_start) ? (idx1 - 1u) : (loop_start + ((idx1 - loop_start + llen - 1u) % llen));
        idx2 = (idx1 + 1u < loop_end) ? (idx1 + 1u) : loop_start;
        idx3 = (idx2 + 1u < loop_end) ? (idx2 + 1u) : loop_start;
    } else {
        idx1 = (uint32_t)i1;
        idx0 = (idx1 > 0u) ? (idx1 - 1u) : 0u;
        idx2 = (idx1 + 1u < frames) ? (idx1 + 1u) : (frames - 1u);
        idx3 = (idx1 + 2u < frames) ? (idx1 + 2u) : (frames - 1u);
    }
    y0 = pcm[idx0];
    y1 = pcm[idx1];
    y2 = pcm[idx2];
    y3 = pcm[idx3];
    c0 = y1;
    c1 = 0.5f * (y2 - y0);
    c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

static uint32_t rsf_select_zone(const fl_rsf_shared_t *sh, uint8_t note, float vel01)
{
    uint32_t i;
    uint8_t vel = (uint8_t)(rsf_clamp01(vel01, 0.85f) * 127.0f);
    if (sh->ext_zone_count == 0u) { return 0u; }
    for (i = 0u; i < sh->ext_zone_count; ++i) {
        const fl_rompler_zone_view_t *z = &sh->ext_zones[i];
        if (z->pcm == NULL || z->frames == 0u) { continue; }
        if (note >= z->lo_key && note <= z->hi_key && vel >= z->lo_vel && vel <= z->hi_vel) {
            return i;
        }
    }
    for (i = 0u; i < sh->ext_zone_count; ++i) {
        const fl_rompler_zone_view_t *z = &sh->ext_zones[i];
        if (z->pcm != NULL && z->frames > 0u && note >= z->lo_key && note <= z->hi_key) {
            return i;
        }
    }
    return 0u;
}

int fl_rompler_sf_set_bank(void *shared, const fl_rompler_zone_view_t *zones,
                           uint32_t zone_count)
{
    fl_rsf_shared_t *sh = (fl_rsf_shared_t *)shared;
    uint32_t spins = 0u, st, copy_n, i, valid_n = 0u;
    if (sh == NULL) { return 0; }

    /* Transition ext_state -> RETIRING, preserving any active RT reader refcount. */
    for (;;) {
        st = atomic_load_explicit(&sh->ext_state, memory_order_acquire);
        if ((st & FL_RSF_ST_MASK) == FL_RSF_ST_RETIRING) {
            if (++spins >= FL_RSF_RETIRE_SPINS) { return 0; }
            continue;
        }
        if (atomic_compare_exchange_weak_explicit(
                &sh->ext_state, &st, FL_RSF_ST_RETIRING | (st & FL_RSF_REF_MASK),
                memory_order_acq_rel, memory_order_acquire)) {
            break;
        }
        if (++spins >= FL_RSF_RETIRE_SPINS) { return 0; }
    }

    spins = 0u;
    for (;;) {
        st = atomic_load_explicit(&sh->ext_state, memory_order_acquire);
        if ((st & FL_RSF_REF_MASK) == 0u) { break; }
        if (++spins >= FL_RSF_RETIRE_SPINS) {
            uint32_t restore = (sh->ext_zone_count > 0u) ? FL_RSF_ST_ACTIVE : FL_RSF_ST_NONE;
            uint32_t cur = st;
            while (!atomic_compare_exchange_weak_explicit(
                       &sh->ext_state, &cur, restore | (cur & FL_RSF_REF_MASK),
                       memory_order_acq_rel, memory_order_acquire)) {
                if ((cur & FL_RSF_ST_MASK) != FL_RSF_ST_RETIRING) { break; }
            }
            return 0;
        }
    }

    memset(sh->ext_zones, 0, sizeof(sh->ext_zones));
    sh->ext_zone_count = 0u;

    if (zones != NULL && zone_count > 0u) {
        copy_n = (zone_count > FL_RSF_MAX_EXT) ? FL_RSF_MAX_EXT : zone_count;
        for (i = 0u; i < copy_n; ++i) {
            if (zones[i].pcm != NULL && zones[i].frames > 0u) {
                sh->ext_zones[valid_n++] = zones[i];
            }
        }
        sh->ext_zone_count = valid_n;
    }

    atomic_store_explicit(&sh->ext_state,
                          (valid_n > 0u) ? FL_RSF_ST_ACTIVE : FL_RSF_ST_NONE,
                          memory_order_release);
    return (int)valid_n;
}

static void rsf_build_instrument(fl_rsf_shared_t *sh, uint32_t inst)
{
    static const uint32_t k_max_h[FL_RSF_ZONES] = { 24u, 14u, 7u };
    static const float k_body[FL_RSF_INST_N] = {
        196.0f, 340.0f, 520.0f, 440.0f, 680.0f, 160.0f, 290.0f, 380.0f
    };
    static const float k_tau[FL_RSF_INST_N] = {
        1.65f, 3.80f, 3.20f, 2.90f, 1.40f, 4.50f, 1.25f, 0.45f
    };
    static const float k_atk[FL_RSF_INST_N] = {
        0.55f, 0.14f, 0.28f, 0.22f, 0.48f, 0.12f, 0.42f, 0.60f
    };
    uint32_t z, i, h;

    sh->body_hz[inst] = k_body[inst];
    sh->decay_tau[inst] = k_tau[inst];
    sh->atk_burst[inst] = k_atk[inst];

    for (z = 0u; z < FL_RSF_ZONES; ++z) {
        float *dst = sh->table[inst][z];
        float rms = 0.0f;
        uint32_t hmax = k_max_h[z];
        for (i = 0u; i < FL_RSF_TBL_LEN; ++i) {
            float ph = FL_RSF_TAU * (float)i / (float)FL_RSF_TBL_LEN;
            float sum = 0.0f;
            for (h = 1u; h <= hmax; ++h) {
                float hf = (float)h;
                float a = 0.0f;
                float det = 0.0f;
                switch (inst) {
                    case 0u:
                        a = (1.0f / (hf * sqrtf(hf))) * ((h & 1u) ? 1.0f : 0.78f);
                        det = 0.015f * hf;
                        break;
                    case 1u:
                        a = (1.0f / hf) * (0.75f + 0.45f * expf(-0.18f * (hf - 4.0f) * (hf - 4.0f)));
                        det = 0.4f * hf;
                        break;
                    case 2u:
                        a = (h == 1u) ? 1.0f : ((h == 2u) ? 0.34f : ((h == 3u) ? 0.14f : 0.06f / hf));
                        break;
                    case 3u:
                        a = ((h & 1u) ? 1.0f : 0.48f) / powf(hf, 1.08f);
                        a *= (0.85f + 0.38f * expf(-0.12f * (hf - 5.0f) * (hf - 5.0f)));
                        break;
                    case 4u:
                        a = (h == 1u) ? 1.0f : ((h == 4u) ? 0.32f : ((h == 10u) ? 0.10f : 0.03f / hf));
                        break;
                    case 5u:
                        if (h == 1u) { a = 0.90f; }
                        else if (h == 2u) { a = 0.72f; }
                        else if (h == 3u) { a = 0.48f; }
                        else if (h == 4u) { a = 0.56f; }
                        else if (h == 6u) { a = 0.28f; }
                        else if (h == 8u) { a = 0.32f; }
                        else { a = 0.08f / hf; }
                        break;
                    case 6u:
                        a = fabsf(sinf(3.14159265f * hf * 0.21f)) / (hf * hf * 0.65f + 0.35f);
                        break;
                    default:
                        a = (1.0f / powf(hf, 1.25f)) * (0.65f + 0.35f * cosf(hf * 0.7f));
                        break;
                }
                sum += a * sinf(hf * ph + det);
            }
            dst[i] = sum;
            rms += sum * sum;
        }
        rms = sqrtf(rms / (float)FL_RSF_TBL_LEN);
        if (rms > 1.0e-5f) {
            float g = 0.55f / rms;
            for (i = 0u; i < FL_RSF_TBL_LEN; ++i) {
                dst[i] *= g;
            }
        }
    }
}

static void rsf_shared_init(void *shared, double sample_rate)
{
    fl_rsf_shared_t *sh = (fl_rsf_shared_t *)shared;
    uint32_t inst;
    (void)sample_rate;
    if (sh == NULL) { return; }
    memset(sh, 0, sizeof(*sh));
    FL_ATOMIC_INIT(&sh->ext_state, FL_RSF_ST_NONE);
    for (inst = 0u; inst < FL_RSF_INST_N; ++inst) {
        rsf_build_instrument(sh, inst);
    }
    sh->ready = 1u;
}

static void rsf_voice_init(void *state, const void *shared, double sample_rate)
{
    fl_rsf_voice_t *v = (fl_rsf_voice_t *)state;
    (void)shared;
    (void)sample_rate;
    if (v == NULL) { return; }
    memset(v, 0, sizeof(*v));
    v->rng = 0x51C39B2Du;
    v->velocity = 0.85f;
}

static void rsf_note_on(void *state, const void *shared,
                        const fl_engine_render_ctx_t *ctx, uint32_t seed)
{
    fl_rsf_voice_t *v = (fl_rsf_voice_t *)state;
    fl_rsf_shared_t *sh = (fl_rsf_shared_t *)shared;
    uint32_t st;
    if (v == NULL) { return; }
    v->phase_l = 0.0f;
    v->phase_r = 1.7f;
    v->ext_pos = 0.0;
    v->ext_zone_idx = 0u;
    v->vib_phase = 0.0f;
    v->env_amp = 1.0f;
    v->env_atk = 1.0f;
    v->lp_z_l = 0.0f;
    v->lp_z_r = 0.0f;
    v->body_z_l = 0.0f;
    v->body_z_r = 0.0f;
    v->body_v_l = 0.0f;
    v->body_v_r = 0.0f;
    v->velocity = (ctx != NULL) ? rsf_clamp01(ctx->velocity, 0.85f) : 0.85f;
    v->rng = 0x9E3779B9u ^ (seed * 2654435761u);

    if (sh != NULL && ctx != NULL) {
        st = atomic_load_explicit(&sh->ext_state, memory_order_acquire);
        while ((st & FL_RSF_ST_MASK) == FL_RSF_ST_ACTIVE) {
            if ((st & FL_RSF_REF_MASK) >= FL_RSF_REF_MASK) { break; }
            if (atomic_compare_exchange_weak_explicit(
                    &sh->ext_state, &st, st + 1u,
                    memory_order_acq_rel, memory_order_acquire)) {
                v->ext_zone_idx = rsf_select_zone(sh, ctx->note, v->velocity);
                atomic_fetch_sub_explicit(&sh->ext_state, 1u, memory_order_release);
                break;
            }
        }
    }
}

static void rsf_render(void *state, const void *shared, const fl_engine_render_ctx_t *ctx,
                       float *out_l, float *out_r, uint32_t frames)
{
    fl_rsf_voice_t *v = (fl_rsf_voice_t *)state;
    fl_rsf_shared_t *sh = (fl_rsf_shared_t *)shared;
    float fs = (float)((ctx->sample_rate > 8000.0) ? ctx->sample_rate : 48000.0);
    float f0 = (isfinite(ctx->freq_hz) && ctx->freq_hz >= 20.0f) ? ctx->freq_hz : 220.0f;
    uint32_t inst = (uint32_t)(rsf_clamp01(ctx->macro[0], 0.0f) * 7.99f);
    float tone = rsf_clamp01(ctx->macro[1], 0.65f);
    float attack = rsf_clamp01(ctx->macro[2], 0.40f);
    float ens = rsf_clamp01(ctx->macro[3], 0.25f);
    float shift = rsf_clamp01(ctx->macro[4], 0.50f);
    float body = rsf_clamp01(ctx->macro[5], 0.30f);
    float width = rsf_clamp01(ctx->macro[6], 0.55f);
    float warmth = rsf_clamp01(ctx->macro[7], 0.35f);
    uint32_t zone = (f0 < 190.0f) ? 0u : ((f0 < 560.0f) ? 1u : 2u);
    const float *tbl = sh->table[inst][zone];
    float ratio = powf(2.0f, (shift - 0.5f) * 0.16f);
    float base_inc = f0 * ratio * (float)FL_RSF_TBL_LEN / fs;
    float vib_inc = FL_RSF_TAU * (4.2f + ens * 1.9f) / fs;
    float vib_depth = ens * 0.0055f;
    float detune = ens * 0.0042f * width;
    float cut_hz = 450.0f + (tone * tone) * (7200.0f + v->velocity * 4800.0f);
    float g_lp;
    float dec_c = expf(-1.0f / (sh->decay_tau[inst] * fs));
    float atk_c = expf(-1.0f / ((0.006f + (1.0f - attack) * 0.032f) * fs));
    float dc_r = expf(-FL_RSF_TAU * 45.0f / fs);
    float body_w = FL_RSF_TAU * sh->body_hz[inst] / fs;
    float body_damp = 0.9965f - 0.004f * (1.0f - body);
    float drive = 1.0f + warmth * 2.2f;
    float atk_gain = sh->atk_burst[inst] * (0.25f + attack * 0.95f) * (0.5f + 0.5f * v->velocity);
    int use_ext = 0;
    const fl_rompler_zone_view_t *ext_z = NULL;
    double ext_step_base = 1.0;
    uint32_t st, i;

    if (cut_hz > fs * 0.44f) { cut_hz = fs * 0.44f; }
    g_lp = 1.0f - expf(-FL_RSF_TAU * cut_hz / fs);

    /* Lock-free atomic claim on external SF2/WAV bank if attached. */
    st = atomic_load_explicit(&sh->ext_state, memory_order_acquire);
    while ((st & FL_RSF_ST_MASK) == FL_RSF_ST_ACTIVE) {
        if ((st & FL_RSF_REF_MASK) >= FL_RSF_REF_MASK) { break; }
        if (atomic_compare_exchange_weak_explicit(
                &sh->ext_state, &st, st + 1u,
                memory_order_acq_rel, memory_order_acquire)) {
            use_ext = 1;
            break;
        }
    }
    if (use_ext && sh->ext_zone_count > 0u) {
        uint32_t zi = (v->ext_zone_idx < sh->ext_zone_count) ? v->ext_zone_idx : 0u;
        ext_z = &sh->ext_zones[zi];
        if (ext_z->pcm != NULL && ext_z->frames > 0u) {
            float zsr = (ext_z->sample_rate >= 8000u) ? (float)ext_z->sample_rate : fs;
            float semi = (float)ctx->note - (float)ext_z->root_key + ext_z->tune_cents * 0.01f;
            ext_step_base = (double)(powf(2.0f, semi * (1.0f / 12.0f)) * ratio * (zsr / fs));
            if (!isfinite(ext_step_base) || ext_step_base <= 0.0) { ext_step_base = 1.0; }
        } else {
            ext_z = NULL;
        }
    }

    for (i = 0u; i < frames; ++i) {
        float vib = sinf(v->vib_phase) * vib_depth;
        float s_l, s_r;
        float burst = rsf_noise(&v->rng) * v->env_atk * atk_gain;
        float env_floor = 0.28f + 0.35f * (inst == 1u || inst == 2u || inst == 3u || inst == 5u);
        float env_g = env_floor + (1.0f - env_floor) * v->env_amp;
        float mid, side, yl, yr, dl, dr;

        if (ext_z != NULL) {
            float mono = rsf_hermite_pcm(ext_z->pcm, ext_z->frames, v->ext_pos,
                                         ext_z->loop_enable, ext_z->loop_start, ext_z->loop_end);
            s_l = mono * env_g;
            s_r = mono * env_g;
            v->ext_pos += ext_step_base * (1.0 + (double)vib);
            if (ext_z->loop_enable && ext_z->loop_end > ext_z->loop_start &&
                ext_z->loop_end <= ext_z->frames && v->ext_pos >= (double)ext_z->loop_end) {
                double llen = (double)(ext_z->loop_end - ext_z->loop_start);
                v->ext_pos = (double)ext_z->loop_start + fmod(v->ext_pos - (double)ext_z->loop_start, llen);
            }
        } else {
            float inc_l = base_inc * (1.0f + vib - detune);
            float inc_r = base_inc * (1.0f + vib + detune);
            s_l = rsf_hermite_read(tbl, v->phase_l) * env_g + burst * 0.55f;
            s_r = rsf_hermite_read(tbl, v->phase_r) * env_g - burst * 0.42f;
            v->phase_l += inc_l;
            if (v->phase_l >= (float)FL_RSF_TBL_LEN) { v->phase_l -= (float)FL_RSF_TBL_LEN; }
            v->phase_r += inc_r;
            if (v->phase_r >= (float)FL_RSF_TBL_LEN) { v->phase_r -= (float)FL_RSF_TBL_LEN; }
        }

        v->vib_phase += vib_inc;
        if (v->vib_phase >= FL_RSF_TAU) { v->vib_phase -= FL_RSF_TAU; }
        v->env_amp *= dec_c;
        v->env_atk *= atk_c;

        /* 1-pole brightness lowpass */
        v->lp_z_l += g_lp * (s_l - v->lp_z_l);
        v->lp_z_r += g_lp * (s_r - v->lp_z_r);
        s_l = v->lp_z_l;
        s_r = v->lp_z_r;

        /* Sympathetic instrument body resonator */
        v->body_v_l = v->body_v_l * body_damp - (body_w * body_w) * v->body_z_l + s_l * 0.015f;
        v->body_z_l += v->body_v_l;
        v->body_v_r = v->body_v_r * body_damp - (body_w * body_w) * v->body_z_r + s_r * 0.015f;
        v->body_z_r += v->body_v_r;
        s_l += v->body_z_l * body * 0.85f;
        s_r += v->body_z_r * body * 0.85f;

        /* M/S stereo width */
        mid = 0.5f * (s_l + s_r);
        side = 0.5f * (s_l - s_r) * (0.25f + width * 1.45f);
        yl = tanhf((mid + side) * 1.38f * drive);
        yr = tanhf((mid - side) * 1.38f * drive);

        /* 45 Hz DC blocker placed after tanh() to eliminate asymmetric DC. */
        dl = yl - v->dc_lx + dc_r * v->dc_ly;
        dr = yr - v->dc_rx + dc_r * v->dc_ry;
        v->dc_lx = yl;
        v->dc_ly = dl;
        v->dc_rx = yr;
        v->dc_ry = dr;

        out_l[i] = dl;
        out_r[i] = dr;
    }

    if (use_ext) {
        atomic_fetch_sub_explicit(&sh->ext_state, 1u, memory_order_release);
    }
}

const fl_engine_vtable_t fl_vtable_rompler_sf = {
    FL_ENGINE_ABI_VERSION, "rompler_sf", "ROMPLER-SF",
    sizeof(fl_rsf_shared_t), sizeof(fl_rsf_voice_t),
    rsf_shared_init, rsf_voice_init, rsf_note_on, rsf_render,
    NULL
};

const fl_engine_vtable_t *fl_engine_rompler_sf_vtable(void) { return &fl_vtable_rompler_sf; }
