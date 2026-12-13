// Type definitions for CP

import { cp_ffmpeg_version, cp_ffmpeg_free, cp_ffmpeg_probe_file, cp_ffmpeg_extract_frame_rgba, cp_ffmpeg_encode_frames_rgba, cp_ffmpeg_decode_audio_f32, cp_ffmpeg_remux_file } from "./_ffmpeg.cp";
export error FfmpegError { ProbeFailed, DecodeFailed, EncodeFailed, RemuxFailed, OutOfMemory }

export class MediaInfo {
    duration_ms: i64,
    bit_rate: i64,
    nb_streams: u32,
    video_width: i32,
    video_height: i32,
    video_codec: []u8,
    audio_sample_rate: i32,
    audio_channels: i32,
    audio_codec: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VideoFrameRgba {
    width: i32,
    height: i32,
    rgba: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AudioPcmF32 {
    sample_rate: i32,
    channels: i32,
    samples: []f32,
    fn frameCount(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn toCString(alloc: std.mem.Allocator, s: &[]u8): ![:0]u8;
export fn cstrLen(buf: &[]u8): usize;
export fn version(): &[]u8;
export fn probeFile(alloc: std.mem.Allocator, path: &[]u8): !MediaInfo;
export fn extractFrameRgba(alloc: std.mem.Allocator, path: &[]u8, target_ms: i64): !VideoFrameRgba;
export fn encodeFramesRgba(alloc: std.mem.Allocator, out_path: &[]u8, width: i32, height: i32, fps: i32, rgba_frames: &[]u8, num_frames: u32): !void;
export fn decodeAudioF32(alloc: std.mem.Allocator, path: &[]u8, target_sample_rate: i32, target_channels: i32): !AudioPcmF32;
export fn remuxFile(alloc: std.mem.Allocator, in_path: &[]u8, out_path: &[]u8): !void;
