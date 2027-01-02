/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Empirically calibrated BS.1770-4 per-engine linear trim table (79 engines).
 * Target: -16.0 LUFS sustained at MASTER_GAIN = 0.66f (66% default). */

#include "fl_v2/fl_engine_loudness_trim.h"

static const float k_fl_engine_loudness_trim[FL_ENGINE_TRIM_COUNT] = {
    0.4628f, /* eng  0: raw=-11.72 LUFS, tp= -5.51 dBTP ->  -6.69 dB */
    0.8268f, /* eng  1: raw=-16.76 LUFS, tp= -6.45 dBTP ->  -1.65 dB */
    2.4685f, /* eng  2: raw=-26.26 LUFS, tp=-11.54 dBTP ->  +7.85 dB */
    0.5296f, /* eng  3: raw=-12.89 LUFS, tp= -3.81 dBTP ->  -5.52 dB */
    1.1480f, /* eng  4: raw=-19.61 LUFS, tp=-11.00 dBTP ->  +1.20 dB */
    0.4914f, /* eng  5: raw=-12.24 LUFS, tp= -3.32 dBTP ->  -6.17 dB */
    1.6271f, /* eng  6: raw=-22.64 LUFS, tp=-16.10 dBTP ->  +4.23 dB */
    1.4123f, /* eng  7: raw=-21.41 LUFS, tp= -7.60 dBTP ->  +3.00 dB */
    1.9161f, /* eng  8: raw=-24.06 LUFS, tp=-11.55 dBTP ->  +5.65 dB */
    4.8465f, /* eng  9: raw=-32.12 LUFS, tp=-21.28 dBTP -> +13.71 dB */
    1.5379f, /* eng 10: raw=-22.15 LUFS, tp=-10.90 dBTP ->  +3.74 dB */
    0.7111f, /* eng 11: raw=-15.45 LUFS, tp= -8.26 dBTP ->  -2.96 dB */
    0.7761f, /* eng 12: raw=-16.21 LUFS, tp= -9.27 dBTP ->  -2.20 dB */
    0.4305f, /* eng 13: raw=-11.09 LUFS, tp= -2.44 dBTP ->  -7.32 dB */
    0.9035f, /* eng 14: raw=-17.53 LUFS, tp= -8.04 dBTP ->  -0.88 dB */
    0.4435f, /* eng 15: raw=-11.35 LUFS, tp= -6.67 dBTP ->  -7.06 dB */
    1.2792f, /* eng 16: raw=-20.55 LUFS, tp=-11.89 dBTP ->  +2.14 dB */
    4.2996f, /* eng 17: raw=-31.08 LUFS, tp=-18.39 dBTP -> +12.67 dB */
    2.3628f, /* eng 18: raw=-25.88 LUFS, tp=-12.19 dBTP ->  +7.47 dB */
    1.5116f, /* eng 19: raw=-22.00 LUFS, tp=-11.81 dBTP ->  +3.59 dB */
    2.1648f, /* eng 20: raw=-25.12 LUFS, tp=-12.67 dBTP ->  +6.71 dB */
    1.3738f, /* eng 21: raw=-21.17 LUFS, tp=-14.92 dBTP ->  +2.76 dB */
    0.5110f, /* eng 22: raw=-12.58 LUFS, tp= -5.46 dBTP ->  -5.83 dB */
    0.8758f, /* eng 23: raw=-17.26 LUFS, tp=-10.47 dBTP ->  -1.15 dB */
    0.8698f, /* eng 24: raw=-17.20 LUFS, tp=-11.21 dBTP ->  -1.21 dB */
    1.4469f, /* eng 25: raw=-21.62 LUFS, tp=-12.87 dBTP ->  +3.21 dB */
    0.7761f, /* eng 26: raw=-16.21 LUFS, tp=-10.16 dBTP ->  -2.20 dB */
    0.9066f, /* eng 27: raw=-17.56 LUFS, tp=-10.99 dBTP ->  -0.85 dB */
    1.7355f, /* eng 28: raw=-23.20 LUFS, tp=-14.13 dBTP ->  +4.79 dB */
    0.9140f, /* eng 29: raw=-17.63 LUFS, tp=-11.62 dBTP ->  -0.78 dB */
    1.8278f, /* eng 30: raw=-23.65 LUFS, tp=-12.42 dBTP ->  +5.24 dB */
    1.0726f, /* eng 31: raw=-19.02 LUFS, tp=-10.17 dBTP ->  +0.61 dB */
    0.9450f, /* eng 32: raw=-17.92 LUFS, tp=-10.64 dBTP ->  -0.49 dB */
    1.2343f, /* eng 33: raw=-20.24 LUFS, tp=-12.22 dBTP ->  +1.83 dB */
    0.6130f, /* eng 34: raw=-14.16 LUFS, tp= -8.22 dBTP ->  -4.25 dB */
    0.5860f, /* eng 35: raw=-13.77 LUFS, tp= -7.75 dBTP ->  -4.64 dB */
    0.6301f, /* eng 36: raw=-14.40 LUFS, tp= -7.95 dBTP ->  -4.01 dB */
    1.2821f, /* eng 37: raw=-20.57 LUFS, tp=-14.10 dBTP ->  +2.16 dB */
    1.5828f, /* eng 38: raw=-22.40 LUFS, tp= -8.98 dBTP ->  +3.99 dB */
    3.1623f, /* eng 39: raw=-32.55 LUFS, tp= -9.45 dBTP -> +10.00 dB */
    1.8790f, /* eng 40: raw=-23.89 LUFS, tp=-13.57 dBTP ->  +5.48 dB */
    0.9850f, /* eng 41: raw=-18.28 LUFS, tp= -9.56 dBTP ->  -0.13 dB */
    1.7556f, /* eng 42: raw=-23.30 LUFS, tp=-14.64 dBTP ->  +4.89 dB */
    0.8422f, /* eng 43: raw=-16.92 LUFS, tp= -7.55 dBTP ->  -1.49 dB */
    0.9108f, /* eng 44: raw=-17.60 LUFS, tp= -8.95 dBTP ->  -0.81 dB */
    0.6360f, /* eng 45: raw=-14.48 LUFS, tp= -8.00 dBTP ->  -3.93 dB */
    1.3425f, /* eng 46: raw=-20.97 LUFS, tp= -6.98 dBTP ->  +2.56 dB */
    0.5382f, /* eng 47: raw=-13.03 LUFS, tp= -7.38 dBTP ->  -5.38 dB */
    0.6997f, /* eng 48: raw=-15.31 LUFS, tp= -8.47 dBTP ->  -3.10 dB */
    1.3929f, /* eng 49: raw=-21.29 LUFS, tp=-11.70 dBTP ->  +2.88 dB */
    0.3647f, /* eng 50: raw= -9.65 LUFS, tp= -4.66 dBTP ->  -8.76 dB */
    0.9192f, /* eng 51: raw=-17.68 LUFS, tp=-10.41 dBTP ->  -0.73 dB */
    1.1761f, /* eng 52: raw=-19.82 LUFS, tp= -6.44 dBTP ->  +1.41 dB */
    0.3411f, /* eng 53: raw= -9.07 LUFS, tp= -3.55 dBTP ->  -9.34 dB */
    0.4139f, /* eng 54: raw=-10.75 LUFS, tp= -5.63 dBTP ->  -7.66 dB */
    2.7348f, /* eng 55: raw=-27.15 LUFS, tp=-17.43 dBTP ->  +8.74 dB */
    1.2515f, /* eng 56: raw=-20.36 LUFS, tp=-11.60 dBTP ->  +1.95 dB */
    1.1869f, /* eng 57: raw=-19.90 LUFS, tp=-10.19 dBTP ->  +1.49 dB */
    0.8688f, /* eng 58: raw=-17.19 LUFS, tp= -9.34 dBTP ->  -1.22 dB */
    1.3348f, /* eng 59: raw=-20.92 LUFS, tp= -9.96 dBTP ->  +2.51 dB */
    4.2798f, /* eng 60: raw=-31.04 LUFS, tp=-17.20 dBTP -> +12.63 dB */
    1.0850f, /* eng 61: raw=-19.12 LUFS, tp= -9.01 dBTP ->  +0.71 dB */
    2.0390f, /* eng 62: raw=-24.60 LUFS, tp= -9.55 dBTP ->  +6.19 dB */
    0.5241f, /* eng 63: raw=-12.80 LUFS, tp= -2.10 dBTP ->  -5.61 dB */
    3.1623f, /* eng 64: raw=-33.21 LUFS, tp= -6.75 dBTP -> +10.00 dB */
    0.9782f, /* eng 65: raw=-18.22 LUFS, tp= -9.70 dBTP ->  -0.19 dB */
    0.6885f, /* eng 66: raw=-15.17 LUFS, tp= -6.54 dBTP ->  -3.24 dB */
    0.3939f, /* eng 67: raw=-10.32 LUFS, tp= -2.43 dBTP ->  -8.09 dB */
    0.2663f, /* eng 68: raw= -6.92 LUFS, tp= -0.88 dBTP -> -11.49 dB */
    0.6426f, /* eng 69: raw=-14.57 LUFS, tp= -8.59 dBTP ->  -3.84 dB */
    2.1253f, /* eng 70: raw=-24.96 LUFS, tp=-14.30 dBTP ->  +6.55 dB */
    0.5175f, /* eng 71: raw=-12.69 LUFS, tp= -6.10 dBTP ->  -5.72 dB */
    0.9850f, /* eng 72: raw=-18.28 LUFS, tp=-12.12 dBTP ->  -0.13 dB */
    0.8146f, /* eng 73: raw=-16.63 LUFS, tp= -7.13 dBTP ->  -1.78 dB */
    1.4502f, /* eng 74: raw=-21.64 LUFS, tp= -3.67 dBTP ->  +3.23 dB */
    0.6713f, /* eng 75: raw=-14.95 LUFS, tp= -6.71 dBTP ->  -3.46 dB */
    0.8668f, /* eng 76: raw=-17.17 LUFS, tp= -7.05 dBTP ->  -1.24 dB */
    0.7708f, /* eng 77: raw=-16.15 LUFS, tp= -8.34 dBTP ->  -2.26 dB */
    1.0000f, /* eng 78: LABYRINTH — calibrate from true measured BS.1770-4 below */
};

float fl_engine_loudness_trim(uint32_t engine_id)
{
    if (engine_id >= FL_ENGINE_TRIM_COUNT) {
        return 1.0f;
    }
    return k_fl_engine_loudness_trim[engine_id];
}
