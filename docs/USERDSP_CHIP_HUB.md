<!-- SPDX-License-Identifier: Apache-2.0 -->
# FrankenLucca V2 — UserDSP WASM Chip Hub

Indexed **25 compiled `.wasm` chips** (3 ABIs: `C11 fl_dsp`, `Faust DSP`, `Heavy/PlugData hvcc`) and **4 PlugData source patches**.
Every chip runs inside the fuel-metered, memory-capped `wasm3` sandbox (`libs/fl_wasm/`, zero WASI).

## Compiled `.wasm` Chips

| Chip ID | ABI | Size (B) | Manifest | Params |
|---|---|---:|:---:|---:|
| `bamboo_wind_faust` | Faust DSP | 13368 | JSON | 0 |
| `bubbling_brook_faust` | Faust DSP | 15563 | JSON | 0 |
| `bubbling_stream` | C11 fl_dsp | 4111 | — | 0 |
| `chalkboard_nails` | C11 fl_dsp | 3768 | — | 0 |
| `child_giggle` | C11 fl_dsp | 4214 | — | 0 |
| `creaking_door` | C11 fl_dsp | 3820 | — | 0 |
| `creaking_door_faust` | Faust DSP | 15025 | JSON | 0 |
| `demo_sine` | C11 fl_dsp | 746 | — | 0 |
| `dog_whimper` | C11 fl_dsp | 3703 | — | 0 |
| `exhausted_panting` | C11 fl_dsp | 3886 | — | 0 |
| `glass_chimes_faust` | Faust DSP | 12219 | JSON | 0 |
| `glass_shatter_shards` | C11 fl_dsp | 4654 | — | 0 |
| `leaf_wind_aero` | C11 fl_dsp | 3983 | — | 0 |
| `pd_fm_bell_hvcc` | Heavy / PlugData (hvcc) | 2359 | JSON | 4 |
| `pd_karplus_pluck_hvcc` | Heavy / PlugData (hvcc) | 3300 | JSON | 4 |
| `pd_sub_acid_hvcc` | Heavy / PlugData (hvcc) | 1819 | JSON | 4 |
| `pd_wind_chime_hvcc` | Heavy / PlugData (hvcc) | 2916 | JSON | 4 |
| `rain_tin_roof_faust` | Faust DSP | 13563 | JSON | 0 |
| `rooster_crow` | C11 fl_dsp | 4036 | — | 0 |
| `rooster_crow_faust` | Faust DSP | 12260 | JSON | 0 |
| `thunder_lightning` | C11 fl_dsp | 4570 | — | 0 |
| `thunder_storm_faust` | Faust DSP | 15300 | JSON | 0 |
| `tin_roof_rain` | C11 fl_dsp | 5206 | — | 0 |
| `wood_knock_faust` | Faust DSP | 13369 | JSON | 0 |
| `wood_knock_modal` | C11 fl_dsp | 4259 | — | 0 |

## PlugData / Heavy Source Patches (`examples/plugdata/`)

| Patch | C Source | Size (B) |
|---|---|---:|
| `pd_fm_bell_hvcc.pd` | `pd_fm_bell_hvcc.c` | 292 |
| `pd_karplus_pluck_hvcc.pd` | `pd_karplus_pluck_hvcc.c` | 272 |
| `pd_sub_acid_hvcc.pd` | `pd_sub_acid_hvcc.c` | 297 |
| `pd_wind_chime_hvcc.pd` | `pd_wind_chime_hvcc.c` | 294 |
