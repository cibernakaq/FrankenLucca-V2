/* SPDX-License-Identifier: Apache-2.0 */
/* Clean-room linear Standard MIDI File (SMF Type 0/1) parser, RT player & exporter. */

#include "fl_v2/fl_midi_player.h"
#include "fl_v2/fl_spsc.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FL_MIDI_MAX_TEMPO_CHANGES 4096u
#define FL_MIDI_PPQ_EXPORT        480u

typedef enum fl_midi_ev_kind {
    FL_MEV_NOTE_OFF = 0,
    FL_MEV_NOTE_ON  = 1,
    FL_MEV_CC       = 2,
    FL_MEV_PITCH    = 3,
    FL_MEV_PRESSURE = 4
} fl_midi_ev_kind_t;

typedef struct fl_midi_raw_ev {
    uint64_t tick;
    uint32_t order;
    uint8_t  kind;
    uint8_t  ch;
    uint8_t  d1;
    uint8_t  d2;
} fl_midi_raw_ev_t;

typedef struct fl_midi_tempo_pt {
    uint64_t tick;
    uint32_t us_per_q;
    double   time_sec;
} fl_midi_tempo_pt_t;

typedef struct fl_midi_ev {
    double  time_sec;
    uint8_t kind;
    uint8_t ch;
    uint8_t d1;
    uint8_t d2;
} fl_midi_ev_t;

struct fl_midi_player {
    double              sample_rate;
    fl_midi_ev_t       *events;
    uint32_t            event_count;
    uint32_t            cursor;
    double              duration_sec;
    double              pos_sec;
    float               tempo_scale;
    uint8_t             playing;
    uint8_t             loop;
    uint16_t            rt_prev_ch_mask;
    uint64_t            notes_fired;
    /* RT-safe A/B loop range (seqlock + bitcast uint64_t for portable C11 atomics). */
    FL_ATOMIC(uint32_t) loop_range_seq;
    FL_ATOMIC(uint64_t) loop_start_bits;
    FL_ATOMIC(uint64_t) loop_end_bits;
    double              rt_loop_start_sec;
    double              rt_loop_end_sec;
    /* RT-safe GM 16-channel enable mask (bit c = 1 enabled, 0 muted). */
    FL_ATOMIC(uint32_t) channel_mask;
    uint64_t            rt_notes_lo[16];
    uint64_t            rt_notes_hi[16];
};

static uint64_t midi_d2u(double v) { uint64_t u; memcpy(&u, &v, sizeof(u)); return u; }
static double   midi_u2d(uint64_t u) { double v; memcpy(&v, &u, sizeof(v)); return v; }

static void midi_note_set(fl_midi_player_t *p, uint8_t ch, uint8_t note)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n = (uint32_t)(note & 0x7Fu);
    if (n < 64u) { p->rt_notes_lo[c] |= ((uint64_t)1u << n); }
    else { p->rt_notes_hi[c] |= ((uint64_t)1u << (n - 64u)); }
}

static void midi_note_clr(fl_midi_player_t *p, uint8_t ch, uint8_t note)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n = (uint32_t)(note & 0x7Fu);
    if (n < 64u) { p->rt_notes_lo[c] &= ~((uint64_t)1u << n); }
    else { p->rt_notes_hi[c] &= ~((uint64_t)1u << (n - 64u)); }
}

static void midi_notes_clear_all(fl_midi_player_t *p)
{
    memset(p->rt_notes_lo, 0, sizeof(p->rt_notes_lo));
    memset(p->rt_notes_hi, 0, sizeof(p->rt_notes_hi));
}

static void midi_flush_muted_channel(fl_midi_player_t *p, fl_core_t *core, uint8_t ch)
{
    uint32_t c = (uint32_t)(ch & 0x0Fu), n;
    uint64_t lo = p->rt_notes_lo[c], hi = p->rt_notes_hi[c];
    for (n = 0u; lo != 0u && n < 64u; ++n) {
        if (((lo >> n) & (uint64_t)1u) != 0u) { fl_core_note_off_ch(core, ch, (uint8_t)n, 0u); }
    }
    for (n = 0u; hi != 0u && n < 64u; ++n) {
        if (((hi >> n) & (uint64_t)1u) != 0u) { fl_core_note_off_ch(core, ch, (uint8_t)(n + 64u), 0u); }
    }
    p->rt_notes_lo[c] = 0u;
    p->rt_notes_hi[c] = 0u;
}

static uint32_t midi_find_cursor(const fl_midi_player_t *player, double time_sec)
{
    uint32_t lo = 0u, hi = player->event_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (player->events[mid].time_sec < time_sec) { lo = mid + 1u; } else { hi = mid; }
    }
    return lo;
}

static void midi_read_loop_range_rt(fl_midi_player_t *player)
{
    uint32_t s0 = FL_ATOMIC_LOAD(&player->loop_range_seq, FL_MO_ACQUIRE);
    if ((s0 & 1u) != 0u) { return; }
    {
        uint64_t sb = FL_ATOMIC_LOAD(&player->loop_start_bits, FL_MO_RELAXED);
        uint64_t eb = FL_ATOMIC_LOAD(&player->loop_end_bits, FL_MO_RELAXED);
        if (s0 == FL_ATOMIC_LOAD(&player->loop_range_seq, FL_MO_ACQUIRE)) {
            player->rt_loop_start_sec = midi_u2d(sb);
            player->rt_loop_end_sec = midi_u2d(eb);
        }
    }
}

static void midi_dispatch_until(fl_midi_player_t *player, fl_core_t *core,
                                double limit_sec, uint16_t mask, int inclusive)
{
    while (player->cursor < player->event_count) {
        const fl_midi_ev_t *ev = &player->events[player->cursor];
        if (inclusive ? (ev->time_sec > limit_sec) : (ev->time_sec >= limit_sec)) {
            break;
        }
        player->cursor++;
        switch (ev->kind) {
        case FL_MEV_NOTE_ON: {
            uint8_t ch = (uint8_t)(ev->ch & 0x0Fu);
            if (((mask >> ch) & 1u) != 0u) {
                fl_core_note_on_ch(core, ch, ev->d1, ev->d2);
                midi_note_set(player, ch, ev->d1);
                player->notes_fired++;
            }
            break;
        }
        case FL_MEV_NOTE_OFF: {
            uint8_t ch = (uint8_t)(ev->ch & 0x0Fu);
            fl_core_note_off_ch(core, ch, ev->d1, 0u);
            midi_note_clr(player, ch, ev->d1);
            break;
        }
        case FL_MEV_CC:
            if (ev->d1 == 1u) {
                fl_core_mod_wheel(core, ev->ch, (float)ev->d2 / 127.0f);
            } else if (ev->d1 == 123u) {
                fl_core_all_notes_off(core);
                midi_notes_clear_all(player);
            }
            break;
        case FL_MEV_PITCH: {
            int pb14 = (int)(((uint32_t)ev->d2 << 7u) | (uint32_t)ev->d1) - 8192;
            fl_core_mpe_pitch_bend(core, ev->ch, ((float)pb14 / 8192.0f) * 2.0f);
            break;
        }
        case FL_MEV_PRESSURE:
            fl_core_mpe_pressure(core, ev->ch, (float)ev->d1 / 127.0f);
            break;
        default:
            break;
        }
    }
}

static uint16_t midi_r16be(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8u) | (uint16_t)p[1]);
}

static uint32_t midi_r32be(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24u) |
           ((uint32_t)p[1] << 16u) |
           ((uint32_t)p[2] << 8u) |
           (uint32_t)p[3];
}

static int midi_read_vlq(const uint8_t *buf, size_t len, size_t *pos, uint32_t *out)
{
    uint32_t val = 0u;
    int i;
    for (i = 0; i < 4; ++i) {
        uint8_t b;
        if (*pos >= len) { return 0; }
        b = buf[(*pos)++];
        val = (val << 7u) | (uint32_t)(b & 0x7Fu);
        if ((b & 0x80u) == 0u) {
            *out = val;
            return 1;
        }
    }
    return 0;
}

static int cmp_tempo(const void *a, const void *b)
{
    const fl_midi_tempo_pt_t *ta = (const fl_midi_tempo_pt_t *)a;
    const fl_midi_tempo_pt_t *tb = (const fl_midi_tempo_pt_t *)b;
    if (ta->tick < tb->tick) { return -1; }
    if (ta->tick > tb->tick) { return 1; }
    return 0;
}

static int cmp_raw_ev(const void *a, const void *b)
{
    const fl_midi_raw_ev_t *ea = (const fl_midi_raw_ev_t *)a;
    const fl_midi_raw_ev_t *eb = (const fl_midi_raw_ev_t *)b;
    if (ea->tick < eb->tick) { return -1; }
    if (ea->tick > eb->tick) { return 1; }
    if (ea->order < eb->order) { return -1; }
    if (ea->order > eb->order) { return 1; }
    return 0;
}

static double ticks_to_sec(uint64_t tick, uint16_t ppq,
                           const fl_midi_tempo_pt_t *tempos, uint32_t tcount)
{
    uint32_t lo = 0u;
    uint32_t hi = tcount;
    const fl_midi_tempo_pt_t *tp;
    if (tcount == 0u) {
        return (double)tick * (0.5 / (double)ppq);
    }
    while (lo + 1u < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (tempos[mid].tick <= tick) { lo = mid; } else { hi = mid; }
    }
    tp = &tempos[lo];
    return tp->time_sec + (double)(tick - tp->tick) * ((double)tp->us_per_q * 1e-6 / (double)ppq);
}

fl_midi_player_t *fl_midi_player_create(double sample_rate)
{
    fl_midi_player_t *p = (fl_midi_player_t *)calloc(1u, sizeof(*p));
    if (p == NULL) { return NULL; }
    p->sample_rate = (isfinite(sample_rate) && sample_rate >= 8000.0 && sample_rate <= 384000.0)
        ? sample_rate : 48000.0;
    p->tempo_scale = 1.0f;
    p->rt_prev_ch_mask = 0xFFFFu;
    FL_ATOMIC_INIT(&p->loop_range_seq, 0u);
    FL_ATOMIC_INIT(&p->loop_start_bits, midi_d2u(0.0));
    FL_ATOMIC_INIT(&p->loop_end_bits, midi_d2u(0.0));
    FL_ATOMIC_INIT(&p->channel_mask, 0xFFFFu);
    return p;
}

void fl_midi_player_destroy(fl_midi_player_t *player)
{
    if (player == NULL) { return; }
    free(player->events);
    free(player);
}

void fl_midi_player_clear(fl_midi_player_t *player)
{
    if (player == NULL) { return; }
    free(player->events);
    player->events = NULL;
    player->event_count = 0u;
    player->cursor = 0u;
    player->duration_sec = 0.0;
    player->pos_sec = 0.0;
    player->playing = 0u;
    player->notes_fired = 0u;
    midi_notes_clear_all(player);
}

fl_midi_status_t fl_midi_player_load_smf(fl_midi_player_t *player,
                                         const uint8_t *data, size_t len)
{
    uint32_t hdr_len, trk_idx, i;
    uint16_t fmt, ntrks, division;
    size_t pos = 0u;
    fl_midi_raw_ev_t *raw = NULL;
    uint32_t raw_count = 0u, raw_cap = 0u, order_seq = 0u;
    fl_midi_tempo_pt_t *tempos = NULL;
    uint32_t tempo_count = 0u;
    fl_midi_ev_t *final_ev = NULL;
    uint64_t max_tick = 0u;
    fl_midi_status_t st = FL_MIDI_OK;

    if (player == NULL || data == NULL) { return FL_MIDI_ERR_NULL; }
    if (len < 14u) { return FL_MIDI_ERR_TRUNCATED; }
    if (memcmp(data, "MThd", 4u) != 0) { return FL_MIDI_ERR_BAD_HEADER; }
    hdr_len = midi_r32be(data + 4u);
    if (hdr_len < 6u || 8u + (size_t)hdr_len > len) { return FL_MIDI_ERR_BAD_HEADER; }
    fmt = midi_r16be(data + 8u);
    ntrks = midi_r16be(data + 10u);
    division = midi_r16be(data + 12u);
    if (fmt > 1u) { return FL_MIDI_ERR_UNSUPPORTED_FMT; }
    if (division == 0u || (division & 0x8000u) != 0u) { return FL_MIDI_ERR_BAD_DIVISION; }
    pos = 8u + (size_t)hdr_len;

    tempos = (fl_midi_tempo_pt_t *)calloc(FL_MIDI_MAX_TEMPO_CHANGES, sizeof(*tempos));
    if (tempos == NULL) { return FL_MIDI_ERR_OOM; }
    tempos[0].tick = 0u;
    tempos[0].us_per_q = 500000u; /* 120 BPM default */
    tempos[0].time_sec = 0.0;
    tempo_count = 1u;

    raw_cap = 256u;
    raw = (fl_midi_raw_ev_t *)malloc((size_t)raw_cap * sizeof(*raw));
    if (raw == NULL) {
        free(tempos);
        return FL_MIDI_ERR_OOM;
    }

    for (trk_idx = 0u; trk_idx < (uint32_t)ntrks; ++trk_idx) {
        uint32_t trk_len;
        size_t trk_end;
        uint64_t tick = 0u;
        uint8_t run_status = 0u;

        if (pos + 8u > len) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }
        if (memcmp(data + pos, "MTrk", 4u) != 0) { st = FL_MIDI_ERR_BAD_TRACK; goto fail; }
        trk_len = midi_r32be(data + pos + 4u);
        pos += 8u;
        if ((size_t)trk_len > len - pos) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }
        trk_end = pos + (size_t)trk_len;

        while (pos < trk_end) {
            uint32_t delta = 0u;
            uint8_t status;
            if (!midi_read_vlq(data, trk_end, &pos, &delta)) { st = FL_MIDI_ERR_BAD_TRACK; goto fail; }
            tick += (uint64_t)delta;
            if (tick > max_tick) { max_tick = tick; }
            if (pos >= trk_end) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }

            status = data[pos];
            if ((status & 0x80u) != 0u) {
                pos++;
                if (status < 0xF0u) { run_status = status; }
            } else {
                if (run_status == 0u) { st = FL_MIDI_ERR_BAD_TRACK; goto fail; }
                status = run_status;
            }

            if (status == 0xFFu) {
                uint8_t meta_type;
                uint32_t mlen = 0u;
                if (pos >= trk_end) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }
                meta_type = data[pos++];
                if (!midi_read_vlq(data, trk_end, &pos, &mlen) || (size_t)mlen > trk_end - pos) {
                    st = FL_MIDI_ERR_BAD_TRACK;
                    goto fail;
                }
                if (meta_type == 0x51u && mlen == 3u && tempo_count < FL_MIDI_MAX_TEMPO_CHANGES) {
                    uint32_t us = ((uint32_t)data[pos] << 16u) |
                                  ((uint32_t)data[pos + 1u] << 8u) |
                                  (uint32_t)data[pos + 2u];
                    if (us >= 10000u && us <= 10000000u) {
                        tempos[tempo_count].tick = tick;
                        tempos[tempo_count].us_per_q = us;
                        tempos[tempo_count].time_sec = 0.0;
                        tempo_count++;
                    }
                }
                pos += (size_t)mlen;
                if (meta_type == 0x2Fu) {
                    pos = trk_end;
                    break;
                }
            } else if (status == 0xF0u || status == 0xF7u) {
                uint32_t slen = 0u;
                if (!midi_read_vlq(data, trk_end, &pos, &slen) || (size_t)slen > trk_end - pos) {
                    st = FL_MIDI_ERR_BAD_TRACK;
                    goto fail;
                }
                pos += (size_t)slen;
            } else {
                uint8_t hi = (uint8_t)(status & 0xF0u);
                uint8_t ch = (uint8_t)(status & 0x0Fu);
                uint8_t d1 = 0u, d2 = 0u;
                int emit = 0;
                uint8_t kind = FL_MEV_NOTE_OFF;

                if (hi == 0xC0u || hi == 0xD0u) {
                    if (pos >= trk_end) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }
                    d1 = data[pos++];
                    if (hi == 0xD0u) { kind = FL_MEV_PRESSURE; emit = 1; }
                } else {
                    if (pos + 2u > trk_end) { st = FL_MIDI_ERR_TRUNCATED; goto fail; }
                    d1 = data[pos++];
                    d2 = data[pos++];
                    if (hi == 0x90u) {
                        kind = (d2 > 0u) ? FL_MEV_NOTE_ON : FL_MEV_NOTE_OFF;
                        emit = 1;
                    } else if (hi == 0x80u) {
                        kind = FL_MEV_NOTE_OFF;
                        emit = 1;
                    } else if (hi == 0xB0u && (d1 == 1u || d1 == 123u)) {
                        kind = FL_MEV_CC;
                        emit = 1;
                    } else if (hi == 0xE0u) {
                        kind = FL_MEV_PITCH;
                        emit = 1;
                    }
                }
                if (emit) {
                    if (raw_count >= FL_MIDI_MAX_EVENTS) { st = FL_MIDI_ERR_TOO_MANY_EVENTS; goto fail; }
                    if (raw_count == raw_cap) {
                        uint32_t new_cap = raw_cap * 2u;
                        fl_midi_raw_ev_t *tmp;
                        if (new_cap > FL_MIDI_MAX_EVENTS) { new_cap = FL_MIDI_MAX_EVENTS; }
                        tmp = (fl_midi_raw_ev_t *)realloc(raw, (size_t)new_cap * sizeof(*raw));
                        if (tmp == NULL) { st = FL_MIDI_ERR_OOM; goto fail; }
                        raw = tmp;
                        raw_cap = new_cap;
                    }
                    raw[raw_count].tick = tick;
                    raw[raw_count].order = order_seq++;
                    raw[raw_count].kind = kind;
                    raw[raw_count].ch = ch;
                    raw[raw_count].d1 = (uint8_t)(d1 & 0x7Fu);
                    raw[raw_count].d2 = (uint8_t)(d2 & 0x7Fu);
                    raw_count++;
                }
            }
        }
        pos = trk_end;
    }

    qsort(tempos, tempo_count, sizeof(*tempos), cmp_tempo);
    for (i = 1u; i < tempo_count; ++i) {
        uint64_t dt = tempos[i].tick - tempos[i - 1u].tick;
        tempos[i].time_sec = tempos[i - 1u].time_sec +
            (double)dt * ((double)tempos[i - 1u].us_per_q * 1e-6 / (double)division);
    }

    if (raw_count > 0u) {
        qsort(raw, raw_count, sizeof(*raw), cmp_raw_ev);
        final_ev = (fl_midi_ev_t *)malloc((size_t)raw_count * sizeof(*final_ev));
        if (final_ev == NULL) { st = FL_MIDI_ERR_OOM; goto fail; }
        for (i = 0u; i < raw_count; ++i) {
            final_ev[i].time_sec = ticks_to_sec(raw[i].tick, division, tempos, tempo_count);
            final_ev[i].kind = raw[i].kind;
            final_ev[i].ch = raw[i].ch;
            final_ev[i].d1 = raw[i].d1;
            final_ev[i].d2 = raw[i].d2;
        }
    }

    fl_midi_player_clear(player);
    player->events = final_ev;
    player->event_count = raw_count;
    player->duration_sec = ticks_to_sec(max_tick, division, tempos, tempo_count);
    free(raw);
    free(tempos);
    return FL_MIDI_OK;

fail:
    free(final_ev);
    free(raw);
    free(tempos);
    return st;
}

void fl_midi_player_set_playing(fl_midi_player_t *player, int playing, fl_core_t *core)
{
    if (player == NULL) { return; }
    if (!playing && player->playing) {
        if (core != NULL) { fl_core_all_notes_off(core); }
        midi_notes_clear_all(player);
    }
    player->playing = playing ? 1u : 0u;
}

int fl_midi_player_is_playing(const fl_midi_player_t *player)
{
    return (player != NULL && player->playing != 0u) ? 1 : 0;
}

void fl_midi_player_set_loop(fl_midi_player_t *player, int loop)
{
    if (player != NULL) { player->loop = loop ? 1u : 0u; }
}

void fl_midi_player_set_loop_range(fl_midi_player_t *player, double start_sec, double end_sec)
{
    double s = 0.0;
    double e = 0.0;
    uint32_t seq;
    if (player == NULL) { return; }
    if (isfinite(start_sec) && isfinite(end_sec)) {
        if (start_sec < 0.0) { start_sec = 0.0; }
        if (end_sec > start_sec) {
            s = start_sec;
            e = end_sec;
        }
    }
    seq = FL_ATOMIC_LOAD(&player->loop_range_seq, FL_MO_RELAXED);
    FL_ATOMIC_STORE(&player->loop_range_seq, seq + 1u, FL_MO_RELEASE);
    FL_ATOMIC_STORE(&player->loop_start_bits, midi_d2u(s), FL_MO_RELAXED);
    FL_ATOMIC_STORE(&player->loop_end_bits, midi_d2u(e), FL_MO_RELAXED);
    FL_ATOMIC_STORE(&player->loop_range_seq, seq + 2u, FL_MO_RELEASE);
}

void fl_midi_player_set_channel_mask(fl_midi_player_t *player, uint16_t mask16)
{
    if (player == NULL) { return; }
    FL_ATOMIC_STORE(&player->channel_mask, (uint32_t)mask16, FL_MO_RELEASE);
}

uint16_t fl_midi_player_get_channel_mask(const fl_midi_player_t *player)
{
    if (player == NULL) { return 0xFFFFu; }
    return (uint16_t)(FL_ATOMIC_LOAD(&((fl_midi_player_t *)player)->channel_mask, FL_MO_ACQUIRE) & 0xFFFFu);
}

void fl_midi_player_set_tempo_scale(fl_midi_player_t *player, float scale_025_40)
{
    if (player == NULL || !isfinite(scale_025_40)) { return; }
    if (scale_025_40 < 0.25f) { scale_025_40 = 0.25f; }
    if (scale_025_40 > 4.0f) { scale_025_40 = 4.0f; }
    player->tempo_scale = scale_025_40;
}

void fl_midi_player_seek_sec(fl_midi_player_t *player, double time_sec, fl_core_t *core)
{
    if (player == NULL || !isfinite(time_sec)) { return; }
    if (time_sec < 0.0) { time_sec = 0.0; }
    if (time_sec > player->duration_sec) { time_sec = player->duration_sec; }
    if (core != NULL) { fl_core_all_notes_off(core); }
    midi_notes_clear_all(player);
    player->pos_sec = time_sec;
    player->cursor = midi_find_cursor(player, time_sec);
}

uint32_t fl_midi_player_event_count(const fl_midi_player_t *player)
{
    return (player != NULL) ? player->event_count : 0u;
}

double fl_midi_player_duration_sec(const fl_midi_player_t *player)
{
    return (player != NULL) ? player->duration_sec : 0.0;
}

double fl_midi_player_position_sec(const fl_midi_player_t *player)
{
    return (player != NULL) ? player->pos_sec : 0.0;
}

uint64_t fl_midi_player_notes_fired(const fl_midi_player_t *player)
{
    return (player != NULL) ? player->notes_fired : 0u;
}

void fl_midi_player_process_block(fl_midi_player_t *player, fl_core_t *core, uint32_t frames)
{
    double next_sec;
    double ab_start;
    double ab_end;
    int ab_active;
    uint16_t mask;
    uint16_t newly_muted;

    if (player == NULL || core == NULL || frames == 0u) {
        return;
    }

    mask = (uint16_t)(FL_ATOMIC_LOAD(&player->channel_mask, FL_MO_ACQUIRE) & 0xFFFFu);
    newly_muted = (uint16_t)(player->rt_prev_ch_mask & (uint16_t)~mask);
    player->rt_prev_ch_mask = mask;
    if (newly_muted != 0u) {
        uint8_t ch;
        for (ch = 0u; ch < 16u; ++ch) {
            if (((newly_muted >> ch) & 1u) != 0u) {
                midi_flush_muted_channel(player, core, ch);
            }
        }
    }

    if (!player->playing || player->event_count == 0u) {
        return;
    }

    midi_read_loop_range_rt(player);
    ab_start = player->rt_loop_start_sec;
    ab_end = player->rt_loop_end_sec;
    if (player->duration_sec > 0.0 && ab_end > player->duration_sec) {
        ab_end = player->duration_sec;
    }
    ab_active = (player->loop != 0u &&
                 isfinite(ab_start) && isfinite(ab_end) &&
                 ab_end > ab_start) ? 1 : 0;

    next_sec = player->pos_sec + ((double)frames / player->sample_rate) * (double)player->tempo_scale;

    if (ab_active && next_sec >= ab_end) {
        double overshoot = 0.0;
        double wrap_len = ab_end - ab_start;
        double wrap_pos;
        if (player->pos_sec < ab_end) {
            midi_dispatch_until(player, core, ab_end, mask, 0);
            overshoot = next_sec - ab_end;
        }
        fl_core_all_notes_off(core);
        midi_notes_clear_all(player);
        if (overshoot >= wrap_len && wrap_len > 0.0) {
            overshoot = fmod(overshoot, wrap_len);
        }
        wrap_pos = ab_start + overshoot;
        if (!(wrap_pos >= ab_start && wrap_pos < ab_end)) {
            wrap_pos = ab_start;
        }
        player->cursor = midi_find_cursor(player, ab_start);
        player->pos_sec = wrap_pos;
        midi_dispatch_until(player, core, wrap_pos, mask, 1);
        return;
    }

    midi_dispatch_until(player, core, next_sec, mask, 1);
    player->pos_sec = next_sec;
    if (player->cursor >= player->event_count && player->pos_sec >= player->duration_sec) {
        if (player->loop) {
            fl_core_all_notes_off(core);
            midi_notes_clear_all(player);
            player->pos_sec = 0.0;
            player->cursor = 0u;
        } else {
            player->playing = 0u;
        }
    }
}

/* ---- SMF Type 1 Exporter ---- */

static int w_byte(uint8_t *buf, size_t cap, size_t *off, uint8_t b)
{
    if (*off >= cap) { return 0; }
    buf[(*off)++] = b;
    return 1;
}

static int w_u16be(uint8_t *buf, size_t cap, size_t *off, uint16_t v)
{
    return w_byte(buf, cap, off, (uint8_t)((v >> 8u) & 0xFFu)) &&
           w_byte(buf, cap, off, (uint8_t)(v & 0xFFu));
}

static int w_u32be(uint8_t *buf, size_t cap, size_t *off, uint32_t v)
{
    return w_byte(buf, cap, off, (uint8_t)((v >> 24u) & 0xFFu)) &&
           w_byte(buf, cap, off, (uint8_t)((v >> 16u) & 0xFFu)) &&
           w_byte(buf, cap, off, (uint8_t)((v >> 8u) & 0xFFu)) &&
           w_byte(buf, cap, off, (uint8_t)(v & 0xFFu));
}

static int w_vlq(uint8_t *buf, size_t cap, size_t *off, uint32_t v)
{
    uint8_t tmp[4];
    int n = 1;
    tmp[0] = (uint8_t)(v & 0x7Fu);
    while ((v >>= 7u) != 0u && n < 4) {
        tmp[n++] = (uint8_t)((v & 0x7Fu) | 0x80u);
    }
    while (n > 0) {
        if (!w_byte(buf, cap, off, tmp[--n])) { return 0; }
    }
    return 1;
}

size_t fl_midi_export_seq(const fl_seq_t *seq, uint8_t *buf, size_t capacity)
{
    size_t off = 0u;
    uint32_t us_per_q;
    uint32_t t;
    if (seq == NULL || buf == NULL || capacity < 64u) { return 0u; }

    us_per_q = (uint32_t)(60000000.0 / (double)((seq->bpm >= 20.0f && seq->bpm <= 300.0f) ? seq->bpm : 120.0f));
    /* Header: MThd len=6 fmt=1 tracks=5 division=480 */
    if (!w_byte(buf, capacity, &off, 'M') || !w_byte(buf, capacity, &off, 'T') ||
        !w_byte(buf, capacity, &off, 'h') || !w_byte(buf, capacity, &off, 'd') ||
        !w_u32be(buf, capacity, &off, 6u) ||
        !w_u16be(buf, capacity, &off, 1u) ||
        !w_u16be(buf, capacity, &off, (uint16_t)(1u + FL_SEQ_MAX_TRACKS)) ||
        !w_u16be(buf, capacity, &off, FL_MIDI_PPQ_EXPORT)) {
        return 0u;
    }

    /* Track 0: tempo map */
    if (!w_byte(buf, capacity, &off, 'M') || !w_byte(buf, capacity, &off, 'T') ||
        !w_byte(buf, capacity, &off, 'r') || !w_byte(buf, capacity, &off, 'k') ||
        !w_u32be(buf, capacity, &off, 11u) ||
        !w_vlq(buf, capacity, &off, 0u) ||
        !w_byte(buf, capacity, &off, 0xFFu) || !w_byte(buf, capacity, &off, 0x51u) ||
        !w_byte(buf, capacity, &off, 0x03u) ||
        !w_byte(buf, capacity, &off, (uint8_t)((us_per_q >> 16u) & 0xFFu)) ||
        !w_byte(buf, capacity, &off, (uint8_t)((us_per_q >> 8u) & 0xFFu)) ||
        !w_byte(buf, capacity, &off, (uint8_t)(us_per_q & 0xFFu)) ||
        !w_vlq(buf, capacity, &off, 0u) ||
        !w_byte(buf, capacity, &off, 0xFFu) || !w_byte(buf, capacity, &off, 0x2Fu) ||
        !w_byte(buf, capacity, &off, 0x00u)) {
        return 0u;
    }

    /* Tracks 1..4 */
    for (t = 0u; t < FL_SEQ_MAX_TRACKS; ++t) {
        const fl_seq_track_t *tr = &seq->tracks[t];
        uint32_t step_ticks = FL_MIDI_PPQ_EXPORT / 4u; /* 16th note = 120 ticks */
        uint32_t s;
        uint32_t last_tick = 0u;
        size_t len_pos, trk_start;

        if (!w_byte(buf, capacity, &off, 'M') || !w_byte(buf, capacity, &off, 'T') ||
            !w_byte(buf, capacity, &off, 'r') || !w_byte(buf, capacity, &off, 'k')) {
            return 0u;
        }
        len_pos = off;
        if (!w_u32be(buf, capacity, &off, 0u)) { return 0u; }
        trk_start = off;

        for (s = 0u; s < tr->length && s < FL_SEQ_MAX_STEPS; ++s) {
            const fl_seq_step_t *st = &tr->steps[s];
            uint32_t on_tick, gate_ticks, off_tick;
            uint8_t note, vel, ch;
            if (!st->active || tr->muted) { continue; }
            on_tick = s * step_ticks;
            gate_ticks = (step_ticks * (uint32_t)(st->gate_pct >= 1u && st->gate_pct <= 100u ? st->gate_pct : 50u)) / 100u;
            if (gate_ticks < 10u) { gate_ticks = 10u; }
            off_tick = on_tick + gate_ticks;
            note = (uint8_t)(st->note & 0x7Fu);
            vel = (st->velocity > 0u) ? (uint8_t)(st->velocity & 0x7Fu) : 100u;
            ch = (uint8_t)(tr->midi_channel & 0x0Fu);

            if (!w_vlq(buf, capacity, &off, on_tick - last_tick) ||
                !w_byte(buf, capacity, &off, (uint8_t)(0x90u | ch)) ||
                !w_byte(buf, capacity, &off, note) ||
                !w_byte(buf, capacity, &off, vel)) {
                return 0u;
            }
            if (!w_vlq(buf, capacity, &off, off_tick - on_tick) ||
                !w_byte(buf, capacity, &off, (uint8_t)(0x80u | ch)) ||
                !w_byte(buf, capacity, &off, note) ||
                !w_byte(buf, capacity, &off, 0u)) {
                return 0u;
            }
            last_tick = off_tick;
        }
        /* End of track */
        if (!w_vlq(buf, capacity, &off, 0u) ||
            !w_byte(buf, capacity, &off, 0xFFu) || !w_byte(buf, capacity, &off, 0x2Fu) ||
            !w_byte(buf, capacity, &off, 0x00u)) {
            return 0u;
        }
        {
            uint32_t trk_bytes = (uint32_t)(off - trk_start);
            size_t tmp_pos = len_pos;
            (void)w_u32be(buf, capacity, &tmp_pos, trk_bytes);
        }
    }
    return off;
}
