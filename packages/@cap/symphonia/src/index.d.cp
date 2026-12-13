// Type definitions for CP

import { cp_symphonia_version, cp_symphonia_probe, cp_symphonia_decode_f32, cp_symphonia_decode_i16, cp_symphonia_decoder_open, cp_symphonia_decoder_open_file, cp_symphonia_decoder_next_f32, cp_symphonia_decoder_seek_ms, cp_symphonia_decoder_close, cp_symphonia_free_u8, cp_symphonia_free_f32, cp_symphonia_free_i16 } from "./_symphonia.cp";
export error SymphoniaError { ProbeFailed, DecodeFailed, OpenFailed, SeekFailed, InvalidHandle, OutOfMemory }

export class AudioInfo {
    sample_rate: u32,
    channels: u32,
    bits_per_sample: u32,
    total_frames: u64,
    duration_ms: u64,
    codec: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DecodedAudioF32 {
    samples: []f32,
    sample_rate: u32,
    channels: u32,
    fn frameCount(): usize;
    fn durationMs(): u64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DecodedAudioI16 {
    samples: []i16,
    sample_rate: u32,
    channels: u32,
    fn frameCount(): usize;
    fn durationMs(): u64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn version(): &[]u8;
export fn probe(alloc: std.mem.Allocator, data: &[]u8, hint_ext: &[]u8): !AudioInfo;
export fn decodeF32(alloc: std.mem.Allocator, data: &[]u8, hint_ext: &[]u8): !DecodedAudioF32;
export fn decodeI16(alloc: std.mem.Allocator, data: &[]u8, hint_ext: &[]u8): !DecodedAudioI16;
export class AudioDecoder {
    handle: usize,
    sample_rate: u32,
    channels: u32,
    total_frames: u64,
    fn openBytes(data: &[]u8, hint_ext: &[]u8): !AudioDecoder;
    fn openFile(path: &[]u8): !AudioDecoder;
    fn nextFrameF32(alloc: std.mem.Allocator): !([]f32)?;
    fn seekMs(target_ms: u64): !void;
    fn deinit(_: auto);
}

