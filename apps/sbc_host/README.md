# FrankenLucca V2 — Linux ARM64 SBC Host (Raspberry Pi 5 / CM5)

Portable C11 standalone host supporting headless WAV rendering, preset/engine inspection, `--self-test` CI verification, and optional ALSA PCM output.

## Cross-Compile for Raspberry Pi 5 / CM5

```bash
cmake -B build-rpi5 \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/rpi5-aarch64.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DFL_V2_SBC_ALSA=ON
cmake --build build-rpi5 --target fl_sbc_host -j
```

## Example Usage

```bash
./fl_sbc_host --self-test
./fl_sbc_host --list-engines
./fl_sbc_host --preset 384 --bpm 132 --gen 6 --tuning 1 --duration 4.0 --render-wav swarm_tonnetz.wav
```
