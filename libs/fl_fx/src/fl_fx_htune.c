/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 fx/htune_kernel.h) */
/* #59 HTUNE: Real-time YIN F0 estimator & scale-locked pitch correction (zero globals). */

#include "fl_v2/fl_fx.h"
#include "fl_v2/fl_orig_math.h"

#include <string.h>

void fl_htune_reset(fl_htune_state_t *s)
{
    if (s == NULL) {
        return;
    }
    memset(s, 0, sizeof(*s));
    s->target_ratio = 1.0f;
    s->cur_ratio = 1.0f;
}

uint16_t fl_htune_scale_mask(int sc)
{
    static const uint16_t k_masks[23] = {
        0x0FFFu, 0x0AB5u, 0x05ADu, 0x06ADu, 0x06B5u, 0x0295u, 0x04A9u, 0x09ADu,
        0x05ABu, 0x0AD5u, 0x056Bu, 0x0AADu, 0x04E9u, 0x0555u, 0x06DBu, 0x0B6Du,
        0x01A3u, 0x02A5u, 0x04A9u, 0x018Du, 0x0463u, 0x028Du, 0x08B1u
    };
    if (sc < 0 || sc >= 23) {
        return 0x0AB5u;
    }
    return k_masks[sc];
}

static float fl_ht_snap_ratio(float f0_hz, int root_pc, uint16_t scale_mask, float humanize01)
{
    float midi, best_dist = 99.0f, diff_st;
    int nearest_i, best_note, d;

    if (f0_hz < 65.0f || f0_hz > 1100.0f) {
        return 1.0f;
    }
    midi = 69.0f + 12.0f * flm_log2f(f0_hz * (1.0f / 440.0f));
    nearest_i = (int)(midi + (midi >= 0.0f ? 0.5f : -0.5f));
    best_note = nearest_i;
    if (scale_mask == 0u) {
        scale_mask = 0x0AB5u;
    }
    for (d = -6; d <= 6; ++d) {
        int cand = nearest_i + d;
        int pc = ((cand - root_pc) % 12 + 12) % 12;
        if (((scale_mask >> pc) & 1u) != 0u) {
            float dist = midi - (float)cand;
            if (dist < 0.0f) { dist = -dist; }
            if (dist < best_dist) {
                best_dist = dist;
                best_note = cand;
            }
        }
    }
    diff_st = (float)best_note - midi;
    if (humanize01 > 0.0f) {
        if (best_dist < 0.08f) {
            diff_st = 0.0f;
        } else {
            diff_st *= (1.0f - 0.55f * humanize01);
        }
    }
    if (diff_st > 6.0f) { diff_st = 6.0f; }
    if (diff_st < -6.0f) { diff_st = -6.0f; }
    return flm_exp2f(diff_st * (1.0f / 12.0f));
}

static void fl_htune_estimate(fl_htune_state_t *s, float sr, int root_pc,
                              uint16_t scale_mask, float humanize01)
{
    float e = 0.0f, best_d = 1e9f, running = 0.0f;
    uint32_t i, lag, min_lag, max_lag, best_lag = 0u;
    int in_dip = 0;

    for (i = 0u; i < FL_HT_WIN; ++i) {
        float x = s->buf[(s->wp - 1u - i) & FL_HT_BUF_MASK];
        e += x * x;
    }
    if (e < 0.0004f) {
        s->voiced = 0u;
        s->target_ratio = 1.0f;
        return;
    }

    min_lag = (uint32_t)(sr * 0.001f);
    max_lag = (uint32_t)(sr * 0.010f);
    if (min_lag < 16u) { min_lag = 16u; }
    if (max_lag > FL_HT_BUF_LEN - FL_HT_WIN - 4u) {
        max_lag = FL_HT_BUF_LEN - FL_HT_WIN - 4u;
    }

    for (lag = min_lag; lag <= max_lag; ++lag) {
        float d = 0.0f, cmnd;
        for (i = 0u; i < FL_HT_WIN; i += 4u) {
            float a = s->buf[(s->wp - 1u - i) & FL_HT_BUF_MASK];
            float b = s->buf[(s->wp - 1u - i - lag) & FL_HT_BUF_MASK];
            float df = a - b;
            d += df * df;
        }
        running += d;
        cmnd = (running > 1e-6f) ? (d * (float)(lag - min_lag + 1u) / running) : 1.0f;
        if (cmnd < best_d) {
            best_d = cmnd;
            best_lag = lag;
        }
        if (cmnd < 0.14f) {
            in_dip = 1;
        } else if (in_dip && cmnd > best_d + 0.02f) {
            break;
        }
    }

    if (best_lag >= min_lag && best_d < 0.45f) {
        s->f0_hz = sr / (float)best_lag;
        s->voiced = 1u;
        s->target_ratio = fl_ht_snap_ratio(s->f0_hz, root_pc, scale_mask, humanize01);
    } else {
        s->voiced = 0u;
        s->target_ratio = 1.0f;
    }
}

void fl_htune_process_f32(fl_htune_state_t *s, float *io_l, float *io_r, uint32_t n,
                          float sr, float retune01, float humanize01, float mix01,
                          int root_pc, uint16_t scale_mask)
{
    const float span = 512.0f;
    float slew, w, dry;
    uint32_t i;

    if (s == NULL || io_l == NULL || io_r == NULL || n == 0u) {
        return;
    }
    if (sr < 8000.0f) {
        sr = 48000.0f;
    }
    retune01 = flm_clampf(retune01, 0.0f, 1.0f);
    humanize01 = flm_clampf(humanize01, 0.0f, 1.0f);
    w = flm_clampf(mix01, 0.0f, 1.0f);
    dry = 1.0f - w;
    slew = 0.0006f + retune01 * retune01 * 0.045f;
    if (s->cur_ratio < 0.5f || s->cur_ratio > 2.0f) { s->cur_ratio = 1.0f; }
    if (s->target_ratio < 0.5f || s->target_ratio > 2.0f) { s->target_ratio = 1.0f; }

    for (i = 0u; i < n; ++i) {
        float x = 0.5f * (io_l[i] + io_r[i]);
        float speed, ph2, d1, d2, w1, w2, f1, f2, y1, y2, vt, wet;
        uint32_t p1, p1n, p2, p2n;

        s->buf[s->wp & FL_HT_BUF_MASK] = x;
        s->wp = (s->wp + 1u) & FL_HT_BUF_MASK;
        if (++s->hop >= 128u) {
            s->hop = 0u;
            fl_htune_estimate(s, sr, root_pc, scale_mask, humanize01);
        }
        s->cur_ratio += (s->target_ratio - s->cur_ratio) * slew;
        speed = 1.0f - s->cur_ratio;
        s->phase += speed / span;
        while (s->phase >= 1.0f) { s->phase -= 1.0f; }
        while (s->phase < 0.0f)  { s->phase += 1.0f; }

        ph2 = s->phase + 0.5f;
        if (ph2 >= 1.0f) { ph2 -= 1.0f; }
        d1 = 32.0f + s->phase * span;
        d2 = 32.0f + ph2 * span;
        w1 = s->phase < 0.5f ? (2.0f * s->phase) : (2.0f * (1.0f - s->phase));
        w2 = 1.0f - w1;

        p1 = (s->wp - 1u - (uint32_t)d1) & FL_HT_BUF_MASK;
        p1n = (p1 - 1u) & FL_HT_BUF_MASK;
        f1 = d1 - (float)(uint32_t)d1;
        y1 = s->buf[p1] + (s->buf[p1n] - s->buf[p1]) * f1;

        p2 = (s->wp - 1u - (uint32_t)d2) & FL_HT_BUF_MASK;
        p2n = (p2 - 1u) & FL_HT_BUF_MASK;
        f2 = d2 - (float)(uint32_t)d2;
        y2 = s->buf[p2] + (s->buf[p2n] - s->buf[p2]) * f2;

        vt = s->voiced ? 1.0f : 0.0f;
        s->voiced_fade += (vt - s->voiced_fade) * (1.0f / 64.0f);
        wet = x * (1.0f - s->voiced_fade) + (y1 * w1 + y2 * w2) * s->voiced_fade;
        io_l[i] = io_l[i] * dry + wet * w;
        io_r[i] = io_r[i] * dry + wet * w;
    }
}
