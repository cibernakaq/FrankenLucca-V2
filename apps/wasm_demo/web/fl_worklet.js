// SPDX-License-Identifier: Apache-2.0
// AudioWorkletProcessor driving the multi-instance FrankenLucca V2 WASM core.

class FrankenLuccaV2Processor extends AudioWorkletProcessor {
    constructor(options) {
        super();
        this.mod = null;
        this.ctx = 0;
        this.bufPtr = 0;
        this.bufFrames = 128;
        this.port.onmessage = (event) => this.handleMessage(event.data);
        if (options && options.processorOptions && options.processorOptions.wasmBinary) {
            this.initModule(options.processorOptions.wasmBinary);
        }
    }

    initModule(wasmBinary) {
        if (typeof globalThis.createFrankenLuccaV2 !== "function") {
            this.port.postMessage({ type: "error", message: "WASM factory missing in AudioWorkletGlobalScope" });
            return;
        }
        globalThis.createFrankenLuccaV2({ wasmBinary }).then((mod) => {
            this.mod = mod;
            this.ctx = mod._fl_demo_create(sampleRate);
            this.bufPtr = mod._malloc(this.bufFrames * 2 * 4);
            this.port.postMessage({
                type: "ready",
                engines: mod._fl_demo_engine_count(this.ctx),
                presets: mod._fl_demo_preset_count(),
                metaPresets: mod._fl_demo_meta_preset_count(),
            });
        }).catch((err) => {
            this.port.postMessage({ type: "error", message: String(err) });
        });
    }

    handleMessage(msg) {
        if (!this.mod || !this.ctx || !msg) return;
        const m = this.mod;
        switch (msg.type) {
            case "preset": m._fl_demo_apply_preset(this.ctx, msg.index | 0); break;
            case "metaPreset": m._fl_demo_apply_meta_preset(this.ctx, msg.index | 0); break;
            case "param": m._fl_demo_set_param(this.ctx, msg.id | 0, msg.value); break;
            case "noteOn": m._fl_demo_note_on(this.ctx, msg.note | 0, msg.vel | 0); break;
            case "noteOff": m._fl_demo_note_off(this.ctx, msg.note | 0); break;
            case "allNotesOff": m._fl_demo_all_notes_off(this.ctx); break;
            case "midiCC": {
                const cc = msg.cc & 0x7F;
                const val = msg.val & 0x7F;
                if (typeof m._fl_demo_midi_cc === "function") {
                    m._fl_demo_midi_cc(this.ctx, msg.ch & 0x0F, cc, val);
                } else {
                    const n = val / 127.0;
                    if (cc === 120 || cc === 123) { m._fl_demo_all_notes_off(this.ctx); }
                    else if (cc === 7) { m._fl_demo_set_param(this.ctx, 0, n); }
                    else if (cc === 71) { m._fl_demo_set_param(this.ctx, 33, n); }
                    else if (cc === 74) { m._fl_demo_set_param(this.ctx, 32, 20.0 * Math.pow(1000.0, n)); }
                    else if (cc >= 56 && cc <= 63) { m._fl_demo_set_param(this.ctx, 17 + (cc - 56), n); }
                }
                break;
            }
            case "pitchBend":
                if (typeof m._fl_demo_midi_pb === "function") {
                    m._fl_demo_midi_pb(this.ctx, msg.ch & 0x0F, msg.semitones || 0);
                }
                break;
            case "chPressure":
                if (typeof m._fl_demo_midi_pressure === "function") {
                    m._fl_demo_midi_pressure(this.ctx, msg.ch & 0x0F, msg.value || 0);
                }
                break;
            case "polyAT":
                if (typeof m._fl_demo_midi_poly_at === "function") {
                    m._fl_demo_midi_poly_at(this.ctx, msg.ch & 0x0F, msg.note & 0x7F, msg.value || 0);
                }
                break;
            case "midiClockByte":
                if (typeof m._fl_demo_midi_clock_byte === "function") {
                    m._fl_demo_midi_clock_byte(this.ctx, msg.byte & 0xFF);
                }
                break;
            case "mutate": m._fl_demo_mutate(this.ctx, msg.seed | 0); break;
            case "undo": m._fl_demo_undo(this.ctx); break;
            case "seqPlay": m._fl_demo_seq_set_playing(this.ctx, msg.playing ? 1 : 0); break;
            case "seqBpm": m._fl_demo_seq_set_bpm(this.ctx, msg.bpm); break;
            case "seqFill": m._fl_demo_seq_set_fill(this.ctx, msg.active ? 1 : 0); break;
            case "drawEqBand": m._fl_demo_ui_set_draweq_band(this.ctx, msg.band | 0, msg.gainDb || 0); break;
            case "phrasePreviewToggle": m._fl_demo_ui_phrase_preview_toggle(this.ctx); break;
            case "phrasePreviewStop": m._fl_demo_ui_phrase_preview_stop(this.ctx); break;
            case "phraseCommit": m._fl_demo_ui_phrase_commit_to_seq(this.ctx); break;
            case "gen":
                m._fl_demo_gen_track(this.ctx, msg.track | 0, msg.algo | 0,
                    msg.seed | 0, msg.length | 0, msg.scale | 0);
                break;
            case "tuning": m._fl_demo_set_tuning_preset(this.ctx, msg.preset | 0, msg.refA4 || 440); break;
            case "liveGenApply":
                m._fl_demo_live_gen_apply(this.ctx, msg.scene | 0, msg.drift || 0.2, msg.lock ? 1 : 0);
                break;
            case "liveGenText": {
                const len = m.lengthBytesUTF8(msg.text || "") + 1;
                const p = m._malloc(len);
                m.stringToUTF8(msg.text || "", p, len);
                m._fl_demo_live_gen_text_seed(this.ctx, p, msg.cutup ? 1 : 0, msg.seed | 0);
                m._free(p);
                break;
            }
            case "liveGenImportUri": {
                const len = m.lengthBytesUTF8(msg.uri || "") + 1;
                const p = m._malloc(len);
                m.stringToUTF8(msg.uri || "", p, len);
                m._fl_demo_live_gen_import_uri(this.ctx, p);
                m._free(p);
                break;
            }
            case "dispose":
                m._free(this.bufPtr);
                m._fl_demo_destroy(this.ctx);
                this.ctx = 0;
                break;
            default: break;
        }
    }

    process(_inputs, outputs) {
        const output = outputs[0];
        if (!output || output.length === 0) return true;
        const outL = output[0];
        const outR = output[1] || output[0];
        if (!this.mod || !this.ctx || !this.bufPtr) {
            outL.fill(0);
            if (outR !== outL) outR.fill(0);
            return true;
        }
        const frames = outL.length;
        if (frames > this.bufFrames) {
            this.mod._free(this.bufPtr);
            this.bufFrames = frames;
            this.bufPtr = this.mod._malloc(frames * 2 * 4);
        }
        this.mod._fl_demo_process_interleaved(this.ctx, this.bufPtr, frames);
        const view = new Float32Array(this.mod.HEAPF32.buffer, this.bufPtr, frames * 2);
        for (let i = 0; i < frames; i++) {
            outL[i] = view[i * 2];
            outR[i] = view[i * 2 + 1];
        }
        return true;
    }
}

registerProcessor("frankenlucca-v2-processor", FrankenLuccaV2Processor);
