/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* 32 organic RK4 / golden-ratio quasiperiodic live modulation cords. */

#include "fl_v2/fl_live_cords.h"

#include <math.h>
#include <string.h>

#define FL_LC_PHI 1.6180339887498948482f
#define FL_LC_TAU 6.28318530717958647692f

void fl_live_cords_init(fl_live_cords_bank_t *bank, uint32_t seed)
{
    uint32_t i;
    float base = (float)(seed % 1000u) * 0.001f;
    if (bank == NULL) { return; }
    memset(bank, 0, sizeof(*bank));
    for (i = 0u; i < FL_LIVE_CORDS_COUNT; ++i) {
        float ang = (base + (float)i * FL_LC_PHI) * FL_LC_TAU;
        bank->cords[i].x = sinf(ang);
        bank->cords[i].y = cosf(ang);
        bank->cords[i].rate = 0.08f + 0.35f * fmodf((float)(i + 1u) * 0.6180339f, 1.0f);
        bank->cords[i].depth = 1.0f;
    }
}

/* RK4 harmonic/Duffing gentle oscillator step (strictly bounded, FS-invariant). */
void fl_live_cords_step(fl_live_cords_bank_t *bank, float dt_sec)
{
    uint32_t i, s, substeps;
    float dt_total, dt;
    if (bank == NULL) { return; }
    if (!isfinite(dt_sec) || dt_sec <= 0.0f) { return; }
    dt_total = (dt_sec > 0.05f) ? 0.05f : dt_sec;
    for (i = 0u; i < FL_LIVE_CORDS_COUNT; ++i) {
        fl_live_cord_t *c = &bank->cords[i];
        float rate = (isfinite(c->rate) && c->rate >= 0.0f) ? ((c->rate > 20.0f) ? 20.0f : c->rate) : 0.0f;
        float depth = isfinite(c->depth) ? c->depth : 0.0f;
        float w = FL_LC_TAU * rate;
        float x = isfinite(c->x) ? c->x : 1.0f;
        float y = isfinite(c->y) ? c->y : 0.0f;
        substeps = (w * dt_total > 0.5f) ? 4u : 1u;
        dt = dt_total / (float)substeps;
        for (s = 0u; s < substeps; ++s) {
            float k1x = w * y, k1y = -w * x;
            float k2x = w * (y + 0.5f * dt * k1y), k2y = -w * (x + 0.5f * dt * k1x);
            float k3x = w * (y + 0.5f * dt * k2y), k3y = -w * (x + 0.5f * dt * k2x);
            float k4x = w * (y + dt * k3y), k4y = -w * (x + dt * k3x);
            float r2;
            x += (dt / 6.0f) * (k1x + 2.0f * k2x + 2.0f * k3x + k4x);
            y += (dt / 6.0f) * (k1y + 2.0f * k2y + 2.0f * k3y + k4y);
            r2 = x * x + y * y;
            if (!isfinite(r2) || r2 < 0.01f || r2 > 2.5f) {
                x = 1.0f;
                y = 0.0f;
            } else {
                float norm = 1.5f - 0.5f * r2; /* Newton-Raphson unit circle stabilizer */
                x *= norm;
                y *= norm;
            }
        }
        c->x = x;
        c->y = y;
        {
            float out = x * depth;
            bank->out[i] = isfinite(out) ? out : 0.0f;
        }
    }
}
