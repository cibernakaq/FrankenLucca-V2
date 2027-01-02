/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Clean-room VITALIS wavetable authoring: Audio->WT, 32-pt Wave Lines, 64-bar Harmonic Editor. */

#include "fl_v2/fl_eng_vitalis_ext.h"

#include <math.h>
#include <string.h>

#define FL_VTL_TAU 6.28318530717958647692f

static void normalize_wt_dc_free(float *wt)
{
    uint32_t i;
    float mean = 0.0f, pk = 0.0f;
    for (i = 0u; i < FL_VTL_WT_SIZE; ++i) {
        if (!isfinite(wt[i])) { wt[i] = 0.0f; }
        mean += wt[i];
    }
    mean /= (float)FL_VTL_WT_SIZE;
    for (i = 0u; i < FL_VTL_WT_SIZE; ++i) {
        wt[i] -= mean;
        if (fabsf(wt[i]) > pk) { pk = fabsf(wt[i]); }
    }
    if (pk > 1e-5f) {
        float inv = 0.95f / pk;
        for (i = 0u; i < FL_VTL_WT_SIZE; ++i) { wt[i] *= inv; }
    }
}

void fl_vitalis_ext_init(fl_vitalis_ext_bank_t *bank)
{
    uint32_t i;
    if (bank == NULL) { return; }
    memset(bank, 0, sizeof(*bank));
    for (i = 0u; i < FL_VTL_WAVELINE_PTS; ++i) {
        bank->waveline_pts[i] = sinf(FL_VTL_TAU * (float)i / (float)FL_VTL_WAVELINE_PTS);
    }
    for (i = 0u; i < FL_VTL_HARMONICS; ++i) {
        bank->harmonics[i] = 1.0f / (float)(i + 1u);
    }
    (void)fl_vitalis_ext_build_waveline(bank, 0u, bank->waveline_pts);
    (void)fl_vitalis_ext_build_harmonics(bank, 1u, bank->harmonics);
}

int fl_vitalis_ext_audio_to_wt(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                               const float *audio, uint32_t len)
{
    uint32_t i;
    if (bank == NULL || slot >= FL_VTL_USR_SLOTS || audio == NULL || len < 16u) { return 0; }
    for (i = 0u; i < FL_VTL_WT_SIZE; ++i) {
        float pos = ((float)i / (float)FL_VTL_WT_SIZE) * (float)(len - 1u);
        uint32_t idx = (uint32_t)pos;
        float frac = pos - (float)idx;
        float a = audio[idx];
        float b = audio[(idx + 1u < len) ? (idx + 1u) : (len - 1u)];
        bank->usr_wt[slot][i] = a + frac * (b - a);
    }
    normalize_wt_dc_free(bank->usr_wt[slot]);
    bank->usr_valid[slot] = 1u;
    return 1;
}

int fl_vitalis_ext_build_waveline(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                                  const float pts32[FL_VTL_WAVELINE_PTS])
{
    uint32_t i;
    if (bank == NULL || slot >= FL_VTL_USR_SLOTS || pts32 == NULL) { return 0; }
    memcpy(bank->waveline_pts, pts32, sizeof(bank->waveline_pts));
    for (i = 0u; i < FL_VTL_WT_SIZE; ++i) {
        float pos = ((float)i / (float)FL_VTL_WT_SIZE) * (float)FL_VTL_WAVELINE_PTS;
        uint32_t i0 = (uint32_t)pos % FL_VTL_WAVELINE_PTS;
        uint32_t i1 = (i0 + 1u) % FL_VTL_WAVELINE_PTS;
        float frac = pos - floorf(pos);
        float s0 = isfinite(pts32[i0]) ? pts32[i0] : 0.0f;
        float s1 = isfinite(pts32[i1]) ? pts32[i1] : 0.0f;
        bank->usr_wt[slot][i] = s0 + frac * (s1 - s0);
    }
    normalize_wt_dc_free(bank->usr_wt[slot]);
    bank->usr_valid[slot] = 1u;
    return 1;
}

int fl_vitalis_ext_build_harmonics(fl_vitalis_ext_bank_t *bank, uint32_t slot,
                                   const float amps64[FL_VTL_HARMONICS])
{
    uint32_t i, h;
    if (bank == NULL || slot >= FL_VTL_USR_SLOTS || amps64 == NULL) { return 0; }
    memcpy(bank->harmonics, amps64, sizeof(bank->harmonics));
    memset(bank->usr_wt[slot], 0, sizeof(bank->usr_wt[slot]));
    for (h = 0u; h < FL_VTL_HARMONICS; ++h) {
        float a = isfinite(amps64[h]) ? amps64[h] : 0.0f;
        float mult = (float)(h + 1u);
        if (fabsf(a) < 1e-5f) { continue; }
        for (i = 0u; i < FL_VTL_WT_SIZE; ++i) {
            bank->usr_wt[slot][i] += a * sinf(FL_VTL_TAU * mult * (float)i / (float)FL_VTL_WT_SIZE);
        }
    }
    normalize_wt_dc_free(bank->usr_wt[slot]);
    bank->usr_valid[slot] = 1u;
    return 1;
}

void fl_vitalis_ext_downsample_256(const float src[FL_VTL_WT_SIZE], float dst[256])
{
    uint32_t i, k;
    float mean = 0.0f;
    if (src == NULL || dst == NULL) { return; }
    for (i = 0u; i < 256u; ++i) {
        float acc = 0.0f;
        uint32_t base = i * (FL_VTL_WT_SIZE / 256u);
        for (k = 0u; k < (FL_VTL_WT_SIZE / 256u); ++k) {
            float s = src[base + k];
            acc += isfinite(s) ? s : 0.0f;
        }
        dst[i] = acc * (1.0f / (float)(FL_VTL_WT_SIZE / 256u));
        mean += dst[i];
    }
    mean *= (1.0f / 256.0f);
    for (i = 0u; i < 256u; ++i) {
        dst[i] -= mean;
    }
}

void fl_vitalis_ext_morph_wt(float *dst, const float *usr, uint32_t n, float mix_01)
{
    uint32_t i;
    float m;
    if (dst == NULL || usr == NULL || n == 0u) { return; }
    m = isfinite(mix_01) ? ((mix_01 < 0.0f) ? 0.0f : (mix_01 > 1.0f ? 1.0f : mix_01)) : 0.0f;
    for (i = 0u; i < n; ++i) {
        float a = isfinite(dst[i]) ? dst[i] : 0.0f;
        float b = isfinite(usr[i]) ? usr[i] : 0.0f;
        dst[i] = a + m * (b - a);
    }
}
