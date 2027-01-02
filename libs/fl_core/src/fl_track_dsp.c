/* SPDX-License-Identifier: Apache-2.0 */
/* Per-track Dual ZDF Filter (SERIES / PARALLEL / FLT1 / SPLIT) & INS 1..3. */

#include "fl_track_dsp.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float fl_td_clamp(float x, float lo, float hi)
{
    if (!isfinite(x)) {
        return lo;
    }
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static fl_zdf_mode_t fl_td_mode(float raw)
{
    int m = (int)floorf(raw + 0.5f);
    if (m < 0) {
        return (fl_zdf_mode_t)0;
    }
    if (m >= (int)FL_ZDF_MODE_COUNT) {
        return (fl_zdf_mode_t)(FL_ZDF_MODE_COUNT - 1);
    }
    return (fl_zdf_mode_t)m;
}

void fl_track_dsp_init(fl_track_dsp_t *dsp, double sample_rate)
{
    uint32_t i;
    if (dsp == NULL) {
        return;
    }
    memset(dsp, 0, sizeof(*dsp));
    fl_zdf_init(&dsp->zdf1_l, sample_rate, FL_ZDF_LADDER_4P);
    fl_zdf_init(&dsp->zdf1_r, sample_rate, FL_ZDF_LADDER_4P);
    fl_zdf_init(&dsp->zdf2_l, sample_rate, FL_ZDF_LADDER_4P);
    fl_zdf_init(&dsp->zdf2_r, sample_rate, FL_ZDF_LADDER_4P);
    for (i = 0u; i < FL_TRACK_INSERT_SLOTS; ++i) {
        fl_fx_insert_init(&dsp->ins[i], sample_rate);
    }
}

void fl_track_dsp_reset(fl_track_dsp_t *dsp)
{
    uint32_t i;
    if (dsp == NULL) {
        return;
    }
    fl_zdf_reset(&dsp->zdf1_l);
    fl_zdf_reset(&dsp->zdf1_r);
    fl_zdf_reset(&dsp->zdf2_l);
    fl_zdf_reset(&dsp->zdf2_r);
    dsp->zdf1_was_enabled = 0u;
    dsp->zdf2_was_enabled = 0u;
    dsp->tail_rem = 0u;
    for (i = 0u; i < FL_TRACK_INSERT_SLOTS; ++i) {
        fl_fx_insert_reset(&dsp->ins[i]);
    }
}

void fl_track_dsp_process(fl_track_dsp_t *dsp,
                          const float params[FL_PARAM_COUNT],
                          const float mod_dsts[FL_MOD_DST_COUNT],
                          uint8_t preset_fx_mode,
                          float *io_l, float *io_r, uint32_t frames)
{
    uint8_t f1_en, f2_en;
    int route;
    float mod_cut, mod_res, mod_fx_mix;
    uint32_t s, i;

    if (dsp == NULL || params == NULL || io_l == NULL || io_r == NULL || frames == 0u) {
        return;
    }

    /* Per-track silence tail-gating: skip ZDF + 3 insert FX once block energy
     * stays silent past tail cooldown (~500 ms) so idle tracks use 0% DSP. */
    {
        float peak = 0.0f;
        for (s = 0u; s < frames; ++s) {
            float al = fabsf(io_l[s]);
            float ar = fabsf(io_r[s]);
            if (al > peak) { peak = al; }
            if (ar > peak) { peak = ar; }
        }
        if (peak > 1e-5f) {
            dsp->tail_rem = 24000u;
        } else if (dsp->tail_rem == 0u) {
            return;
        } else if (dsp->tail_rem > frames) {
            dsp->tail_rem -= frames;
        } else {
            dsp->tail_rem = 0u;
        }
    }

    mod_cut = (mod_dsts != NULL) ? mod_dsts[FL_MOD_DST_FILTER_CUTOFF] : 0.0f;
    mod_res = (mod_dsts != NULL) ? mod_dsts[FL_MOD_DST_FILTER_RESO] : 0.0f;
    mod_fx_mix = (mod_dsts != NULL) ? mod_dsts[FL_MOD_DST_FX_MIX] : 0.0f;

    f1_en = (params[FL_PARAM_FILTER_ENABLED] >= 0.5f) ? 1u : 0u;
    f2_en = (params[FL_PARAM_FILTER2_ENABLED] >= 0.5f) ? 1u : 0u;
    route = (int)floorf(params[FL_PARAM_FILTER_ROUTING] + 0.5f);

    if (f1_en || f2_en) {
        float c1 = params[FL_PARAM_FILTER_CUTOFF];
        float r1 = params[FL_PARAM_FILTER_RESO];
        float d1 = params[FL_PARAM_FILTER_DRIVE];
        float m1 = params[FL_PARAM_FILTER_MORPH];
        fl_zdf_mode_t mode1 = fl_td_mode(params[FL_PARAM_FILTER_MODE]);

        float c2 = params[FL_PARAM_FILTER2_CUTOFF];
        float r2 = params[FL_PARAM_FILTER2_RESO];
        float d2 = params[FL_PARAM_FILTER2_DRIVE];
        fl_zdf_mode_t mode2 = fl_td_mode(params[FL_PARAM_FILTER2_MODE]);

        if (mod_cut != 0.0f) {
            float mult = powf(2.0f, fl_td_clamp(mod_cut * 4.0f, -6.0f, 6.0f));
            c1 = fl_td_clamp(c1 * mult, 20.0f, 20000.0f);
            c2 = fl_td_clamp(c2 * mult, 20.0f, 20000.0f);
        }
        if (mod_res != 0.0f) {
            r1 = fl_td_clamp(r1 + mod_res * 0.5f, 0.0f, 1.0f);
            r2 = fl_td_clamp(r2 + mod_res * 0.5f, 0.0f, 1.0f);
        }

        if (f1_en) {
            if (!dsp->zdf1_was_enabled || dsp->zdf1_l.mode != mode1) {
                fl_zdf_reset(&dsp->zdf1_l);
                fl_zdf_reset(&dsp->zdf1_r);
                dsp->zdf1_l.mode = mode1;
                dsp->zdf1_r.mode = mode1;
            }
            fl_zdf_set_params(&dsp->zdf1_l, c1, r1, d1, m1);
            fl_zdf_set_params(&dsp->zdf1_r, c1, r1, d1, m1);
        }
        if (f2_en) {
            if (!dsp->zdf2_was_enabled || dsp->zdf2_l.mode != mode2) {
                fl_zdf_reset(&dsp->zdf2_l);
                fl_zdf_reset(&dsp->zdf2_r);
                dsp->zdf2_l.mode = mode2;
                dsp->zdf2_r.mode = mode2;
            }
            fl_zdf_set_params(&dsp->zdf2_l, c2, r2, d2, m1);
            fl_zdf_set_params(&dsp->zdf2_r, c2, r2, d2, m1);
        }

        if (f1_en && f2_en && route == 1) {
            /* Parallel blend */
            for (s = 0u; s < frames; ++s) {
                float xl = io_l[s];
                float xr = io_r[s];
                io_l[s] = 0.5f * (fl_zdf_process_sample(&dsp->zdf1_l, xl) +
                                  fl_zdf_process_sample(&dsp->zdf2_l, xl));
                io_r[s] = 0.5f * (fl_zdf_process_sample(&dsp->zdf1_r, xr) +
                                  fl_zdf_process_sample(&dsp->zdf2_r, xr));
            }
        } else if (f1_en && f2_en && route == 3) {
            /* Stereo Split: L -> FLT1, R -> FLT2 */
            fl_zdf_process_block(&dsp->zdf1_l, io_l, io_l, frames);
            fl_zdf_process_block(&dsp->zdf2_r, io_r, io_r, frames);
        } else if (f1_en && f2_en && route == 0) {
            /* Series: FLT1 -> FLT2 */
            fl_zdf_process_block(&dsp->zdf1_l, io_l, io_l, frames);
            fl_zdf_process_block(&dsp->zdf1_r, io_r, io_r, frames);
            fl_zdf_process_block(&dsp->zdf2_l, io_l, io_l, frames);
            fl_zdf_process_block(&dsp->zdf2_r, io_r, io_r, frames);
        } else if (f1_en) {
            fl_zdf_process_block(&dsp->zdf1_l, io_l, io_l, frames);
            fl_zdf_process_block(&dsp->zdf1_r, io_r, io_r, frames);
        } else if (f2_en) {
            fl_zdf_process_block(&dsp->zdf2_l, io_l, io_l, frames);
            fl_zdf_process_block(&dsp->zdf2_r, io_r, io_r, frames);
        }
        /* Flagship Auto-Gain Makeup (Serum 2 / Pigments 6 style): prevent ZDF drive spikes */
        {
            float eff_drive = f1_en ? d1 : d2;
            if (f1_en && f2_en && d2 > eff_drive) { eff_drive = d2; }
            if (eff_drive > 1.02f) {
                float makeup = 1.0f / sqrtf(eff_drive);
                for (s = 0u; s < frames; ++s) {
                    io_l[s] *= makeup;
                    io_r[s] *= makeup;
                }
            }
        }
    }
    dsp->zdf1_was_enabled = f1_en;
    dsp->zdf2_was_enabled = f2_en;

    /* Per-track 3-slot insert FX (bypassed entirely when preset_fx_mode == 2 DRY).
     * FL_PARAM_FX_ROUTING: 0 = SERIES (INS1 -> INS2 -> INS3), 1 = PARALLEL (sum / sqrt(N)). */
    if (preset_fx_mode != 2u) {
        static const fl_param_id_t k_fx_base[FL_TRACK_INSERT_SLOTS] = {
            FL_PARAM_FX_TYPE, FL_PARAM_FX2_TYPE, FL_PARAM_FX3_TYPE
        };
        int fx_parallel = (params[FL_PARAM_FX_ROUTING] >= 0.5f) ? 1 : 0;
        if (fx_parallel) {
            float dry_l[64], dry_r[64], acc_l[64], acc_r[64], tmp_l[64], tmp_r[64];
            uint32_t pos = 0u;
            while (pos < frames) {
                uint32_t nf = frames - pos;
                uint32_t n_act = 0u;
                if (nf > 64u) { nf = 64u; }
                memcpy(dry_l, io_l + pos, nf * sizeof(float));
                memcpy(dry_r, io_r + pos, nf * sizeof(float));
                memset(acc_l, 0, nf * sizeof(float));
                memset(acc_r, 0, nf * sizeof(float));
                for (i = 0u; i < FL_TRACK_INSERT_SLOTS; ++i) {
                    fl_param_id_t base = k_fx_base[i];
                    fl_fx_type_t ftype = (fl_fx_type_t)(int)floorf(params[base] + 0.5f);
                    float mix, p0, p1, p2;
                    if (ftype == FL_FX_BYPASS || (int)ftype < 0 || ftype >= FL_FX_TYPE_COUNT) {
                        continue;
                    }
                    mix = fl_td_clamp(params[(uint32_t)base + 1u] + mod_fx_mix * 0.5f, 0.0f, 1.0f);
                    p0 = params[(uint32_t)base + 2u];
                    p1 = params[(uint32_t)base + 3u];
                    p2 = params[(uint32_t)base + 4u];
                    memcpy(tmp_l, dry_l, nf * sizeof(float));
                    memcpy(tmp_r, dry_r, nf * sizeof(float));
                    fl_fx_insert_process_stereo(&dsp->ins[i], ftype, mix, p0, p1, p2,
                                                tmp_l, tmp_r, nf);
                    for (s = 0u; s < nf; ++s) { acc_l[s] += tmp_l[s]; acc_r[s] += tmp_r[s]; }
                    n_act++;
                }
                if (n_act > 0u) {
                    float norm = 1.0f / sqrtf((float)n_act);
                    for (s = 0u; s < nf; ++s) {
                        io_l[pos + s] = acc_l[s] * norm;
                        io_r[pos + s] = acc_r[s] * norm;
                    }
                }
                pos += nf;
            }
        } else {
            for (i = 0u; i < FL_TRACK_INSERT_SLOTS; ++i) {
                fl_param_id_t base = k_fx_base[i];
                fl_fx_type_t ftype = (fl_fx_type_t)(int)floorf(params[base] + 0.5f);
                float mix, p0, p1, p2;
                if (ftype == FL_FX_BYPASS || (int)ftype < 0 || ftype >= FL_FX_TYPE_COUNT) {
                    continue;
                }
                mix = fl_td_clamp(params[(uint32_t)base + 1u] + mod_fx_mix * 0.5f, 0.0f, 1.0f);
                p0 = params[(uint32_t)base + 2u];
                p1 = params[(uint32_t)base + 3u];
                p2 = params[(uint32_t)base + 4u];
                fl_fx_insert_process_stereo(&dsp->ins[i], ftype, mix, p0, p1, p2,
                                            io_l, io_r, frames);
            }
        }
    }
}
