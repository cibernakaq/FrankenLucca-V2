/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* TIDE 1..3 (Sprott 1997/2000 RK4) & SWARM 1..8 (Hurwitz 1891 golden-ratio phi LFOs). */

#include "fl_v2/fl_organic_mod.h"

#include <math.h>
#include <string.h>

#define FL_OM_TAU 6.28318530717958647692f

/* Irrational golden-ratio spacing (phi = 1.61803399): 64.0s down to 2.2043s */
static const float k_swarm_period_s[FL_SWARM_COUNT] = {
    64.0000f, 39.5542f, 24.4458f, 15.1083f, 9.3375f, 5.7709f, 3.5666f, 2.2043f
};

static void sprott_deriv(float x, float y, float z, float *dx, float *dy, float *dz)
{
    *dx = y;
    *dy = z;
    *dz = -0.6f * z - y + fabsf(x) - 1.0f;
}

void fl_organic_mod_init(fl_organic_mod_t *om, uint32_t seed)
{
    uint32_t i;
    float s = (float)(seed & 0xFFu) * (1.0f / 256.0f);
    if (om == NULL) { return; }
    memset(om, 0, sizeof(*om));
    for (i = 0u; i < FL_TIDE_COUNT; ++i) {
        om->tide[i].x = 0.1f + 0.12f * (float)i + 0.08f * s;
        om->tide[i].y = 0.05f * (float)(i + 1u);
        om->tide[i].z = -0.04f;
        om->tide[i].rate = 0.45f + 0.35f * (float)i;
    }
    for (i = 0u; i < FL_SWARM_COUNT; ++i) {
        om->swarm_ph[i] = fmodf(s + (float)i * 0.61803398875f, 1.0f);
    }
}

void fl_organic_mod_step(fl_organic_mod_t *om, float dt_sec)
{
    uint32_t i;
    if (om == NULL || !isfinite(dt_sec) || dt_sec <= 0.0f) { return; }
    if (dt_sec > 0.12f) { dt_sec = 0.12f; }

    for (i = 0u; i < FL_TIDE_COUNT; ++i) {
        fl_tide_state_t *t = &om->tide[i];
        float h = dt_sec * t->rate;
        float k1x, k1y, k1z, k2x, k2y, k2z, k3x, k3y, k3z, k4x, k4y, k4z;
        if (h > 0.12f) { h = 0.12f; }

        sprott_deriv(t->x, t->y, t->z, &k1x, &k1y, &k1z);
        sprott_deriv(t->x + 0.5f * h * k1x, t->y + 0.5f * h * k1y, t->z + 0.5f * h * k1z, &k2x, &k2y, &k2z);
        sprott_deriv(t->x + 0.5f * h * k2x, t->y + 0.5f * h * k2y, t->z + 0.5f * h * k2z, &k3x, &k3y, &k3z);
        sprott_deriv(t->x + h * k3x, t->y + h * k3y, t->z + h * k3z, &k4x, &k4y, &k4z);

        t->x += (h / 6.0f) * (k1x + 2.0f * k2x + 2.0f * k3x + k4x);
        t->y += (h / 6.0f) * (k1y + 2.0f * k2y + 2.0f * k3y + k4y);
        t->z += (h / 6.0f) * (k1z + 2.0f * k2z + 2.0f * k3z + k4z);

        if (!isfinite(t->x) || !isfinite(t->y) || !isfinite(t->z) ||
            fabsf(t->x) > 8.0f || fabsf(t->y) > 8.0f || fabsf(t->z) > 8.0f) {
            t->x = 0.1f; t->y = 0.0f; t->z = 0.0f;
        }
        {
            float v = t->x * (1.0f / 1.85f);
            om->tide_out[i] = (v < -1.0f) ? -1.0f : (v > 1.0f ? 1.0f : v);
        }
    }

    for (i = 0u; i < FL_SWARM_COUNT; ++i) {
        om->swarm_ph[i] += dt_sec / k_swarm_period_s[i];
        if (om->swarm_ph[i] >= 1.0f) { om->swarm_ph[i] -= floorf(om->swarm_ph[i]); }
        om->swarm_out[i] = sinf(FL_OM_TAU * om->swarm_ph[i]);
    }
}
