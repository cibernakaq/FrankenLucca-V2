/* SPDX-License-Identifier: Apache-2.0 */
/* FL-Provenance: CLEAN_ROOM_V2 */
/* Wave G3 QA: 24-PPQN MIDI Clock Sync PLL (0xF8/FA/FB/FC) & FLC1 CC Learn TLV. */

#include "fl_v2/fl_cc_learn.h"
#include "fl_v2/fl_midi_clock.h"

#include <math.h>
#include <stdio.h>

static int test_midi_clock_pll(void)
{
    fl_midi_clock_t tx, rx;
    uint8_t ev[64];
    uint32_t total_tx = 0u, b, k;
    fl_midi_clock_init(&tx, 48000.0, 138.0f);
    fl_midi_clock_init(&rx, 48000.0, 120.0f);
    fl_midi_clock_set_mode(&rx, FL_MIDI_CLK_EXTERNAL);

    if (!fl_midi_clock_rx_byte(&tx, FL_MIDI_RT_START)) { return 1; }
    if (!fl_midi_clock_rx_byte(&rx, FL_MIDI_RT_START)) { return 1; }

    /* Run 4 seconds of internal 138 BPM clock feeding external PLL. */
    for (b = 0u; b < 750u; ++b) {
        uint32_t n = fl_midi_clock_process(&tx, 256u, ev, 64u);
        (void)fl_midi_clock_process(&rx, 256u, NULL, 0u);
        for (k = 0u; k < n; ++k) {
            if (ev[k] != FL_MIDI_RT_CLOCK) { return 1; }
            (void)fl_midi_clock_rx_byte(&rx, ev[k]);
            total_tx++;
        }
    }
    if (!rx.locked || fabsf(fl_midi_clock_get_bpm(&rx) - 138.0f) > 2.5f) {
        fprintf(stderr, "FAIL: MIDI Clock PLL bpm=%.2f locked=%u tx=%u\n",
                (double)fl_midi_clock_get_bpm(&rx), rx.locked, total_tx);
        return 1;
    }
    if (!fl_midi_clock_rx_byte(&tx, FL_MIDI_RT_STOP) || tx.running != 0u) { return 1; }
    printf("  MIDI Clock OK: target=138.0 locked=%.2f BPM pulses=%u\n",
           (double)fl_midi_clock_get_bpm(&rx), total_tx);
    return 0;
}

static int test_cc_learn_tlv(void)
{
    fl_cc_learn_table_t a, b;
    uint8_t buf[1024];
    size_t n;
    uint16_t pid = 0u;
    float val = 0.0f;

    fl_cc_learn_clear(&a);
    fl_cc_learn_clear(&b);
    if (!fl_cc_learn_bind(&a, 0u, 74u, 32u, 20.0f, 20000.0f)) { return 1; }
    if (!fl_cc_learn_bind(&a, 0xFFu, 71u, 33u, 0.0f, 1.0f)) { return 1; }
    if (!fl_cc_learn_resolve(&a, 5u, 71u, 127u, &pid, &val) || pid != 33u || fabsf(val - 1.0f) > 1e-4f) {
        fprintf(stderr, "FAIL: OMNI CC resolve failed\n");
        return 1;
    }
    n = fl_cc_learn_save_tlv(&a, buf, sizeof(buf));
    if (n == 0u || fl_cc_learn_load_tlv(&b, buf, n) != FL_CC_TLV_OK || b.count != 2u) {
        fprintf(stderr, "FAIL: FLC1 TLV roundtrip failed\n");
        return 1;
    }
    /* Flip 1 byte to verify CRC-32 rejection. */
    buf[n - 1u] ^= 0x5Au;
    if (fl_cc_learn_load_tlv(&b, buf, n) != FL_CC_TLV_ERR_CRC) {
        fprintf(stderr, "FAIL: FLC1 CRC tamper not rejected\n");
        return 1;
    }
    /* Reject invalid magic / truncated buffer. */
    if (fl_cc_learn_load_tlv(&b, buf, 4u) != FL_CC_TLV_ERR_SIZE) { return 1; }
    buf[0] = 'X';
    if (fl_cc_learn_load_tlv(&b, buf, n) != FL_CC_TLV_ERR_MAGIC) { return 1; }
    printf("  FLC1 CC Learn OK: %zu bytes, roundtrip + CRC tamper PASS\n", n);
    return 0;
}

int main(void)
{
    if (test_midi_clock_pll() != 0) { return 1; }
    if (test_cc_learn_tlv() != 0) { return 1; }
    printf("PASS: test_midi_clock_and_cc_learn\n");
    return 0;
}
