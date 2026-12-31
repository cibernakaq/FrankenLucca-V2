/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: ORIGINAL_SOLO_AUTHORED (relicensed from V1 mosaic_kernel.h) */
/* #68 MOSAIC procedural 8-bank corpus synthesis, descriptor analysis & kNN lookup. */

#include "fl_mosaic_internal.h"

void fl_mosaic_analyze_slice(const int16_t *pcm, uint32_t mask, uint32_t offset,
                             uint16_t len, float fs, fl_mosaic_atom_t *out)
{
    uint32_t i;
    float sum_sq = 0.0f;
    float d1_sq = 0.0f;
    float d2_sq = 0.0f;
    float prev = 0.0f;
    float prev_d1 = 0.0f;
    uint32_t zc = 0u;
    int32_t prev_s = 0;

    if (!out) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 48000.0f;
    }
    if (!pcm || len < 32u) {
        out->cent = 0.5f;
        out->f0_est = 0.5f;
        out->flatness = 0.25f;
        out->rms = 0.0f;
        out->offset = offset;
        out->len = len;
        out->valid = 0u;
        return;
    }

    for (i = 0u; i < len; ++i) {
        uint32_t idx = mask ? ((offset + i) & mask) : (offset + i);
        int32_t si = (int32_t)pcm[idx];
        float x = (float)si * (1.0f / 32768.0f);
        float d1 = (i > 0u) ? (x - prev) : 0.0f;
        float d2 = (i > 1u) ? (d1 - prev_d1) : 0.0f;
        sum_sq += x * x;
        d1_sq += d1 * d1;
        d2_sq += d2 * d2;
        if (i > 0u && ((si >= 0 && prev_s < 0) || (si < 0 && prev_s >= 0))) {
            zc++;
        }
        prev = x;
        prev_d1 = d1;
        prev_s = si;
    }

    {
        float rms = flm_sqrtf(sum_sq / (float)len);
        float e_ratio = (sum_sq > 1e-8f) ? (d1_sq / sum_sq) : 0.0f;
        float cent_hf = 0.5f * flm_sqrtf(flm_clampf(e_ratio, 0.0f, 4.0f));
        float zc_norm = flm_clampf((float)zc / ((float)len * 0.35f), 0.0f, 1.0f);
        float cent = flm_clampf(0.68f * flm_powf(cent_hf + 1e-4f, 0.55f) + 0.32f * zc_norm, 0.0f, 1.0f);
        float rough = (d1_sq > 1e-8f) ? flm_clampf(d2_sq / (3.2f * d1_sq), 0.0f, 1.0f) : 0.0f;
        uint32_t max_lag = (uint32_t)len / 2u;
        uint32_t min_lag = 22u;
        uint32_t best_lag = 100u;

        if (max_lag > 250u) {
            max_lag = 250u;
        }
        if (max_lag > min_lag + 4u && rms > 0.002f) {
            uint32_t win_n = (uint32_t)len - max_lag;
            uint32_t lag;
            float min_val = 1e12f;
            float amdf_sum = 0.0f;
            uint32_t amdf_cnt = 0u;
            if (win_n > 128u) {
                win_n = 128u;
            }
            for (lag = min_lag; lag <= max_lag; ++lag) {
                uint32_t acc = 0u;
                uint32_t j;
                float val;
                for (j = 0u; j < win_n; j += 2u) {
                    uint32_t i0 = mask ? ((offset + j) & mask) : (offset + j);
                    uint32_t i1 = mask ? ((offset + j + lag) & mask) : (offset + j + lag);
                    int32_t d = (int32_t)pcm[i0] - (int32_t)pcm[i1];
                    acc += (uint32_t)(d < 0 ? -d : d);
                }
                val = (float)acc;
                amdf_sum += val;
                amdf_cnt++;
                if (val < min_val) {
                    min_val = val;
                    best_lag = lag;
                }
            }
            if (amdf_cnt > 0u) {
                float thr = (amdf_sum / (float)amdf_cnt) * 0.42f;
                for (lag = min_lag; lag <= max_lag; ++lag) {
                    uint32_t acc = 0u;
                    uint32_t j;
                    for (j = 0u; j < win_n; j += 2u) {
                        uint32_t i0 = mask ? ((offset + j) & mask) : (offset + j);
                        uint32_t i1 = mask ? ((offset + j + lag) & mask) : (offset + j + lag);
                        int32_t d = (int32_t)pcm[i0] - (int32_t)pcm[i1];
                        acc += (uint32_t)(d < 0 ? -d : d);
                    }
                    if ((float)acc <= thr && (float)acc <= min_val * 1.35f) {
                        best_lag = lag;
                        break;
                    }
                }
            }
        }

        {
            float f0_hz = flm_clampf(fs / (float)best_lag, 65.406f, 2093.0f);
            float f0_norm = flm_clampf(flm_log2f(f0_hz * (1.0f / 65.406f)) * 0.2f, 0.0f, 1.0f);
            out->cent = cent;
            out->f0_est = f0_norm;
            out->flatness = rough;
            out->rms = rms;
            out->offset = offset;
            out->len = len;
            out->valid = (rms > 0.002f) ? 1u : 0u;
        }
    }
}

void fl_mosaic_synth_bank(uint32_t b, int16_t *pcm_out, fl_mosaic_atom_t *atoms_out, float fs)
{
    uint32_t a, i;
    if (!pcm_out || !atoms_out) {
        return;
    }
    if (fs < 8000.0f) {
        fs = 48000.0f;
    }
    for (a = 0u; a < FL_MOSAIC_ATOMS; ++a) {
        int16_t *dst = &pcm_out[a * FL_MOSAIC_ATOM_LEN];
        uint32_t row = a >> 3u;
        uint32_t col = a & 7u;
        uint32_t rng = 0x91A30001u ^ (b * 0x9E3779B9u) ^ (a * 0x85EBCA6Bu);
        float f_jit = 1.0f + 0.06f * fl_mosaic_rand_bi(&rng);
        float c_jit = flm_clampf((float)col * (1.0f / 7.0f) + 0.07f * fl_mosaic_rand_bi(&rng), 0.0f, 1.0f);
        float p_norm = flm_clampf((float)row * (1.0f / 7.0f) + 0.04f * fl_mosaic_rand_bi(&rng), 0.0f, 1.0f);
        float f0_hz = 88.0f * flm_exp2f(p_norm * 3.7f) * f_jit;
        float dt = flm_clampf(f0_hz / fs, 1e-4f, 0.30f);
        float tmp[FL_MOSAIC_ATOM_LEN];
        float pk = 1e-5f;

        for (i = 0u; i < FL_MOSAIC_ATOM_LEN; ++i) {
            float t_norm = (float)i / (float)FL_MOSAIC_ATOM_LEN;
            float ph = (float)i * dt;
            float s = 0.0f;

            switch (b) {
            case FL_MOSAIC_BANK_VOCAL: {
                float f1_mul = 2.0f + 2.5f * c_jit;
                float f2_mul = 4.2f + 6.5f * c_jit;
                float f3_mul = 8.0f + 5.0f * c_jit;
                float glot = flm_sin_turns(ph) + 0.55f * flm_sin_turns(ph * 2.0f);
                float form1 = flm_sin_turns(ph * f1_mul) * flm_expf(-1.2f * t_norm);
                float form2 = flm_sin_turns(ph * f2_mul) * (0.45f + 0.55f * c_jit);
                float form3 = flm_sin_turns(ph * f3_mul) * (0.20f + 0.50f * c_jit);
                float nz = fl_mosaic_rand_bi(&rng) * (0.04f + 0.18f * c_jit) * flm_expf(-3.5f * t_norm);
                s = 0.42f * glot + 0.36f * form1 + 0.28f * form2 + 0.16f * form3 + nz;
                break;
            }
            case FL_MOSAIC_BANK_GLASS: {
                float p1 = flm_sin_turns(ph);
                float p2 = flm_sin_turns(ph * 1.4142f) * (0.35f + 0.35f * c_jit);
                float p3 = flm_sin_turns(ph * 2.756f) * (0.18f + 0.55f * c_jit) * flm_expf(-1.8f * t_norm);
                float p4 = flm_sin_turns(ph * 5.404f) * (0.05f + 0.48f * c_jit) * flm_expf(-3.2f * t_norm);
                s = (p1 + p2 + p3 + p4) * (0.70f + 0.30f * flm_expf(-1.4f * t_norm));
                break;
            }
            case FL_MOSAIC_BANK_PLUCK: {
                uint32_t h;
                float acc = 0.0f;
                float max_h = 3.0f + 9.0f * c_jit;
                for (h = 1u; h <= 10u; ++h) {
                    float hf = (float)h;
                    float damp, roll;
                    if (dt * hf > 0.42f) {
                        break;
                    }
                    damp = flm_expf(-hf * (1.2f - 0.85f * c_jit) * t_norm * 1.6f);
                    roll = 1.0f / (1.0f + (hf * hf) / (max_h * max_h));
                    acc += flm_sin_turns(ph * hf) * damp * roll;
                }
                s = acc * 0.65f + 0.22f * flm_sin_turns((float)i * (210.0f / fs)) * flm_expf(-8.0f * t_norm);
                break;
            }
            case FL_MOSAIC_BANK_BRASS: {
                float flare = 1.1f + 2.8f * c_jit;
                float saw_h = 0.0f;
                uint32_t h;
                for (h = 1u; h <= 8u; ++h) {
                    float hf = (float)h;
                    if (dt * hf > 0.42f) {
                        break;
                    }
                    saw_h += flm_sin_turns(ph * hf) / hf;
                }
                s = flm_tanhf(saw_h * flare + 0.22f * c_jit) - flm_tanhf(0.22f * c_jit);
                s += 0.20f * c_jit * flm_sin_turns(ph * (3.0f + 3.0f * c_jit));
                break;
            }
            case FL_MOSAIC_BANK_METAL: {
                float fm_idx = 0.4f + 2.4f * c_jit;
                float mod1 = flm_sin_turns(ph * 1.581f);
                float mod2 = flm_sin_turns(ph * 2.713f);
                float car = flm_sin_turns(ph + fm_idx * mod1 * 0.28f);
                float ring = car * (0.65f + 0.35f * mod2);
                float grit = flm_fold_f((ring + 0.15f * c_jit * fl_mosaic_rand_bi(&rng)) * (1.0f + 0.8f * c_jit));
                s = 0.65f * ring + 0.35f * grit;
                break;
            }
            case FL_MOSAIC_BANK_TAPE: {
                float wow = 1.0f + 0.008f * flm_sin_turns(t_norm * 2.0f);
                float p_w = ph * wow;
                float warm = flm_sin_turns(p_w) + 0.42f * flm_sin_turns(p_w * 1.498f)
                           + (0.18f + 0.38f * c_jit) * flm_sin_turns(p_w * 2.005f);
                float hiss = fl_mosaic_rand_bi(&rng) * (0.04f + 0.16f * c_jit);
                s = flm_tanhf(warm * (0.85f + 0.65f * c_jit)) + hiss;
                break;
            }
            case FL_MOSAIC_BANK_ABYSS: {
                float thud_f = ph * (1.0f + 1.65f * flm_expf(-9.5f * t_norm));
                float sub_thud = flm_sin_turns(thud_f) * flm_expf(-1.45f * t_norm)
                               + 0.35f * flm_sin_turns(ph * 0.50f) * flm_expf(-0.9f * t_norm);
                float bub_chirp = ph * (0.85f + 0.45f * c_jit) * (1.0f + 1.35f * t_norm * t_norm);
                float bubble = flm_sin_turns(bub_chirp) * flm_sin_turns(0.5f * t_norm)
                             * (0.65f + 0.35f * flm_sin_turns(t_norm * 5.0f));
                float ice_p = flm_sin_turns(ph)
                            + (0.45f + 0.55f * c_jit) * flm_sin_turns(ph * 2.414f)
                            + (0.28f + 0.65f * c_jit) * flm_sin_turns(ph * 4.371f);
                float crack_trig = ((i % 47u) < 4u) ? (1.0f - (float)(i % 47u) * 0.25f) : 0.0f;
                float ice_crack = ice_p * (0.55f + 0.45f * flm_expf(-2.6f * t_norm))
                                + fl_mosaic_rand_bi(&rng) * (0.16f + 0.42f * c_jit) * (0.25f + 0.75f * crack_trig);
                float cold_swp = 0.62f * flm_sin_turns(ph * (1.0f - 0.18f * t_norm))
                               + 0.42f * flm_sin_turns(ph * 1.498f + 0.12f * flm_sin_turns(t_norm * 3.0f));
                if (col < 2u) {
                    s = 0.68f * sub_thud + 0.32f * cold_swp;
                } else if (col < 5u) {
                    float w_b = (col == 2u) ? 0.55f : 0.80f;
                    s = w_b * bubble + (1.0f - w_b) * cold_swp + 0.18f * sub_thud;
                } else {
                    float w_i = (col == 5u) ? 0.65f : 0.90f;
                    s = w_i * ice_crack + (1.0f - w_i) * bubble;
                }
                s = flm_tanhf(s * 1.15f);
                break;
            }
            case FL_MOSAIC_BANK_CHITIN:
            default: {
                float creak_ph = (float)((i * (18u + (row * 5u))) % FL_MOSAIC_ATOM_LEN) / (float)FL_MOSAIC_ATOM_LEN;
                float creak_imp = flm_expf(-14.0f * creak_ph);
                float creak_body = flm_sin_turns(ph) + 0.55f * flm_sin_turns(ph * 1.63f) + 0.35f * flm_sin_turns(ph * 2.38f);
                float creak = creak_body * (0.35f + 0.65f * creak_imp);
                float bow_am = 0.68f + 0.32f * flm_sin_turns(t_norm * (2.5f + 3.5f * c_jit));
                float bowed = (flm_sin_turns(ph) + (0.45f + 0.45f * c_jit) * flm_sin_turns(ph * 2.756f)
                            + (0.20f + 0.45f * c_jit) * flm_sin_turns(ph * 5.404f)) * bow_am;
                float scrape_mod = flm_sin_turns(ph * 2.631f);
                float scrape = flm_sin_turns(ph * 1.19f + (0.45f + 1.35f * c_jit) * scrape_mod)
                             * (0.72f + 0.28f * flm_sin_turns(ph * 3.17f));
                uint32_t clk_period = 24u + ((7u - col) * 9u);
                float clk_env = flm_expf(-18.0f * ((float)(i % clk_period) / (float)clk_period));
                float chitin_clk = (flm_sin_turns(ph * 1.92f) + 0.7f * flm_sin_turns(ph * 3.31f)
                                  + 0.45f * fl_mosaic_rand_bi(&rng)) * clk_env;
                if (col < 2u) {
                    s = 0.65f * creak + 0.35f * bowed;
                } else if (col < 5u) {
                    s = 0.72f * bowed + 0.28f * scrape;
                } else if (col < 7u) {
                    s = 0.74f * scrape + 0.26f * chitin_clk;
                } else {
                    s = 0.80f * chitin_clk + 0.20f * scrape;
                }
                s = flm_tanhf(s * (1.05f + 0.35f * c_jit));
                break;
            }
            }

            if (i < 12u) {
                s *= (float)i * (1.0f / 12.0f);
            } else if (i > FL_MOSAIC_ATOM_LEN - 12u) {
                s *= (float)(FL_MOSAIC_ATOM_LEN - i) * (1.0f / 12.0f);
            }
            tmp[i] = s;
            if (flm_fabsf(s) > pk) {
                pk = flm_fabsf(s);
            }
        }

        {
            float sc = (pk > 1e-4f) ? (25600.0f / pk) : 0.0f;
            for (i = 0u; i < FL_MOSAIC_ATOM_LEN; ++i) {
                int32_t v = (int32_t)(tmp[i] * sc);
                if (v > 32767) { v = 32767; }
                if (v < -32767) { v = -32767; }
                dst[i] = (int16_t)v;
            }
        }

        fl_mosaic_analyze_slice(pcm_out, 0u, a * FL_MOSAIC_ATOM_LEN,
                                (uint16_t)FL_MOSAIC_ATOM_LEN, fs, &atoms_out[a]);
    }
}

float fl_mosaic_read_atom(const int16_t *pcm, uint32_t mask,
                          const fl_mosaic_atom_t *atom, float pos)
{
    uint32_t len = atom->len ? (uint32_t)atom->len : 1u;
    uint32_t loop_span = (len >= 96u) ? (len - 48u) : len;
    uint32_t off = atom->offset;
    float p = pos;

    while (p >= (float)len) {
        p -= (float)loop_span;
    }
    if (p < 0.0f) {
        p = 0.0f;
    }

    {
        uint32_t idx = (uint32_t)p;
        float mu = p - (float)idx;
        uint32_t i0 = (idx > 0u) ? (idx - 1u) : 0u;
        uint32_t i1 = idx;
        uint32_t i2 = (idx + 1u < len) ? (idx + 1u) : (len - 1u);
        uint32_t i3 = (idx + 2u < len) ? (idx + 2u) : (len - 1u);
        float y0 = (float)pcm[mask ? ((off + i0) & mask) : (off + i0)] * (1.0f / 32768.0f);
        float y1 = (float)pcm[mask ? ((off + i1) & mask) : (off + i1)] * (1.0f / 32768.0f);
        float y2 = (float)pcm[mask ? ((off + i2) & mask) : (off + i2)] * (1.0f / 32768.0f);
        float y3 = (float)pcm[mask ? ((off + i3) & mask) : (off + i3)] * (1.0f / 32768.0f);
        float s_main = flm_hermite4(mu, y0, y1, y2, y3);

        if (len >= 96u && p >= (float)loop_span) {
            float xf = flm_clampf((p - (float)loop_span) * (1.0f / 48.0f), 0.0f, 1.0f);
            float p2 = p - (float)loop_span;
            uint32_t j1 = (uint32_t)p2;
            float mu2 = p2 - (float)j1;
            uint32_t j0 = (j1 > 0u) ? (j1 - 1u) : 0u;
            uint32_t j2 = (j1 + 1u < len) ? (j1 + 1u) : (len - 1u);
            uint32_t j3 = (j1 + 2u < len) ? (j1 + 2u) : (len - 1u);
            float z0 = (float)pcm[mask ? ((off + j0) & mask) : (off + j0)] * (1.0f / 32768.0f);
            float z1 = (float)pcm[mask ? ((off + j1) & mask) : (off + j1)] * (1.0f / 32768.0f);
            float z2 = (float)pcm[mask ? ((off + j2) & mask) : (off + j2)] * (1.0f / 32768.0f);
            float z3 = (float)pcm[mask ? ((off + j3) & mask) : (off + j3)] * (1.0f / 32768.0f);
            float s_wrap = flm_hermite4(mu2, z0, z1, z2, z3);
            return s_main + (s_wrap - s_main) * xf;
        }
        return s_main;
    }
}

uint16_t fl_mosaic_knn_pick(const fl_mosaic_atom_t *atoms, float qx, float qy,
                            float rad01, uint32_t *rng, uint32_t *rr_k, uint8_t prev_atom)
{
    uint32_t k_max = 1u + (uint32_t)(rad01 * 5.0f + 0.5f);
    uint16_t best_idx[6] = { 0u, 0u, 0u, 0u, 0u, 0u };
    float    best_d2[6]  = { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f };
    uint32_t a, m;
    uint32_t found = 0u;

    if (k_max > 6u) {
        k_max = 6u;
    }
    for (a = 0u; a < FL_MOSAIC_ATOMS; ++a) {
        float dx, dy, df, d2;
        if (!atoms[a].valid) {
            continue;
        }
        dx = atoms[a].cent - qx;
        dy = atoms[a].f0_est - qy;
        df = atoms[a].flatness - 0.35f * rad01;
        d2 = dx * dx + dy * dy + 0.06f * df * df;
        if (d2 < best_d2[k_max - 1u]) {
            uint32_t ins = k_max - 1u;
            while (ins > 0u && d2 < best_d2[ins - 1u]) {
                best_d2[ins] = best_d2[ins - 1u];
                best_idx[ins] = best_idx[ins - 1u];
                ins--;
            }
            best_d2[ins] = d2;
            best_idx[ins] = (uint16_t)a;
            if (found < k_max) {
                found++;
            }
        }
    }
    if (found == 0u) {
        return 0u;
    }
    if (found == 1u) {
        return best_idx[0];
    }
    m = (*rr_k + (fl_mosaic_rng(rng) & 3u)) % found;
    (*rr_k)++;
    if (best_idx[m] == (uint16_t)prev_atom && found > 1u) {
        m = (m + 1u) % found;
    }
    return best_idx[m];
}
