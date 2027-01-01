<!-- SPDX-License-Identifier: Apache-2.0 -->
# 06 — `ROMPLER-SF`, CC0 SF2/SFZ, 31 Studio FX & 3 Global Send Buses

This guide walks through FrankenLucca V2's sample-based acoustic instrument workflow (`ROMPLER-SF` #68 + `CC0` SoundFonts), the expanded **`31` studio FX suite**, and the **`3` global Send/Return buses**.

## 1. Playing `ROMPLER-SF` (Engine #68)

1. Select engine **`68 · ROMPLER-SF`** (or presets `1404..1423` such as *RSF Concert Grand Hall*, *RSF Chamber Strings*, *RSF Concert Flute Air*, *RSF Tenor Sax Warm*, *RSF Cathedral Organ*).
2. Use **Macro 1 (`Inst`)** to sweep across the 8 built-in multi-zone instruments:
   - `0`: Grand Piano · `1`: Chamber Strings · `2`: Concert Flute · `3`: Tenor Sax
   - `4`: Vibraphone · `5`: Pipe Organ · `6`: Concert Harp · `7`: Pizzicato
3. Shape realism with **Macro 2 (`Tone`)** (velocity-tracked ZDF lowpass), **Macro 3 (`Attack`)** (hammer/breath burst), **Macro 4 (`Ens`)** (vibrato/ensemble), **Macro 6 (`Body`)** (sympathetic body resonance), and **Macro 8 (`Warmth`)** (harmonic saturation with post-`tanh` DC blocking).

## 2. Loading External CC0 WAV, SF2 & SFZ Banks (`libs/fl_audio_io`)

V2 includes a clean-room control-thread loader (`fl_audio_decode_memory`, `fl_sf2_load_memory`, `fl_sfz_parse_text`) and ships **19 Versilian Studios `CC0-1.0` SoundFont 2.04 banks** under `assets/soundpacks/sf2_cc0/soundfonts/` plus `assets/samples-cc0/{PIANO,FLUTE,SAX}/`.

- All parsing runs off the real-time audio thread with strict RIFF chunk bounds checks, zone caps (`<= 128`), and `16M` frame caps.
- Supported audio formats: `WAV`, `MP3`, `FLAC`, and `Ogg Vorbis` (`NO_STDIO` sandboxed decoders).

## 3. The 31 Studio FX & 3 Global Send Buses

Follow the natural signal flow into **`INS FX 1–3`** (each slot selects any of `31` FX, `0..30`) and **`S1/S2/S3` Global Sends**:

| Family | FX Slots (`fl_fx_type_t`) |
|---|---|
| **Dynamics & EQ** | `DYNEQ` (2), `OTT3B` (11), `EQ 4-BAND` (13), `BUS COMP` (14), `TRANSIENT` (17), `M-S WIDTH` (19) |
| **Drive & Analog** | `TUBE RACK` (3), `BITCRUSH` (15), `WDF CLIP` (27, `chowdsp_wdf`), `NN-PREAMP` (28, neural GRU) |
| **Mod & Space** | `BBD MOD` (9), `ROTARY` (18), `PHASER 8P` (20), `TZ-FLANGE` (21), `DIM CHORUS` (22), `RING/HILB` (16), `DISPR` (1), `AMBI-VBAP` (7) |
| **Delay & Reverb** | `TAPE DLY` (10), `PING-PONG` (23), `FDN8 REV` (8), `FEM 3D` (4), `SHIMMER` (24), `AIR-VERB` (25), `UPOLS CNV` (12) |
| **Spectral & Granular** | `SPFRZ` (5), `HTUNE` (6), `VOCODER 24` (26, 24-band), `STRETCH` (29, `signalsmith`), `GRAN CLOUD` (30) |

Global Send Buses default to **`S1 = FDN8 REV`**, **`S2 = PING-PONG`**, and **`S3 = SHIMMER`**, silence-gated for **`0%` idle CPU** when track sends are `0`. In **Studio Pro**, dial `S1 REV / S2 DLY / S3 SHM` directly in **DECK → Mixer (T1–T8)**.

---
**Navigation:** [← Prev: 05 — UserDspWasm](05_USER_DSP_WASM.md) | [Tutorials Hub](INDEX.md)
