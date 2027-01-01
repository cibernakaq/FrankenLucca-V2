# FrankenLucca V2 — Dedicated Hardware SBC Workstation Architecture (RPi 5 / CM5 / ARM64)

> **Product Boundary:** This blueprint defines the **`Apache-2.0` `FrankenLucca V2` Hardware Workstation** (`apps/sbc_host/`). It is **architecturally and UX-distinct** from **`FrankenLucca Studio Pro`** (the commercial Android tablet + Hexagon/NeuroPilot NPU host).

```mermaid
flowchart TB
    subgraph HW["Hardware Layer (RPi 5 / CM5 / Future ARM64 SBC)"]
        CPU["BCM2712 Quad Cortex-A76 @ 2.4 GHz\n(isolcpus=2,3 · PREEMPT_RT · SCHED_FIFO 95)"]
        RP1["RP1 Southbridge\n(GPIO Encoders, I2C OLED, UART MIDI, USB)"]
        DAC["I2S Stereo/Quad Codec or USB Class Audio\n(48/96 kHz · 64–128 frames · <5 ms RT)"]
        GPU["VideoCore VII (Mesa v3d)\nDRM/KMS · OpenGL ES 3.1 / Vulkan 1.2"]
    end

    subgraph CORE["FrankenLucca V2 Open-Core (Apache-2.0)"]
        ENG["fl_core_t* (8-Track T1..T8 · 69 Orthogonal Engines · Dual ZDF · INS 1..3 + 3 Sends)\n+ Lock-Free Scope Ring (256 Stereo Samples) · BS.1770-4 Limiter"]
        META["fl_engine_meta.c (.rodata)\n69×8 Macro Names · 9 Families · 31×3 FX Names"]
        UICORE["libs/fl_ui_core (16:10 960×600 HiDPI Vector Display List)\nOptional RGBA8888 Fallback · Direct Touch & Encoder Binding"]
        SEQ["fl_seq_t* (1024-Step × 8T + G3:GEN LAB + Tuning)"]
        PANEL["fl_hw_panel_t\n12 Physical Encoders (8 E1..E8 + 4 Live Quad Q1..Q4) · SHIFT Fine · 8 Soft Pages · A/B TLV"]
    end

    RP1 --> PANEL
    PANEL --> ENG
    PANEL --> SEQ
    PANEL --> UICORE
    META --> PANEL
    ENG --> DAC
    ENG -->|"fl_core_read_scope()"| PANEL
    UICORE -->|"fl_ui_cmd_list_t (zero-malloc)"| GPU
```

## 1. Real-Time Linux Kernel & Thread Isolation

- **Kernel:** 64-bit Linux with `CONFIG_PREEMPT_RT` enabled (Raspberry Pi OS RT or Yocto/Buildroot image).
- **CPU Isolation:** Boot command line reserves Cortex-A76 cores (`isolcpus=2,3 nohz_full=2,3 rcu_nocbs=2,3`) for the audio DSP thread and MIDI/clock scheduler.
- **Scheduling:** Audio callback thread runs `SCHED_FIFO` priority `95` with `mlockall(MCL_CURRENT | MCL_FUTURE)` and FTZ/DAZ enabled once at entry via `fl_audio_ftz_enter()`.
- **Core Guarantee:** Zero `malloc`, zero mutexes, zero filesystem/UI calls inside `fl_core_process()`.

## 2. Audio & MIDI Subsystem (`< 5 ms` Round-Trip)

- **Primary Path:** Direct **ALSA PCM** (`snd_pcm_mmap_*`, `64` or `128` frames, `2` periods at `48 kHz` or `96 kHz`) with **PipeWire** available for studio integration.
- **MIDI I/O:** Hardware DIN-5 via `RP1` UART (`31.25 kbaud`), USB Host MIDI, and optional TRS-A MIDI mapped through `fl_hal_host_t`.
- **Storage:** Optional CM5 eMMC or PCIe Gen 2 NVMe for user presets (`FLV2` TLV), sequences (`FLS2` TLV), and sandboxed `UserDspWasm` (`.wasm`) modules.

## 3. Physical Control Surface (`apps/sbc_host/fl_hw_panel.{h,c}`)

Designed around the **7"+ `16:10` IPS touchscreen** + **Push 3 / Waldorf Iridium** tactile paradigm—zero desktop mouse or Android touch assumptions:

- **12 Physical Endless Rotary Encoders:**
  - **`E1..E8` (8 Under-Screen Encoders)** with push switches and a dedicated **`SHIFT`** key for `5×` fine precision adjustments, aligned 1:1 with the `960×600` (`16:10`) Core Screen bottom bar.
  - **`Q1..Q4` (4 Live Performance Quad Encoders):** Always-active dedicated hardware controls for **`MASTER`**, **`BPM`**, **`CUTOFF`**, and **`RESO`**, independent of active soft-page.
- **8 Soft-Knob Pages (`fl_hw_page_t`):**
  1. `OSC_MACROS` — Engine-specific `M1..M8` labels straight from `fl_engine_macro_name()`.
  2. `ZDF_FILTER` — Enable, Mode (`0..8`), Log Cutoff, Resonance, Drive, SEM Morph, Engine Step, Master Gain.
  3. `ENV_MOD` — Delay, Attack, Decay, Sustain, Release, Portamento, LFO1 Rate, LFO2 Rate.
  4. `FX_RACK` — FX Type (`0..30`), Mix, named `P0/P1/P2` from `fl_fx_param_name()`, Detune, Waveform, Pulse Width.
  5. `SEQUENCER` — Play/Stop, BPM, Swing, Track (`T1..T8`), Length, Clock Mul, Clock Div, Mute.
  6. `GEN_LAB` — Algorithm (`0..9`), Root Note, Scale, Density, Seed Step, Trigger, Ensemble, Edit Op.
  7. `PRESETS` — Preset Index, Category, Engine Select, Save Slot A, Save Slot B, Flip A/B, Panic, Master.
  8. `SYSTEM` — Tuning Preset, Ref A4 Hz, Active Voices, LUFS/TP Readout, Dropped Events, Core Version.
- **A/B Instant Compare:** Real native `fl_core_save_state` / `fl_core_load_state` TLV snapshot pair inside `fl_hw_panel_t` (`FL_HW_TLV_MAX = 4096`).
- **Zero-Malloc Display Snapshot (`fl_hw_display_state_t`) + `libs/fl_ui_core`:** Drives a **7"+ `16:10` IPS display** (`960×600` logical HiDPI 2D vector command list via DRM/KMS + OpenGL ES 3.1 / Vulkan, or optional RGBA8888 fallback) at `60–120 FPS` without locking the DSP thread, complete with **128-point live stereo oscilloscope** via `fl_core_read_scope()`, active track mask (`T1..T8`), and Live Quad readouts.

## 4. Display Pipeline & Permissive UI Stack Choices (`0%` GPL)

Bypass X11/Wayland/desktop compositors entirely using **DRM/KMS** + **Mesa `v3d` (OpenGL ES 3.1 / Vulkan 1.2)** for ultra-low input-to-photon latency:

| Stack Option | License | Best For |
|---|---|---|
| **LVGL 9** (DRM/KMS backend) | `MIT` | Minimal RAM footprint, embedded TFT/OLED strips (`800×480` / `1024×600`) |
| **Dear ImGui** (GLES3 / Vulkan + DRM) | `MIT` | Ultra-fast 60–120 FPS custom rotary knobs, live scopes & patch diagrams |
| **Slint** | `MIT` / Commercial | Declarative modern vector hardware UI with crisp typography |

## 5. Cross-Compile & Verification

Using the checked-in `CMakePresets.json` (`linux-arm64-sbc` preset for Raspberry Pi 5 / Cortex-A76 NEON):

```bash
cmake --preset linux-arm64-sbc
cmake --build --preset linux-arm64-sbc --target fl_sbc_host -j
./build/linux-arm64-sbc/apps/sbc_host/fl_sbc_host --self-test
./build/linux-arm64-sbc/apps/sbc_host/fl_sbc_host --hw-panel-test
```

*(Or manually with `-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/rpi5-aarch64.cmake -DFL_V2_SBC_ALSA=ON`. On hosts without `aarch64-linux-gnu-gcc`, run the native desktop `fl_sbc_host --self-test` CTest target.)*

## 6. Clean Separation from `FrankenLucca Studio Pro`

- **`FrankenLucca V2` (`Apache-2.0`):** Portable core, DAW plugins (`CLAP`/`VST3`), browser `/demo/`, and this dedicated ARM64 SBC hardware workstation. No Android dependencies, no NPU runtime dependencies.
- **`FrankenLucca Studio Pro` (`Commercial`):** Android Jetpack Compose tablet cockpit adding **Qualcomm QNN Hexagon HTP / MediaTek NeuroPilot NPU** timbre inference, multi-touch `PADS`/`KEYS`/`XY`, and tablet-specific workflows.
