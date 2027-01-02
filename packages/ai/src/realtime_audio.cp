// Realtime Audio Codecs (G.711 u-law / A-law, PCM16 Resampler, WAV Codec, Jitter Buffer,
// Frame Packetizer & Command Tracker)
// (1:1 port of ai@7.1.1 src/realtime/audio-utils.ts, encode-realtime-frame.ts,
// realtime-command-tracker.ts, validate-realtime-setup.ts).

import { ManagedVec } from "cap:col";
import { strEq } from "cap:ascii";
import { RealtimeSessionConfig, RealtimeAudioFormat, RealtimeEventKind } from "./realtime.cp";
import { currentTimeMs } from "./util.cp";
const std = @import("std");

// ============================================================================
// ITU-T G.711 mu-law (PCMU) Codec
// ============================================================================

const ULAW_BIAS: i32 = 0x84;
const ULAW_CLIP: i32 = 32635;

pub fn linearToUlaw(sample: i16): u8 {
    let s: i32 = @intCast(sample);
    let sign: u8 = 0;
    if (s < 0) {
        sign = 0x80;
        s = -s;
    }
    if (s > ULAW_CLIP) s = ULAW_CLIP;
    s += ULAW_BIAS;

    let exponent: u8 = 7;
    let exp_mask: i32 = 0x4000;
    while (exponent > 0 && (s & exp_mask) == 0) {
        exponent -= 1;
        exp_mask >>= 1;
    }
    let shift: u5 = @intCast(exponent + 3);
    let mantissa: u8 = @intCast((s >> shift) & 0x0F);
    let ulaw: u8 = ~(sign | (exponent << 4) | mantissa);
    return ulaw;
}

pub fn ulawToLinear(ulaw_byte: u8): i16 {
    let u: u8 = ~ulaw_byte;
    let sign: i32 = if ((u & 0x80) != 0) -1 else 1;
    let exponent: u5 = @intCast((u >> 4) & 0x07);
    let mantissa: i32 = @intCast(u & 0x0F);
    let mag: i32 = ((mantissa << 3) + ULAW_BIAS) << exponent;
    mag -= ULAW_BIAS;
    let res: i32 = sign * mag;
    if (res > 32767) res = 32767;
    if (res < -32768) res = -32768;
    return @intCast(res);
}

pub fn encodePcm16ToUlaw(allocator: std.mem.Allocator, pcm_le: []const u8): ![]u8 {
    let n = pcm_le.len / 2;
    let out = try unsafe { allocator.alloc(u8, n) };
    let i: usize = 0;
    while (i < n) {
        let lo: u16 = pcm_le[i * 2];
        let hi: u16 = pcm_le[i * 2 + 1];
        let sample: i16 = @bitCast(lo | (hi << 8));
        out[i] = linearToUlaw(sample);
        i += 1;
    }
    return out;
}

pub fn decodeUlawToPcm16(allocator: std.mem.Allocator, ulaw_bytes: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, ulaw_bytes.len * 2) };
    let i: usize = 0;
    while (i < ulaw_bytes.len) {
        let sample = ulawToLinear(ulaw_bytes[i]);
        let raw: u16 = @bitCast(sample);
        out[i * 2] = @truncate(raw & 0xFF);
        out[i * 2 + 1] = @truncate((raw >> 8) & 0xFF);
        i += 1;
    }
    return out;
}

// ============================================================================
// ITU-T G.711 A-law (PCMA) Codec
// ============================================================================

pub fn linearToAlaw(sample: i16): u8 {
    let s: i32 = @intCast(sample);
    let sign: u8 = 0x00;
    if (s < 0) {
        sign = 0x80;
        s = -s - 1;
        if (s < 0) s = 0;
    }
    if (s > 32767) s = 32767;

    let comp: u8 = 0;
    if (s >= 256) {
        let exponent: u8 = 7;
        let exp_mask: i32 = 0x4000;
        while (exponent > 1 && (s & exp_mask) == 0) {
            exponent -= 1;
            exp_mask >>= 1;
        }
        let shift: u5 = @intCast(exponent + 3);
        let mantissa: u8 = @intCast((s >> shift) & 0x0F);
        comp = (exponent << 4) | mantissa;
    } else {
        comp = @intCast(s >> 4);
    }
    return (comp | sign) ^ 0x55;
}

pub fn alawToLinear(alaw_byte: u8): i16 {
    let a: u8 = alaw_byte ^ 0x55;
    let sign: i32 = if ((a & 0x80) != 0) -1 else 1;
    let exponent: u8 = (a >> 4) & 0x07;
    let mantissa: i32 = @intCast(a & 0x0F);
    let mag: i32 = 0;
    if (exponent == 0) {
        mag = (mantissa << 4) + 8;
    } else {
        let shift: u5 = @intCast(exponent + 3);
        mag = ((mantissa << 4) + 0x108) << (shift - 4);
    }
    let res = sign * mag;
    if (res > 32767) res = 32767;
    if (res < -32768) res = -32768;
    return @intCast(res);
}

pub fn encodePcm16ToAlaw(allocator: std.mem.Allocator, pcm_le: []const u8): ![]u8 {
    let n = pcm_le.len / 2;
    let out = try unsafe { allocator.alloc(u8, n) };
    let i: usize = 0;
    while (i < n) {
        let lo: u16 = pcm_le[i * 2];
        let hi: u16 = pcm_le[i * 2 + 1];
        let sample: i16 = @bitCast(lo | (hi << 8));
        out[i] = linearToAlaw(sample);
        i += 1;
    }
    return out;
}

pub fn decodeAlawToPcm16(allocator: std.mem.Allocator, alaw_bytes: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, alaw_bytes.len * 2) };
    let i: usize = 0;
    while (i < alaw_bytes.len) {
        let sample = alawToLinear(alaw_bytes[i]);
        let raw: u16 = @bitCast(sample);
        out[i * 2] = @truncate(raw & 0xFF);
        out[i * 2 + 1] = @truncate((raw >> 8) & 0xFF);
        i += 1;
    }
    return out;
}

// ============================================================================
// Linear PCM16 Resampler (e.g. 48kHz -> 24kHz, 16kHz -> 24kHz)
// ============================================================================

pub fn resamplePcm16Mono(
    allocator: std.mem.Allocator,
    pcm_le: []const u8,
    src_rate_hz: u32,
    dst_rate_hz: u32
): ![]u8 {
    let src_samples = pcm_le.len / 2;
    if (src_samples == 0 || src_rate_hz == 0 || dst_rate_hz == 0) {
        return try unsafe { allocator.alloc(u8, 0) };
    }
    if (src_rate_hz == dst_rate_hz) {
        return try unsafe { allocator.dupe(u8, pcm_le) };
    }

    let ratio: f64 = @as(f64, @floatFromInt(src_rate_hz)) / @as(f64, @floatFromInt(dst_rate_hz));
    let dst_samples: usize = @intFromFloat(@as(f64, @floatFromInt(src_samples)) / ratio);
    if (dst_samples == 0) return try unsafe { allocator.alloc(u8, 0) };

    let out = try unsafe { allocator.alloc(u8, dst_samples * 2) };
    let i: usize = 0;
    while (i < dst_samples) {
        let src_pos = @as(f64, @floatFromInt(i)) * ratio;
        let idx0: usize = @intFromFloat(src_pos);
        let frac = src_pos - @as(f64, @floatFromInt(idx0));
        let idx1 = if (idx0 + 1 < src_samples) idx0 + 1 else src_samples - 1;

        let s0 = readI16Le(pcm_le, idx0 * 2);
        let s1 = readI16Le(pcm_le, idx1 * 2);
        let interp: f64 = @as(f64, @floatFromInt(s0)) * (1.0 - frac) + @as(f64, @floatFromInt(s1)) * frac;
        let clamped = if (interp > 32767.0) 32767.0 else if (interp < -32768.0) -32768.0 else interp;
        let sample: i16 = @intFromFloat(clamped);
        writeI16Le(out, i * 2, sample);
        i += 1;
    }
    return out;
}

fn readI16Le(bytes: []const u8, offset: usize): i16 {
    let lo: u16 = bytes[offset];
    let hi: u16 = bytes[offset + 1];
    return @bitCast(lo | (hi << 8));
}

fn writeI16Le(bytes: []u8, offset: usize, val: i16) {
    let raw: u16 = @bitCast(val);
    bytes[offset] = @truncate(raw & 0xFF);
    bytes[offset + 1] = @truncate((raw >> 8) & 0xFF);
}

// ============================================================================
// WAV (RIFF PCM16) Encoder & Header Parser
// ============================================================================

pub struct WavInfo {
    sample_rate: u32 = 24000,
    channels: u16 = 1,
    bits_per_sample: u16 = 16,
    data_offset: usize = 44,
    data_size: u32 = 0,

    pub fn durationSeconds(): f64 {
        let byte_rate = @as(u64, _.sample_rate) * @as(u64, _.channels) * (@as(u64, _.bits_per_sample) / 8);
        if (byte_rate == 0) return 0.0;
        return @as(f64, @floatFromInt(_.data_size)) / @as(f64, @floatFromInt(byte_rate));
    }
}

pub fn encodePcm16ToWav(
    allocator: std.mem.Allocator,
    pcm_le: []const u8,
    sample_rate: u32,
    channels: u16
): ![]u8 {
    let data_size: u32 = @intCast(pcm_le.len);
    let file_size: u32 = 36 + data_size;
    let bits: u16 = 16;
    let block_align: u16 = channels * (bits / 8);
    let byte_rate: u32 = sample_rate * @as(u32, block_align);

    let out = try unsafe { allocator.alloc(u8, 44 + pcm_le.len) };
    @memcpy(out[0..4], "RIFF");
    std.mem.writeInt(u32, out[4..8], file_size, .little);
    @memcpy(out[8..12], "WAVE");
    @memcpy(out[12..16], "fmt ");
    std.mem.writeInt(u32, out[16..20], 16, .little); // PCM chunk size
    std.mem.writeInt(u16, out[20..22], 1, .little);  // PCM format
    std.mem.writeInt(u16, out[22..24], channels, .little);
    std.mem.writeInt(u32, out[24..28], sample_rate, .little);
    std.mem.writeInt(u32, out[28..32], byte_rate, .little);
    std.mem.writeInt(u16, out[32..34], block_align, .little);
    std.mem.writeInt(u16, out[34..36], bits, .little);
    @memcpy(out[36..40], "data");
    std.mem.writeInt(u32, out[40..44], data_size, .little);
    if (pcm_le.len > 0) {
        @memcpy(out[44..], pcm_le);
    }
    return out;
}

pub fn parseWavHeader(wav_bytes: []const u8): !WavInfo {
    if (wav_bytes.len < 44) return error.InvalidWavHeader;
    if (!strEq(wav_bytes[0..4], "RIFF") || !strEq(wav_bytes[8..12], "WAVE")) {
        return error.InvalidWavMagic;
    }
    let channels = std.mem.readInt(u16, wav_bytes[22..24], .little);
    let sample_rate = std.mem.readInt(u32, wav_bytes[24..28], .little);
    let bits = std.mem.readInt(u16, wav_bytes[34..36], .little);
    let data_size = std.mem.readInt(u32, wav_bytes[40..44], .little);
    return WavInfo{
        sample_rate: sample_rate,
        channels: channels,
        bits_per_sample: bits,
        data_offset: 44,
        data_size: data_size,
    };
}

// ============================================================================
// Realtime Command Tracker & Setup Validator
// ============================================================================

pub struct TrackedRealtimeCommand {
    event_id: string,
    kind: RealtimeEventKind,
    sent_at_ms: i64,
    acknowledged: bool = false,
    ack_at_ms: i64 = 0,
}

pub struct RealtimeCommandTracker {
    commands: ManagedVec<TrackedRealtimeCommand> = ManagedVec<TrackedRealtimeCommand>.init(std.heap.page_allocator),

    pub static fn init(): RealtimeCommandTracker {
        return RealtimeCommandTracker{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.commands.deinit();
    }

    pub fn track(*_, allocator: std.mem.Allocator, event_id: string, kind: RealtimeEventKind)! {
        if (_.commands.buf.len == 0) _.commands.alloc = allocator;
        try _.commands.push(TrackedRealtimeCommand{
            event_id: event_id,
            kind: kind,
            sent_at_ms: currentTimeMs(),
        });
    }

    pub fn acknowledge(*_, event_id: string): bool {
        let i: usize = 0;
        while (i < _.commands.items.len) {
            if (strEq(_.commands.items[i].event_id, event_id)) {
                _.commands.items[i].acknowledged = true;
                _.commands.items[i].ack_at_ms = currentTimeMs();
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn pendingCount(): usize {
        let c: usize = 0;
        for (cmd of _.commands.items) {
            if (!cmd.acknowledged) c += 1;
        }
        return c;
    }
}

pub struct RealtimeSetupValidation {
    valid: bool = true,
    error_message: string = "",
}

pub fn validateRealtimeSetup(cfg: RealtimeSessionConfig): RealtimeSetupValidation {
    if (cfg.model.len == 0) {
        return RealtimeSetupValidation{ valid: false, error_message: "Realtime model id must not be empty" };
    }
    if (!cfg.enable_audio && !cfg.enable_text) {
        return RealtimeSetupValidation{ valid: false, error_message: "At least one modality (audio or text) must be enabled" };
    }
    if (cfg.turn_detection.threshold < 0.0 || cfg.turn_detection.threshold > 1.0) {
        return RealtimeSetupValidation{ valid: false, error_message: "VAD threshold must be in [0.0, 1.0]" };
    }
    if (cfg.temperature < 0.0 || cfg.temperature > 2.0) {
        return RealtimeSetupValidation{ valid: false, error_message: "Temperature must be in [0.0, 2.0]" };
    }
    return RealtimeSetupValidation{ valid: true };
}
