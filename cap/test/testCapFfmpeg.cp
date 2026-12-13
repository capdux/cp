// End-to-end regression test for @cap/ffmpeg (LGPL-2.1-or-later FFmpeg 7.1.1 shared libs)
// Self-contained: encodes a 5-frame 64x64 RGBA video -> probes it -> extracts RGBA frame -> remuxes to MKV -> probes MKV -> decodes WAV audio resampled to 16kHz mono.

const std = @import("std");
import {
    version,
    probeFile,
    encodeFramesRgba,
    extractFrameRgba,
    decodeAudioF32,
    remuxFile,
} from "@cap/ffmpeg";

fn writeU16LE(buf: []u8, off: usize, v: u16) {
    buf[off] = @truncate(v & 0xFF);
    buf[off + 1] = @truncate((v >> 8) & 0xFF);
}

fn writeU32LE(buf: []u8, off: usize, v: u32) {
    buf[off] = @truncate(v & 0xFF);
    buf[off + 1] = @truncate((v >> 8) & 0xFF);
    buf[off + 2] = @truncate((v >> 16) & 0xFF);
    buf[off + 3] = @truncate((v >> 24) & 0xFF);
}

fn writeTestWavFile(alloc: std.mem.Allocator, path: []const u8): void! {
    let sr: u32 = 44100;
    let n: usize = 4410; // 100ms
    let data_bytes: u32 = @intCast(n * 2);
    let buf: []u8 = try alloc.alloc(u8, 44 + @as(usize, data_bytes));
    defer alloc.free(buf);

    @memcpy(buf[0..4], "RIFF");
    writeU32LE(buf, 4, 36 + data_bytes);
    @memcpy(buf[8..12], "WAVE");
    @memcpy(buf[12..16], "fmt ");
    writeU32LE(buf, 16, 16);
    writeU16LE(buf, 20, 1);
    writeU16LE(buf, 22, 1);
    writeU32LE(buf, 24, sr);
    writeU32LE(buf, 28, sr * 2);
    writeU16LE(buf, 32, 2);
    writeU16LE(buf, 34, 16);
    @memcpy(buf[36..40], "data");
    writeU32LE(buf, 40, data_bytes);

    let i: usize = 0;
    while (i < n) {
        let phase: f64 = (@as(f64, @floatFromInt(i)) * 2.0 * 3.141592653589793 * 440.0) / @as(f64, @floatFromInt(sr));
        let val: i16 = @intFromFloat(@sin(phase) * 16000.0);
        writeU16LE(buf, 44 + i * 2, @bitCast(val));
        i += 1;
    }

    let cpath = try alloc.allocSentinel(u8, path.len, 0);
    defer alloc.free(cpath);
    @memcpy(cpath[0..path.len], path);
    let f = std.c.fopen(cpath.ptr, "wb");
    std.debug.assert(f != null);
    * = std.c.fwrite(buf.ptr, 1, buf.len, f.?);
    * = std.c.fclose(f.?);
}

pub fn main(): void! {
    let alloc = std.heap.page_allocator;

    // 1. Version check
    let ver = version();
    std.debug.assert(ver.len > 0);
    std.debug.print("[PASS] FFmpeg version = {s}\n", .{ver});

    // 2. Encode 5 frames of 64x64 solid red-gradient RGBA into MP4
    let w: i32 = 64;
    let h: i32 = 64;
    let num_frames: u32 = 5;
    let frame_bytes: usize = 64 * 64 * 4;
    let frames = try alloc.alloc(u8, frame_bytes * @as(usize, num_frames));
    defer alloc.free(frames);
    let idx: usize = 0;
    while (idx < frames.len) {
        frames[idx + 0] = 220; // R
        frames[idx + 1] = 40;  // G
        frames[idx + 2] = 60;  // B
        frames[idx + 3] = 255; // A
        idx += 4;
    }

    let mp4_path = "/tmp/cp_test_ffmpeg.mp4";
    let mkv_path = "/tmp/cp_test_ffmpeg.mkv";
    let wav_path = "/tmp/cp_test_ffmpeg.wav";

    try encodeFramesRgba(alloc, mp4_path, w, h, 25, frames, num_frames);
    std.debug.print("[PASS] Encoded 5x 64x64 RGBA frames -> {s}\n", .{mp4_path});

    // 3. Probe encoded MP4
    let info = try probeFile(alloc, mp4_path);
    defer info.deinit(alloc);
    std.debug.assert(info.nb_streams >= 1);
    std.debug.assert(info.video_width == 64);
    std.debug.assert(info.video_height == 64);
    std.debug.assert(info.video_codec.len > 0);
    std.debug.print("[PASS] Probed MP4: {}x{} codec={s} streams={} dur={}ms\n", .{
        info.video_width, info.video_height, info.video_codec, info.nb_streams, info.duration_ms,
    });

    // 4. Extract RGBA frame from MP4 & verify red-dominant pixel
    let frame = try extractFrameRgba(alloc, mp4_path, 0);
    defer frame.deinit(alloc);
    std.debug.assert(frame.width == 64);
    std.debug.assert(frame.height == 64);
    std.debug.assert(frame.rgba.len == frame_bytes);
    let center: usize = (32 * 64 + 32) * 4;
    std.debug.assert(frame.rgba[center + 0] > 160); // R dominant
    std.debug.assert(frame.rgba[center + 1] < 100); // G low
    std.debug.print("[PASS] Extracted RGBA frame: {}x{} center_rgb=({},{},{})\n", .{
        frame.width, frame.height, frame.rgba[center + 0], frame.rgba[center + 1], frame.rgba[center + 2],
    });

    // 5. Lossless remux MP4 -> MKV & probe MKV
    try remuxFile(alloc, mp4_path, mkv_path);
    let mkv_info = try probeFile(alloc, mkv_path);
    defer mkv_info.deinit(alloc);
    std.debug.assert(mkv_info.video_width == 64);
    std.debug.assert(mkv_info.video_height == 64);
    std.debug.print("[PASS] Remuxed MP4 -> MKV: {}x{} codec={s}\n", .{
        mkv_info.video_width, mkv_info.video_height, mkv_info.video_codec,
    });

    // 6. Audio decode + resample (44100Hz mono WAV -> 16000Hz mono f32 PCM via libswresample)
    try writeTestWavFile(alloc, wav_path);
    let pcm = try decodeAudioF32(alloc, wav_path, 16000, 1);
    defer pcm.deinit(alloc);
    std.debug.assert(pcm.sample_rate == 16000);
    std.debug.assert(pcm.channels == 1);
    std.debug.assert(pcm.frameCount() >= 1500 && pcm.frameCount() <= 1700);
    std.debug.print("[PASS] Audio decode+resample 44.1kHz -> 16kHz: {} frames\n", .{pcm.frameCount()});

    std.debug.print("=== ALL @cap/ffmpeg TESTS PASSED ===\n", .{});
}
