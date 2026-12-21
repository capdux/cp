// Realtime Audio DSP Pipeline for Speech, VAD, AGC, Framing, Tone Synthesis,
// and Goertzel/DTMF Spectral Analysis (100% pure CP).

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const PI: f64 = 3.14159265358979323846;
pub const TWO_PI: f64 = 6.28318530717958647692;
pub const MIN_DB: f64 = -120.0;
pub const EPSILON: f64 = 1.0e-12;

// ============================================================================
// Section 1: Audio Format, Metrics & PCM16 <-> Float32 Conversion
// ============================================================================

pub struct DspAudioFormat {
    sample_rate: u32 = 16000,
    channels: u8 = 1,
    bits_per_sample: u8 = 16,

    pub fn bytesPerSample(): usize {
        return @as(usize, _.bits_per_sample) / 8;
    }

    pub fn samplesPerMs(): usize {
        return @as(usize, _.sample_rate) / 1000;
    }

    pub fn frameSamples(frame_ms: u32): usize {
        return (@as(usize, _.sample_rate) * @as(usize, frame_ms)) / 1000;
    }

    pub fn durationMs(num_frames: usize): f64 {
        if (_.sample_rate == 0) { return 0.0; }
        return (@as(f64, @floatFromInt(num_frames)) * 1000.0) / @as(f64, @floatFromInt(_.sample_rate));
    }
}

pub struct AudioStats {
    sample_count: usize = 0,
    peak: f32 = 0.0,
    rms: f32 = 0.0,
    rms_db: f64 = MIN_DB,
    peak_db: f64 = MIN_DB,
    dc_offset: f64 = 0.0,
    zero_crossing_rate: f64 = 0.0,
    clipping_samples: usize = 0,
    duration_ms: f64 = 0.0,
}

pub fn linearToDb(linear: f64): f64 {
    if (linear <= EPSILON) { return MIN_DB; }
    let db = 20.0 * std.math.log10(linear);
    return if (db < MIN_DB) MIN_DB else db;
}

pub fn dbToLinear(db: f64): f64 {
    if (db <= MIN_DB) { return 0.0; }
    return std.math.pow(f64, 10.0, db / 20.0);
}

pub fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

pub fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) { return lo; }
    if (v > hi) { return hi; }
    return v;
}

pub fn pcm16ToFloat32(allocator: std.mem.Allocator, pcm: []const i16): ![]f32 {
    let out = try unsafe { allocator.alloc(f32, pcm.len) };
    let i: usize = 0;
    while (i < pcm.len) {
        let s = pcm[i];
        if (s < 0) {
            out[i] = @as(f32, @floatFromInt(s)) / 32768.0;
        } else {
            out[i] = @as(f32, @floatFromInt(s)) / 32767.0;
        }
        i += 1;
    }
    return out;
}

pub fn float32ToPcm16(allocator: std.mem.Allocator, samples: []const f32): ![]i16 {
    let out = try unsafe { allocator.alloc(i16, samples.len) };
    let i: usize = 0;
    while (i < samples.len) {
        out[i] = floatSampleToI16(samples[i]);
        i += 1;
    }
    return out;
}

pub fn floatSampleToI16(sample: f32): i16 {
    let clamped = clampF32(sample, -1.0, 1.0);
    if (clamped <= -1.0) { return -32768; }
    if (clamped >= 1.0) { return 32767; }
    let scaled: f64 = if (clamped < 0.0) @as(f64, clamped) * 32768.0 else @as(f64, clamped) * 32767.0;
    let rounded: i32 = @intFromFloat(@round(scaled));
    if (rounded < -32768) { return -32768; }
    if (rounded > 32767) { return 32767; }
    let res: i16 = @intCast(rounded);
    return res;
}

pub fn pcm16BytesToFloat32(allocator: std.mem.Allocator, bytes_le: []const u8): ![]f32 {
    let count = bytes_le.len / 2;
    let out = try unsafe { allocator.alloc(f32, count) };
    let i: usize = 0;
    while (i < count) {
        let lo: u16 = bytes_le[i * 2];
        let hi: u16 = bytes_le[i * 2 + 1];
        let bits: u16 = lo | (hi << 8);
        let s: i16 = @bitCast(bits);
        out[i] = if (s < 0) @as(f32, @floatFromInt(s)) / 32768.0 else @as(f32, @floatFromInt(s)) / 32767.0;
        i += 1;
    }
    return out;
}

pub fn float32ToPcm16Bytes(allocator: std.mem.Allocator, samples: []const f32): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, samples.len * 2) };
    let i: usize = 0;
    while (i < samples.len) {
        let s = floatSampleToI16(samples[i]);
        let bits: u16 = @bitCast(s);
        let lo: u8 = @intCast(bits & 0xFF);
        let hi: u8 = @intCast((bits >> 8) & 0xFF);
        out[i * 2] = lo;
        out[i * 2 + 1] = hi;
        i += 1;
    }
    return out;
}

pub fn computeAudioStats(samples: []const f32, sample_rate: u32): AudioStats {
    if (samples.len == 0) { return AudioStats{}; }
    let sum: f64 = 0.0;
    let sum_sq: f64 = 0.0;
    let peak: f32 = 0.0;
    let clips: usize = 0;
    let zc: usize = 0;

    let i: usize = 0;
    while (i < samples.len) {
        let s = samples[i];
        let abs_s = @abs(s);
        if (abs_s > peak) { peak = abs_s; }
        if (abs_s >= 0.9999) { clips += 1; }
        let sf: f64 = s;
        sum += sf;
        sum_sq += sf * sf;
        if (i > 0) {
            let prev = samples[i - 1];
            if ((prev >= 0.0 && s < 0.0) || (prev < 0.0 && s >= 0.0)) {
                zc += 1;
            }
        }
        i += 1;
    }

    let n_f: f64 = @floatFromInt(samples.len);
    let rms_f64 = @sqrt(sum_sq / n_f);
    let zcr = if (samples.len > 1) @as(f64, @floatFromInt(zc)) / @as(f64, @floatFromInt(samples.len - 1)) else 0.0;
    let dur = if (sample_rate > 0) (n_f * 1000.0) / @as(f64, @floatFromInt(sample_rate)) else 0.0;

    return AudioStats{
        sample_count: samples.len,
        peak: peak,
        rms: @floatCast(rms_f64),
        rms_db: linearToDb(rms_f64),
        peak_db: linearToDb(peak),
        dc_offset: sum / n_f,
        zero_crossing_rate: zcr,
        clipping_samples: clips,
        duration_ms: dur,
    };
}

// ============================================================================
// Section 2: Stereo/Mono Channel Mixing & Linear Resampling
// ============================================================================

pub enum DownmixMode {
    Average,
    LeftOnly,
    RightOnly,
    EqualPower,
}

pub fn stereoToMono(allocator: std.mem.Allocator, stereo: []const f32, mode: DownmixMode): ![]f32 {
    let frames = stereo.len / 2;
    let out = try unsafe { allocator.alloc(f32, frames) };
    let inv_sqrt2: f32 = 0.70710678;
    let i: usize = 0;
    while (i < frames) {
        let l = stereo[i * 2];
        let r = stereo[i * 2 + 1];
        out[i] = switch (mode) {
            .Average => 0.5 * (l + r),
            .LeftOnly => l,
            .RightOnly => r,
            .EqualPower => clampF32((l + r) * inv_sqrt2, -1.0, 1.0),
        };
        i += 1;
    }
    return out;
}

pub fn monoToStereo(allocator: std.mem.Allocator, mono: []const f32): ![]f32 {
    return try monoToStereoPanned(allocator, mono, 0.0);
}

pub fn monoToStereoPanned(allocator: std.mem.Allocator, mono: []const f32, pan: f32): ![]f32 {
    let out = try unsafe { allocator.alloc(f32, mono.len * 2) };
    let p = clampF64(pan, -1.0, 1.0);
    let angle = (p + 1.0) * 0.25 * PI;
    let gain_l: f32 = @floatCast(@cos(angle));
    let gain_r: f32 = @floatCast(@sin(angle));
    let norm: f32 = if (@abs(p) < 1.0e-6) 1.0 else 1.41421356;

    let i: usize = 0;
    while (i < mono.len) {
        let s = mono[i];
        out[i * 2] = clampF32(s * gain_l * norm, -1.0, 1.0);
        out[i * 2 + 1] = clampF32(s * gain_r * norm, -1.0, 1.0);
        i += 1;
    }
    return out;
}

pub fn linearResample(
    allocator: std.mem.Allocator,
    samples: []const f32,
    src_rate: u32,
    dst_rate: u32
): ![]f32 {
    if (samples.len == 0 || src_rate == 0 || dst_rate == 0) {
        return try unsafe { allocator.alloc(f32, 0) };
    }
    if (src_rate == dst_rate) {
        return try unsafe { allocator.dupe(f32, samples) };
    }
    let ratio: f64 = @as(f64, @floatFromInt(src_rate)) / @as(f64, @floatFromInt(dst_rate));
    let dst_len_f = @as(f64, @floatFromInt(samples.len)) / ratio;
    let dst_len: usize = @intFromFloat(@max(1.0, @round(dst_len_f)));
    let out = try unsafe { allocator.alloc(f32, dst_len) };

    let i: usize = 0;
    while (i < dst_len) {
        let src_pos = @as(f64, @floatFromInt(i)) * ratio;
        let idx0: usize = @intFromFloat(@floor(src_pos));
        let frac: f32 = @floatCast(src_pos - @as(f64, @floatFromInt(idx0)));
        if (idx0 + 1 < samples.len) {
            out[i] = samples[idx0] * (1.0 - frac) + samples[idx0 + 1] * frac;
        } else if (idx0 < samples.len) {
            out[i] = samples[idx0];
        } else {
            out[i] = samples[samples.len - 1];
        }
        i += 1;
    }
    return out;
}

// ============================================================================
// Section 3: DC Removal, Pre-Emphasis, Biquad Filter, Normalizer & AGC
// ============================================================================

pub fn removeDcOffset(samples: []f32): f64 {
    if (samples.len == 0) { return 0.0; }
    let sum: f64 = 0.0;
    for (s of samples) { sum += s; }
    let mean = sum / @as(f64, @floatFromInt(samples.len));
    let mean_f32: f32 = @floatCast(mean);
    let i: usize = 0;
    while (i < samples.len) {
        samples[i] -= mean_f32;
        i += 1;
    }
    return mean;
}

pub struct DcBlocker {
    r: f64 = 0.995,
    prev_x: f64 = 0.0,
    prev_y: f64 = 0.0,

    pub static fn init(pole: f64): DcBlocker {
        return DcBlocker{ r: clampF64(pole, 0.9, 0.9999) };
    }

    pub fn reset(*_) {
        _.prev_x = 0.0;
        _.prev_y = 0.0;
    }

    pub fn processSample(*_, x: f32): f32 {
        let xf: f64 = x;
        let y = xf - _.prev_x + _.r * _.prev_y;
        _.prev_x = xf;
        _.prev_y = y;
        return @floatCast(y);
    }

    pub fn processBuffer(*_, samples: []f32) {
        let i: usize = 0;
        while (i < samples.len) {
            samples[i] = _.processSample(samples[i]);
            i += 1;
        }
    }
}

pub fn applyPreEmphasis(samples: []f32, coeff: f32) {
    if (samples.len < 2) { return; }
    let alpha = clampF32(coeff, 0.0, 0.999);
    let i: usize = samples.len - 1;
    while (i > 0) {
        samples[i] = samples[i] - alpha * samples[i - 1];
        i -= 1;
    }
}

pub fn applyDeEmphasis(samples: []f32, coeff: f32) {
    if (samples.len < 2) { return; }
    let alpha = clampF32(coeff, 0.0, 0.999);
    let i: usize = 1;
    while (i < samples.len) {
        samples[i] = clampF32(samples[i] + alpha * samples[i - 1], -1.0, 1.0);
        i += 1;
    }
}

pub enum BiquadKind {
    LowPass,
    HighPass,
    BandPass,
    Notch,
}

pub struct BiquadFilter {
    b0: f64 = 1.0,
    b1: f64 = 0.0,
    b2: f64 = 0.0,
    a1: f64 = 0.0,
    a2: f64 = 0.0,
    z1: f64 = 0.0,
    z2: f64 = 0.0,

    pub static fn design(kind: BiquadKind, sample_rate: u32, freq_hz: f64, q: f64): BiquadFilter {
        let fs: f64 = @floatFromInt(sample_rate);
        let f0 = clampF64(freq_hz, 1.0, fs * 0.49);
        let q_safe = @max(0.1, q);
        let w0 = TWO_PI * f0 / fs;
        let cos_w0 = @cos(w0);
        let sin_w0 = @sin(w0);
        let alpha = sin_w0 / (2.0 * q_safe);

        let b0: f64 = 1.0;
        let b1: f64 = 0.0;
        let b2: f64 = 0.0;
        let a0: f64 = 1.0 + alpha;
        let a1: f64 = -2.0 * cos_w0;
        let a2: f64 = 1.0 - alpha;

        switch (kind) {
            .LowPass => {
                b0 = (1.0 - cos_w0) * 0.5;
                b1 = 1.0 - cos_w0;
                b2 = (1.0 - cos_w0) * 0.5;
            },
            .HighPass => {
                b0 = (1.0 + cos_w0) * 0.5;
                b1 = -(1.0 + cos_w0);
                b2 = (1.0 + cos_w0) * 0.5;
            },
            .BandPass => {
                b0 = alpha;
                b1 = 0.0;
                b2 = -alpha;
            },
            .Notch => {
                b0 = 1.0;
                b1 = -2.0 * cos_w0;
                b2 = 1.0;
            },
        }
        return BiquadFilter{
            b0: b0 / a0,
            b1: b1 / a0,
            b2: b2 / a0,
            a1: a1 / a0,
            a2: a2 / a0,
        };
    }

    pub fn reset(*_) {
        _.z1 = 0.0;
        _.z2 = 0.0;
    }

    pub fn processSample(*_, x: f32): f32 {
        let xf: f64 = x;
        let y = _.b0 * xf + _.z1;
        _.z1 = _.b1 * xf - _.a1 * y + _.z2;
        _.z2 = _.b2 * xf - _.a2 * y;
        return @floatCast(y);
    }

    pub fn processBuffer(*_, samples: []f32) {
        let i: usize = 0;
        while (i < samples.len) {
            samples[i] = _.processSample(samples[i]);
            i += 1;
        }
    }
}

pub fn normalizePeak(samples: []f32, target_peak_db: f64): f64 {
    if (samples.len == 0) { return 1.0; }
    let peak: f64 = 0.0;
    for (s of samples) {
        let a: f64 = @abs(s);
        if (a > peak) { peak = a; }
    }
    if (peak <= EPSILON) { return 1.0; }
    let target = dbToLinear(target_peak_db);
    let gain = target / peak;
    let gain_f32: f32 = @floatCast(gain);
    let i: usize = 0;
    while (i < samples.len) {
        samples[i] = clampF32(samples[i] * gain_f32, -1.0, 1.0);
        i += 1;
    }
    return gain;
}

pub fn normalizeRms(samples: []f32, target_rms_db: f64, max_gain_db: f64): f64 {
    if (samples.len == 0) { return 1.0; }
    let sum_sq: f64 = 0.0;
    for (s of samples) {
        let sf: f64 = s;
        sum_sq += sf * sf;
    }
    let rms = @sqrt(sum_sq / @as(f64, @floatFromInt(samples.len)));
    if (rms <= EPSILON) { return 1.0; }
    let target = dbToLinear(target_rms_db);
    let max_gain = dbToLinear(max_gain_db);
    let gain = @min(target / rms, max_gain);
    let gain_f32: f32 = @floatCast(gain);
    let i: usize = 0;
    while (i < samples.len) {
        samples[i] = clampF32(samples[i] * gain_f32, -1.0, 1.0);
        i += 1;
    }
    return gain;
}

pub struct AgcConfig {
    target_rms_db: f64 = -18.0,
    max_gain_db: f64 = 24.0,
    min_gain_db: f64 = -12.0,
    noise_gate_db: f64 = -55.0,
    attack_ms: f64 = 15.0,
    release_ms: f64 = 150.0,
    limiter_ceiling: f32 = 0.98,
    sample_rate: u32 = 16000,
}

pub struct AutomaticGainControl {
    cfg: AgcConfig = AgcConfig{},
    current_gain: f64 = 1.0,
    envelope: f64 = 0.0,

    pub static fn init(cfg: AgcConfig): AutomaticGainControl {
        return AutomaticGainControl{ cfg: cfg, current_gain: 1.0, envelope: 0.0 };
    }

    pub fn reset(*_) {
        _.current_gain = 1.0;
        _.envelope = 0.0;
    }

    pub fn currentGainDb(): f64 {
        return linearToDb(_.current_gain);
    }

    pub fn processFrame(*_, frame: []f32) {
        if (frame.len == 0) { return; }
        let sum_sq: f64 = 0.0;
        for (s of frame) {
            let sf: f64 = s;
            sum_sq += sf * sf;
        }
        let frame_rms = @sqrt(sum_sq / @as(f64, @floatFromInt(frame.len)));
        let frame_db = linearToDb(frame_rms);

        let frame_ms = (@as(f64, @floatFromInt(frame.len)) * 1000.0) / @as(f64, @floatFromInt(@max(1, _.cfg.sample_rate)));
        let attack_alpha = 1.0 - @exp(-frame_ms / @max(1.0, _.cfg.attack_ms));
        let release_alpha = 1.0 - @exp(-frame_ms / @max(1.0, _.cfg.release_ms));

        if (frame_rms > _.envelope) {
            _.envelope += attack_alpha * (frame_rms - _.envelope);
        } else {
            _.envelope += release_alpha * (frame_rms - _.envelope);
        }

        let desired_gain = _.current_gain;
        if (frame_db >= _.cfg.noise_gate_db && _.envelope > EPSILON) {
            let target_lin = dbToLinear(_.cfg.target_rms_db);
            let min_g = dbToLinear(_.cfg.min_gain_db);
            let max_g = dbToLinear(_.cfg.max_gain_db);
            desired_gain = clampF64(target_lin / _.envelope, min_g, max_g);
        }

        let g_alpha = if (desired_gain < _.current_gain) attack_alpha else release_alpha;
        _.current_gain += g_alpha * (desired_gain - _.current_gain);

        let gain_f32: f32 = @floatCast(_.current_gain);
        let ceil = _.cfg.limiter_ceiling;
        let i: usize = 0;
        while (i < frame.len) {
            let y = frame[i] * gain_f32;
            frame[i] = clampF32(y, -ceil, ceil);
            i += 1;
        }
    }
}

// ============================================================================
// Section 4: Silence Trimmer (Leading & Trailing Silence Removal)
// ============================================================================

pub struct SilenceTrimConfig {
    threshold_db: f64 = -42.0,
    frame_ms: u32 = 10,
    pad_leading_ms: u32 = 40,
    pad_trailing_ms: u32 = 80,
}

pub struct SilenceTrimBounds {
    start_sample: usize = 0,
    end_sample: usize = 0,
    trimmed_leading_samples: usize = 0,
    trimmed_trailing_samples: usize = 0,
    speech_detected: bool = false,
}

pub fn findSpeechBounds(
    samples: []const f32,
    sample_rate: u32,
    cfg: SilenceTrimConfig
): SilenceTrimBounds {
    if (samples.len == 0 || sample_rate == 0) { return SilenceTrimBounds{}; }
    let frame_len = @max(1, (@as(usize, sample_rate) * @as(usize, cfg.frame_ms)) / 1000);
    let thresh_lin = dbToLinear(cfg.threshold_db);
    let first_active: usize? = null;
    let last_active: usize = 0;

    let pos: usize = 0;
    while (pos < samples.len) {
        let end = @min(pos + frame_len, samples.len);
        let sum_sq: f64 = 0.0;
        let k = pos;
        while (k < end) {
            let sf: f64 = samples[k];
            sum_sq += sf * sf;
            k += 1;
        }
        let rms = @sqrt(sum_sq / @as(f64, @floatFromInt(end - pos)));
        if (rms >= thresh_lin) {
            if (first_active == null) { first_active = pos; }
            last_active = end;
        }
        pos = end;
    }

    if (start_raw := first_active) {
        let pad_l = (@as(usize, sample_rate) * @as(usize, cfg.pad_leading_ms)) / 1000;
        let pad_t = (@as(usize, sample_rate) * @as(usize, cfg.pad_trailing_ms)) / 1000;
        let start = if (start_raw > pad_l) start_raw - pad_l else 0;
        let end = @min(samples.len, last_active + pad_t);
        return SilenceTrimBounds{
            start_sample: start,
            end_sample: end,
            trimmed_leading_samples: start,
            trimmed_trailing_samples: samples.len - end,
            speech_detected: true,
        };
    }
    return SilenceTrimBounds{
        start_sample: 0,
        end_sample: 0,
        trimmed_leading_samples: samples.len,
        trimmed_trailing_samples: 0,
        speech_detected: false,
    };
}

pub fn trimSilence(
    allocator: std.mem.Allocator,
    samples: []const f32,
    sample_rate: u32,
    cfg: SilenceTrimConfig
): ![]f32 {
    let bounds = findSpeechBounds(samples, sample_rate, cfg);
    if (!bounds.speech_detected || bounds.end_sample <= bounds.start_sample) {
        return try unsafe { allocator.alloc(f32, 0) };
    }
    return try unsafe { allocator.dupe(f32, samples[bounds.start_sample..bounds.end_sample]) };
}

// ============================================================================
// Section 5: Energy + ZCR Hybrid VAD State Machine
// ============================================================================

pub enum VadState {
    Silence,
    SpeechPending,
    Speech,
    Hangover,

    pub fn toString(): string {
        return switch (_) {
            .Silence => "silence",
            .SpeechPending => "speech-pending",
            .Speech => "speech",
            .Hangover => "hangover",
        };
    }
}

pub enum VadEventKind {
    None,
    SpeechStart,
    SpeechContinue,
    SpeechEnd,
}

pub struct DspVadConfig {
    sample_rate: u32 = 16000,
    frame_ms: u32 = 20,
    energy_threshold_db: f64 = -38.0,
    adaptive_noise_floor: bool = true,
    snr_margin_db: f64 = 9.0,
    noise_floor_init_db: f64 = -55.0,
    noise_alpha: f64 = 0.05,
    zcr_min: f64 = 0.01,
    zcr_max: f64 = 0.45,
    speech_start_frames: u32 = 3,
    hangover_frames: u32 = 12,
}

pub struct VadFrameResult {
    event: VadEventKind = .None,
    state: VadState = .Silence,
    frame_index: u64 = 0,
    timestamp_ms: u64 = 0,
    energy_db: f64 = MIN_DB,
    noise_floor_db: f64 = -55.0,
    zcr: f64 = 0.0,
    raw_speech_flag: bool = false,
}

pub struct SpeechSegment {
    start_frame: u64 = 0,
    end_frame: u64 = 0,
    start_ms: u64 = 0,
    end_ms: u64 = 0,
    peak_energy_db: f64 = MIN_DB,
}

pub struct HybridVad {
    cfg: DspVadConfig = DspVadConfig{},
    state: VadState = .Silence,
    noise_floor_db: f64 = -55.0,
    frame_index: u64 = 0,
    consecutive_speech: u32 = 0,
    hangover_counter: u32 = 0,
    total_speech_frames: u64 = 0,

    pub static fn init(cfg: DspVadConfig): HybridVad {
        return HybridVad{
            cfg: cfg,
            state: .Silence,
            noise_floor_db: cfg.noise_floor_init_db,
        };
    }

    pub fn reset(*_) {
        _.state = .Silence;
        _.noise_floor_db = _.cfg.noise_floor_init_db;
        _.frame_index = 0;
        _.consecutive_speech = 0;
        _.hangover_counter = 0;
        _.total_speech_frames = 0;
    }

    pub fn processFrame(*_, frame: []const f32): VadFrameResult {
        let energy_db = computeFrameEnergyDb(frame);
        let zcr = computeFrameZcr(frame);
        let eff_thresh = if (_.cfg.adaptive_noise_floor)
            @max(_.cfg.energy_threshold_db, _.noise_floor_db + _.cfg.snr_margin_db)
        else
            _.cfg.energy_threshold_db;

        let energy_ok = energy_db >= eff_thresh;
        let zcr_ok = (zcr >= _.cfg.zcr_min && zcr <= _.cfg.zcr_max) || (energy_db >= eff_thresh + 6.0);
        let is_speech = energy_ok && zcr_ok;

        let ev: VadEventKind = .None;
        switch (_.state) {
            .Silence => {
                if (is_speech) {
                    _.consecutive_speech += 1;
                    if (_.consecutive_speech >= _.cfg.speech_start_frames) {
                        _.state = .Speech;
                        _.hangover_counter = 0;
                        ev = .SpeechStart;
                    } else {
                        _.state = .SpeechPending;
                    }
                } else {
                    _.consecutive_speech = 0;
                    _.updateNoiseFloor(energy_db);
                }
            },
            .SpeechPending => {
                if (is_speech) {
                    _.consecutive_speech += 1;
                    if (_.consecutive_speech >= _.cfg.speech_start_frames) {
                        _.state = .Speech;
                        _.hangover_counter = 0;
                        ev = .SpeechStart;
                    }
                } else {
                    _.consecutive_speech = 0;
                    _.state = .Silence;
                    _.updateNoiseFloor(energy_db);
                }
            },
            .Speech => {
                if (is_speech) {
                    _.hangover_counter = 0;
                    ev = .SpeechContinue;
                } else {
                    _.hangover_counter = 1;
                    if (_.hangover_counter >= _.cfg.hangover_frames) {
                        _.state = .Silence;
                        _.consecutive_speech = 0;
                        ev = .SpeechEnd;
                    } else {
                        _.state = .Hangover;
                        ev = .SpeechContinue;
                    }
                }
            },
            .Hangover => {
                if (is_speech) {
                    _.state = .Speech;
                    _.hangover_counter = 0;
                    ev = .SpeechContinue;
                } else {
                    _.hangover_counter += 1;
                    if (_.hangover_counter >= _.cfg.hangover_frames) {
                        _.state = .Silence;
                        _.consecutive_speech = 0;
                        _.hangover_counter = 0;
                        ev = .SpeechEnd;
                    } else {
                        ev = .SpeechContinue;
                    }
                }
            },
        }

        if (_.state == .Speech || _.state == .Hangover) {
            _.total_speech_frames += 1;
        }
        let idx = _.frame_index;
        _.frame_index += 1;
        return VadFrameResult{
            event: ev,
            state: _.state,
            frame_index: idx,
            timestamp_ms: idx * @as(u64, _.cfg.frame_ms),
            energy_db: energy_db,
            noise_floor_db: _.noise_floor_db,
            zcr: zcr,
            raw_speech_flag: is_speech,
        };
    }

    fn updateNoiseFloor(*_, energy_db: f64) {
        if (!_.cfg.adaptive_noise_floor) { return; }
        let clamped = clampF64(energy_db, MIN_DB, -15.0);
        _.noise_floor_db = (1.0 - _.cfg.noise_alpha) * _.noise_floor_db + _.cfg.noise_alpha * clamped;
    }

    pub fn extractSpeechSegments(
        *_,
        allocator: std.mem.Allocator,
        samples: []const f32
    ): ![]SpeechSegment {
        let segs = std.ArrayListUnmanaged(SpeechSegment).empty;
        errdefer segs.deinit(allocator);
        let frame_len = @max(1, (@as(usize, _.cfg.sample_rate) * @as(usize, _.cfg.frame_ms)) / 1000);
        let in_seg = false;
        let cur = SpeechSegment{};

        let pos: usize = 0;
        while (pos + frame_len <= samples.len) {
            let res = _.processFrame(samples[pos..pos + frame_len]);
            if (res.event == .SpeechStart) {
                in_seg = true;
                cur = SpeechSegment{
                    start_frame: res.frame_index,
                    start_ms: res.timestamp_ms,
                    peak_energy_db: res.energy_db,
                };
            } else if (res.event == .SpeechContinue && in_seg) {
                if (res.energy_db > cur.peak_energy_db) { cur.peak_energy_db = res.energy_db; }
            } else if (res.event == .SpeechEnd && in_seg) {
                cur.end_frame = res.frame_index;
                cur.end_ms = res.timestamp_ms;
                try segs.append(allocator, cur);
                in_seg = false;
            }
            pos += frame_len;
        }
        if (in_seg) {
            cur.end_frame = _.frame_index;
            cur.end_ms = _.frame_index * @as(u64, _.cfg.frame_ms);
            try segs.append(allocator, cur);
        }
        return try segs.toOwnedSlice(allocator);
    }
}

pub fn computeFrameEnergyDb(frame: []const f32): f64 {
    if (frame.len == 0) { return MIN_DB; }
    let sum_sq: f64 = 0.0;
    for (s of frame) {
        let sf: f64 = s;
        sum_sq += sf * sf;
    }
    return linearToDb(@sqrt(sum_sq / @as(f64, @floatFromInt(frame.len))));
}

pub fn computeFrameZcr(frame: []const f32): f64 {
    if (frame.len < 2) { return 0.0; }
    let crossings: usize = 0;
    let i: usize = 1;
    while (i < frame.len) {
        if ((frame[i - 1] >= 0.0 && frame[i] < 0.0) || (frame[i - 1] < 0.0 && frame[i] >= 0.0)) {
            crossings += 1;
        }
        i += 1;
    }
    return @as(f64, @floatFromInt(crossings)) / @as(f64, @floatFromInt(frame.len - 1));
}

// ============================================================================
// Section 6: 20ms Audio Frame Chunker (Streaming Ring/Linear Buffer)
// ============================================================================

pub struct AudioFrame {
    frame_index: u64 = 0,
    timestamp_ms: u64 = 0,
    samples: []f32 = [],
    padded: bool = false,
}

pub struct AudioFrameChunker {
    allocator: std.mem.Allocator,
    sample_rate: u32 = 16000,
    frame_ms: u32 = 20,
    frame_samples: usize = 320,
    buffer: std.ArrayListUnmanaged(f32) = std.ArrayListUnmanaged(f32).empty,
    next_frame_index: u64 = 0,

    pub static fn init(allocator: std.mem.Allocator, sample_rate: u32, frame_ms: u32): AudioFrameChunker {
        let f_ms = if (frame_ms == 0) 20 else frame_ms;
        let f_samples = @max(1, (@as(usize, sample_rate) * @as(usize, f_ms)) / 1000);
        return AudioFrameChunker{
            allocator: allocator,
            sample_rate: sample_rate,
            frame_ms: f_ms,
            frame_samples: f_samples,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.buffer.clearRetainingCapacity();
        _.next_frame_index = 0;
    }

    pub fn bufferedSamples(): usize {
        return _.buffer.items.len;
    }

    pub fn pushFloat32(*_, input: []const f32): ![]AudioFrame {
        try _.buffer.appendSlice(_.allocator, input);
        return try _.drainReadyFrames();
    }

    pub fn pushPcm16(*_, pcm: []const i16): ![]AudioFrame {
        let f32_buf = try pcm16ToFloat32(_.allocator, pcm);
        defer { unsafe { _.allocator.free(f32_buf); } }
        return try _.pushFloat32(f32_buf);
    }

    fn drainReadyFrames(*_): ![]AudioFrame {
        let out = std.ArrayListUnmanaged(AudioFrame).empty;
        errdefer {
            for (f of out.items) { unsafe { _.allocator.free(f.samples); } }
            out.deinit(_.allocator);
        }
        let consumed: usize = 0;
        while (_.buffer.items.len - consumed >= _.frame_samples) {
            let slice = try unsafe { _.allocator.dupe(f32, _.buffer.items[consumed..consumed + _.frame_samples]) };
            let idx = _.next_frame_index;
            _.next_frame_index += 1;
            try out.append(_.allocator, AudioFrame{
                frame_index: idx,
                timestamp_ms: idx * @as(u64, _.frame_ms),
                samples: slice,
                padded: false,
            });
            consumed += _.frame_samples;
        }
        if (consumed > 0) {
            let remaining = _.buffer.items.len - consumed;
            if (remaining > 0) {
                std.mem.copyForwards(f32, _.buffer.items[0..remaining], _.buffer.items[consumed.._.buffer.items.len]);
            }
            _.buffer.items.len = remaining;
        }
        return try out.toOwnedSlice(_.allocator);
    }

    pub fn flushPadded(*_): !AudioFrame? {
        if (_.buffer.items.len == 0) { return null; }
        let slice = try unsafe { _.allocator.alloc(f32, _.frame_samples) };
        let n = @min(_.buffer.items.len, _.frame_samples);
        @memcpy(slice[0..n], _.buffer.items[0..n]);
        let i = n;
        while (i < _.frame_samples) {
            slice[i] = 0.0;
            i += 1;
        }
        _.buffer.clearRetainingCapacity();
        let idx = _.next_frame_index;
        _.next_frame_index += 1;
        return AudioFrame{
            frame_index: idx,
            timestamp_ms: idx * @as(u64, _.frame_ms),
            samples: slice,
            padded: true,
        };
    }
}

pub fn freeAudioFrames(allocator: std.mem.Allocator, frames: []AudioFrame) {
    for (f of frames) { unsafe { allocator.free(f.samples); } }
    unsafe { allocator.free(frames); }
}

// ============================================================================
// Section 7: Sine-Wave, Chirp, Dual-Tone & Noise Test-Tone Generators
// ============================================================================

pub fn generateSineWaveFloat32(
    allocator: std.mem.Allocator,
    freq_hz: f64,
    sample_rate: u32,
    duration_ms: u32,
    amplitude: f32
): ![]f32 {
    let n = (@as(usize, sample_rate) * @as(usize, duration_ms)) / 1000;
    let out = try unsafe { allocator.alloc(f32, n) };
    let amp = clampF64(amplitude, 0.0, 1.0);
    let fs: f64 = @floatFromInt(@max(1, sample_rate));
    let i: usize = 0;
    while (i < n) {
        let t = @as(f64, @floatFromInt(i)) / fs;
        out[i] = @floatCast(amp * @sin(TWO_PI * freq_hz * t));
        i += 1;
    }
    return out;
}

pub fn generateSineWavePcm16(
    allocator: std.mem.Allocator,
    freq_hz: f64,
    sample_rate: u32,
    duration_ms: u32,
    amplitude: f32
): ![]i16 {
    let f32_buf = try generateSineWaveFloat32(allocator, freq_hz, sample_rate, duration_ms, amplitude);
    defer { unsafe { allocator.free(f32_buf); } }
    return try float32ToPcm16(allocator, f32_buf);
}

pub fn generateChirpPcm16(
    allocator: std.mem.Allocator,
    start_freq_hz: f64,
    end_freq_hz: f64,
    sample_rate: u32,
    duration_ms: u32,
    amplitude: f32
): ![]i16 {
    let n = (@as(usize, sample_rate) * @as(usize, duration_ms)) / 1000;
    let out = try unsafe { allocator.alloc(i16, n) };
    let amp = clampF64(amplitude, 0.0, 1.0);
    let fs: f64 = @floatFromInt(@max(1, sample_rate));
    let dur_s = @as(f64, @floatFromInt(@max(1, duration_ms))) / 1000.0;
    let k = (end_freq_hz - start_freq_hz) / dur_s;
    let i: usize = 0;
    while (i < n) {
        let t = @as(f64, @floatFromInt(i)) / fs;
        let phase = TWO_PI * (start_freq_hz * t + 0.5 * k * t * t);
        let sample: f32 = @floatCast(amp * @sin(phase));
        out[i] = floatSampleToI16(sample);
        i += 1;
    }
    return out;
}

pub fn generateDualTonePcm16(
    allocator: std.mem.Allocator,
    freq1_hz: f64,
    freq2_hz: f64,
    sample_rate: u32,
    duration_ms: u32,
    amplitude: f32
): ![]i16 {
    let n = (@as(usize, sample_rate) * @as(usize, duration_ms)) / 1000;
    let out = try unsafe { allocator.alloc(i16, n) };
    let amp = clampF64(amplitude, 0.0, 1.0) * 0.5;
    let fs: f64 = @floatFromInt(@max(1, sample_rate));
    let i: usize = 0;
    while (i < n) {
        let t = @as(f64, @floatFromInt(i)) / fs;
        let s: f32 = @floatCast(amp * (@sin(TWO_PI * freq1_hz * t) + @sin(TWO_PI * freq2_hz * t)));
        out[i] = floatSampleToI16(s);
        i += 1;
    }
    return out;
}

pub fn generateWhiteNoiseFloat32(
    allocator: std.mem.Allocator,
    num_samples: usize,
    amplitude: f32,
    seed: u64
): ![]f32 {
    let out = try unsafe { allocator.alloc(f32, num_samples) };
    let state: u64 = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
    let amp = clampF32(amplitude, 0.0, 1.0);
    let i: usize = 0;
    while (i < num_samples) {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        let rnd = state *% 2685821657736338717;
        let unit = @as(f64, @floatFromInt(rnd >> 11)) / @as(f64, @floatFromInt(@as(u64, 1) << 53));
        out[i] = @floatCast((unit * 2.0 - 1.0) * @as(f64, amp));
        i += 1;
    }
    return out;
}

// ============================================================================
// Section 8: Goertzel Spectral Energy Detector & DTMF Tone Decoder
// ============================================================================

pub const DTMF_ROW_FREQS: [4]f64 = [697.0, 770.0, 852.0, 941.0];
pub const DTMF_COL_FREQS: [4]f64 = [1209.0, 1336.0, 1477.0, 1633.0];
pub const DTMF_KEYPAD: [16]u8 = [
    '1', '2', '3', 'A',
    '4', '5', '6', 'B',
    '7', '8', '9', 'C',
    '*', '0', '#', 'D',
];

pub fn goertzelMagnitudeSq(samples: []const f32, sample_rate: u32, target_freq_hz: f64): f64 {
    if (samples.len == 0 || sample_rate == 0) { return 0.0; }
    let n_f: f64 = @floatFromInt(samples.len);
    let fs: f64 = @floatFromInt(sample_rate);
    let k = @round((n_f * target_freq_hz) / fs);
    let omega = (TWO_PI * k) / n_f;
    let coeff = 2.0 * @cos(omega);

    let s_prev: f64 = 0.0;
    let s_prev2: f64 = 0.0;
    for (x of samples) {
        let s = @as(f64, x) + coeff * s_prev - s_prev2;
        s_prev2 = s_prev;
        s_prev = s;
    }
    let power = s_prev2 * s_prev2 + s_prev * s_prev - coeff * s_prev * s_prev2;
    return @max(0.0, power) / (n_f * n_f);
}

pub fn goertzelPowerDb(samples: []const f32, sample_rate: u32, target_freq_hz: f64): f64 {
    let mag_sq = goertzelMagnitudeSq(samples, sample_rate, target_freq_hz);
    if (mag_sq <= EPSILON) { return MIN_DB; }
    return 10.0 * std.math.log10(mag_sq);
}

pub struct DtmfDetection {
    digit: u8? = null,
    row_freq_hz: f64 = 0.0,
    col_freq_hz: f64 = 0.0,
    row_power: f64 = 0.0,
    col_power: f64 = 0.0,
    total_energy: f64 = 0.0,
    snr_ratio: f64 = 0.0,
    valid: bool = false,
}

pub fn detectDtmfTone(samples: []const f32, sample_rate: u32): DtmfDetection {
    if (samples.len < 64 || sample_rate < 4000) { return DtmfDetection{}; }
    let row_powers: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let col_powers: [4]f64 = [0.0, 0.0, 0.0, 0.0];

    let best_row: usize = 0;
    let second_row: f64 = 0.0;
    let r: usize = 0;
    while (r < 4) {
        row_powers[r] = goertzelMagnitudeSq(samples, sample_rate, DTMF_ROW_FREQS[r]);
        if (row_powers[r] > row_powers[best_row]) {
            second_row = row_powers[best_row];
            best_row = r;
        } else if (r != best_row && row_powers[r] > second_row) {
            second_row = row_powers[r];
        }
        r += 1;
    }

    let best_col: usize = 0;
    let second_col: f64 = 0.0;
    let c: usize = 0;
    while (c < 4) {
        col_powers[c] = goertzelMagnitudeSq(samples, sample_rate, DTMF_COL_FREQS[c]);
        if (col_powers[c] > col_powers[best_col]) {
            second_col = col_powers[best_col];
            best_col = c;
        } else if (c != best_col && col_powers[c] > second_col) {
            second_col = col_powers[c];
        }
        c += 1;
    }

    let sum_sq: f64 = 0.0;
    for (s of samples) {
        let sf: f64 = s;
        sum_sq += sf * sf;
    }
    let avg_energy = sum_sq / @as(f64, @floatFromInt(samples.len));
    let rp = row_powers[best_row];
    let cp = col_powers[best_col];
    let tone_power = rp + cp;
    let min_power: f64 = 1.0e-5;

    // Twist check (ITU-T Q.23: row/col ratio within ~8 dB -> factor ~6.3)
    let twist_ok = (rp > 0.0 && cp > 0.0) && (rp <= cp * 6.5) && (cp <= rp * 6.5);
    let dominance_ok = (rp >= second_row * 3.0) && (cp >= second_col * 3.0);
    let harmonic_r = goertzelMagnitudeSq(samples, sample_rate, DTMF_ROW_FREQS[best_row] * 2.0);
    let harmonic_c = goertzelMagnitudeSq(samples, sample_rate, DTMF_COL_FREQS[best_col] * 2.0);
    let harmonic_ok = (harmonic_r < rp * 0.5) && (harmonic_c < cp * 0.5);
    let snr = if (avg_energy > EPSILON) tone_power / avg_energy else 0.0;

    if (rp >= min_power && cp >= min_power && twist_ok && dominance_ok && harmonic_ok && snr >= 0.15) {
        return DtmfDetection{
            digit: DTMF_KEYPAD[best_row * 4 + best_col],
            row_freq_hz: DTMF_ROW_FREQS[best_row],
            col_freq_hz: DTMF_COL_FREQS[best_col],
            row_power: rp,
            col_power: cp,
            total_energy: avg_energy,
            snr_ratio: snr,
            valid: true,
        };
    }

    return DtmfDetection{
        row_freq_hz: DTMF_ROW_FREQS[best_row],
        col_freq_hz: DTMF_COL_FREQS[best_col],
        row_power: rp,
        col_power: cp,
        total_energy: avg_energy,
        snr_ratio: snr,
        valid: false,
    };
}

pub fn decodeDtmfSequence(
    allocator: std.mem.Allocator,
    samples: []const f32,
    sample_rate: u32,
    frame_ms: u32
): !string {
    let out = OwnedBytes.init(allocator);
    let f_ms = if (frame_ms == 0) 40 else frame_ms;
    let frame_len = @max(64, (@as(usize, sample_rate) * @as(usize, f_ms)) / 1000);
    let last_digit: u8? = null;
    let armed = true;

    let pos: usize = 0;
    while (pos + frame_len <= samples.len) {
        let det = detectDtmfTone(samples[pos..pos + frame_len], sample_rate);
        if (det.valid) {
            if (d := det.digit) {
                if (armed || last_digit == null || last_digit.? != d) {
                    try out.appendByte(d);
                    last_digit = d;
                    armed = false;
                }
            }
        } else {
            armed = true;
            last_digit = null;
        }
        pos += frame_len;
    }
    return try out.toOwnedSlice();
}

pub fn generateDtmfTonePcm16(
    allocator: std.mem.Allocator,
    digit: u8,
    sample_rate: u32,
    duration_ms: u32,
    amplitude: f32
): ![]i16 {
    let idx: usize? = null;
    let i: usize = 0;
    while (i < 16) {
        if (DTMF_KEYPAD[i] == digit) {
            idx = i;
            break;
        }
        i += 1;
    }
    if (k := idx) {
        let row = k / 4;
        let col = k % 4;
        return try generateDualTonePcm16(allocator, DTMF_ROW_FREQS[row], DTMF_COL_FREQS[col], sample_rate, duration_ms, amplitude);
    }
    return error.InvalidDtmfDigit;
}

// ============================================================================
// Section 9: End-to-End Voice Pre-Processing Pipeline
// ============================================================================

pub struct VoicePipelineConfig {
    sample_rate: u32 = 16000,
    enable_dc_blocker: bool = true,
    enable_pre_emphasis: bool = true,
    pre_emphasis_coeff: f32 = 0.97,
    enable_highpass: bool = true,
    highpass_hz: f64 = 80.0,
    enable_agc: bool = true,
    agc: AgcConfig = AgcConfig{},
    vad: DspVadConfig = DspVadConfig{},
}

pub struct VoicePipelineResult {
    frames_processed: u64 = 0,
    speech_frames: u64 = 0,
    speech_start_events: u64 = 0,
    speech_end_events: u64 = 0,
    output_rms_db: f64 = MIN_DB,
}

pub struct VoiceDspPipeline {
    cfg: VoicePipelineConfig = VoicePipelineConfig{},
    dc_blocker: DcBlocker = DcBlocker{},
    highpass: BiquadFilter = BiquadFilter{},
    agc: AutomaticGainControl = AutomaticGainControl{},
    vad: HybridVad = HybridVad{},

    pub static fn init(cfg: VoicePipelineConfig): VoiceDspPipeline {
        let agc_cfg = cfg.agc;
        agc_cfg.sample_rate = cfg.sample_rate;
        let vad_cfg = cfg.vad;
        vad_cfg.sample_rate = cfg.sample_rate;
        return VoiceDspPipeline{
            cfg: cfg,
            dc_blocker: DcBlocker.init(0.995),
            highpass: BiquadFilter.design(.HighPass, cfg.sample_rate, cfg.highpass_hz, 0.7071),
            agc: AutomaticGainControl.init(agc_cfg),
            vad: HybridVad.init(vad_cfg),
        };
    }

    pub fn reset(*_) {
        _.dc_blocker.reset();
        _.highpass.reset();
        _.agc.reset();
        _.vad.reset();
    }

    pub fn processFrameInPlace(*_, frame: []f32): VadFrameResult {
        if (_.cfg.enable_dc_blocker) {
            _.dc_blocker.processBuffer(frame);
        }
        if (_.cfg.enable_highpass) {
            _.highpass.processBuffer(frame);
        }
        if (_.cfg.enable_pre_emphasis) {
            applyPreEmphasis(frame, _.cfg.pre_emphasis_coeff);
        }
        if (_.cfg.enable_agc) {
            _.agc.processFrame(frame);
        }
        return _.vad.processFrame(frame);
    }

    pub fn processBufferInPlace(*_, samples: []f32): VoicePipelineResult {
        let res = VoicePipelineResult{};
        let frame_len = @max(1, (@as(usize, _.cfg.sample_rate) * @as(usize, _.cfg.vad.frame_ms)) / 1000);
        let pos: usize = 0;
        while (pos + frame_len <= samples.len) {
            let vr = _.processFrameInPlace(samples[pos..pos + frame_len]);
            res.frames_processed += 1;
            if (vr.state == .Speech || vr.state == .Hangover) { res.speech_frames += 1; }
            if (vr.event == .SpeechStart) { res.speech_start_events += 1; }
            if (vr.event == .SpeechEnd) { res.speech_end_events += 1; }
            pos += frame_len;
        }
        res.output_rms_db = computeFrameEnergyDb(samples);
        return res;
    }
}

// ============================================================================
// Section 10: Windowing Functions, Soft Limiter, Crossfade & WAV PCM16 Codec
// ============================================================================

pub enum WindowKind {
    Rectangular,
    Hann,
    Hamming,
    Blackman,
}

pub fn generateWindow(allocator: std.mem.Allocator, len: usize, kind: WindowKind): ![]f32 {
    let out = try unsafe { allocator.alloc(f32, len) };
    if (len == 0) { return out; }
    if (len == 1) {
        out[0] = 1.0;
        return out;
    }
    let denom: f64 = @floatFromInt(len - 1);
    let i: usize = 0;
    while (i < len) {
        let ratio = @as(f64, @floatFromInt(i)) / denom;
        let w: f64 = switch (kind) {
            .Rectangular => 1.0,
            .Hann => 0.5 * (1.0 - @cos(TWO_PI * ratio)),
            .Hamming => 0.54 - 0.46 * @cos(TWO_PI * ratio),
            .Blackman => 0.42 - 0.5 * @cos(TWO_PI * ratio) + 0.08 * @cos(2.0 * TWO_PI * ratio),
        };
        out[i] = @floatCast(w);
        i += 1;
    }
    return out;
}

pub fn applyWindowInPlace(samples: []f32, kind: WindowKind) {
    if (samples.len <= 1) { return; }
    let denom: f64 = @floatFromInt(samples.len - 1);
    let i: usize = 0;
    while (i < samples.len) {
        let ratio = @as(f64, @floatFromInt(i)) / denom;
        let w: f64 = switch (kind) {
            .Rectangular => 1.0,
            .Hann => 0.5 * (1.0 - @cos(TWO_PI * ratio)),
            .Hamming => 0.54 - 0.46 * @cos(TWO_PI * ratio),
            .Blackman => 0.42 - 0.5 * @cos(TWO_PI * ratio) + 0.08 * @cos(2.0 * TWO_PI * ratio),
        };
        samples[i] = @floatCast(@as(f64, samples[i]) * w);
        i += 1;
    }
}

pub fn softClipTanh(samples: []f32, drive: f32) {
    let d: f64 = @max(0.1, drive);
    let norm = std.math.tanh(d);
    let i: usize = 0;
    while (i < samples.len) {
        let x: f64 = samples[i];
        samples[i] = @floatCast(std.math.tanh(x * d) / norm);
        i += 1;
    }
}

pub fn crossfadeConcat(
    allocator: std.mem.Allocator,
    a: []const f32,
    b: []const f32,
    overlap_samples: usize
): ![]f32 {
    let ov = @min(overlap_samples, @min(a.len, b.len));
    let total = a.len + b.len - ov;
    let out = try unsafe { allocator.alloc(f32, total) };
    if (a.len > ov) {
        @memcpy(out[0..a.len - ov], a[0..a.len - ov]);
    }
    let i: usize = 0;
    while (i < ov) {
        let t = @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(@max(1, ov)));
        let fade_out: f32 = @floatCast(@cos(t * 0.5 * PI));
        let fade_in: f32 = @floatCast(@sin(t * 0.5 * PI));
        let idx = a.len - ov + i;
        out[idx] = clampF32(a[idx] * fade_out + b[i] * fade_in, -1.0, 1.0);
        i += 1;
    }
    if (b.len > ov) {
        @memcpy(out[a.len..total], b[ov..b.len]);
    }
    return out;
}

pub struct WavHeader {
    sample_rate: u32 = 16000,
    channels: u16 = 1,
    bits_per_sample: u16 = 16,
    data_offset: usize = 44,
    data_size: u32 = 0,
}

fn writeU16Le(buf: []u8, offset: usize, val: u16) {
    buf[offset] = @intCast(val & 0xFF);
    buf[offset + 1] = @intCast((val >> 8) & 0xFF);
}

fn writeU32Le(buf: []u8, offset: usize, val: u32) {
    buf[offset] = @intCast(val & 0xFF);
    buf[offset + 1] = @intCast((val >> 8) & 0xFF);
    buf[offset + 2] = @intCast((val >> 16) & 0xFF);
    buf[offset + 3] = @intCast((val >> 24) & 0xFF);
}

fn readU16Le(buf: []const u8, offset: usize): u16 {
    return @as(u16, buf[offset]) | (@as(u16, buf[offset + 1]) << 8);
}

fn readU32Le(buf: []const u8, offset: usize): u32 {
    return @as(u32, buf[offset]) |
        (@as(u32, buf[offset + 1]) << 8) |
        (@as(u32, buf[offset + 2]) << 16) |
        (@as(u32, buf[offset + 3]) << 24);
}

pub fn encodeWavPcm16(
    allocator: std.mem.Allocator,
    pcm: []const i16,
    sample_rate: u32,
    channels: u16
): ![]u8 {
    let ch: u16 = if (channels == 0) 1 else channels;
    let data_bytes: u32 = @intCast(pcm.len * 2);
    let total_len: usize = 44 + @as(usize, data_bytes);
    let out = try unsafe { allocator.alloc(u8, total_len) };

    @memcpy(out[0..4], "RIFF");
    writeU32Le(out, 4, 36 + data_bytes);
    @memcpy(out[8..12], "WAVE");
    @memcpy(out[12..16], "fmt ");
    writeU32Le(out, 16, 16);
    writeU16Le(out, 20, 1);
    writeU16Le(out, 22, ch);
    writeU32Le(out, 24, sample_rate);
    let byte_rate: u32 = sample_rate * @as(u32, ch) * 2;
    writeU32Le(out, 28, byte_rate);
    writeU16Le(out, 32, ch * 2);
    writeU16Le(out, 34, 16);
    @memcpy(out[36..40], "data");
    writeU32Le(out, 40, data_bytes);

    let i: usize = 0;
    while (i < pcm.len) {
        let bits: u16 = @bitCast(pcm[i]);
        writeU16Le(out, 44 + i * 2, bits);
        i += 1;
    }
    return out;
}

pub fn parseDspWavHeader(bytes: []const u8): !WavHeader {
    if (bytes.len < 44) { return error.InvalidWavHeader; }
    if (!std.mem.eql(u8, bytes[0..4], "RIFF") || !std.mem.eql(u8, bytes[8..12], "WAVE")) {
        return error.InvalidWavHeader;
    }
    let channels = readU16Le(bytes, 22);
    let sample_rate = readU32Le(bytes, 24);
    let bits_per_sample = readU16Le(bytes, 34);
    let pos: usize = 12;
    while (pos + 8 <= bytes.len) {
        let chunk_size = readU32Le(bytes, pos + 4);
        if (std.mem.eql(u8, bytes[pos..pos + 4], "data")) {
            return WavHeader{
                sample_rate: sample_rate,
                channels: channels,
                bits_per_sample: bits_per_sample,
                data_offset: pos + 8,
                data_size: chunk_size,
            };
        }
        pos += 8 + @as(usize, chunk_size);
    }
    return error.WavDataChunkNotFound;
}
