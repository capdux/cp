// End-to-end regression test for @cap/symphonia (native Rust Symphonia audio demuxer & decoder)

const std = @import("std");
import {
    version,
    probe,
    decodeF32,
    decodeI16,
    AudioDecoder,
} from "@cap/symphonia";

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

/// Build a valid 16-bit PCM mono WAV buffer with a deterministic ramp/sine waveform.
fn makeTestWav(alloc: std.mem.Allocator, sample_rate: u32, num_samples: usize): ([]u8)! {
    let data_bytes: u32 = @intCast(num_samples * 2);
    let total_len: usize = 44 + @as(usize, data_bytes);
    let buf: []u8 = try alloc.alloc(u8, total_len);

    // RIFF header
    @memcpy(buf[0..4], "RIFF");
    writeU32LE(buf, 4, 36 + data_bytes);
    @memcpy(buf[8..12], "WAVE");

    // fmt chunk
    @memcpy(buf[12..16], "fmt ");
    writeU32LE(buf, 16, 16); // PCM chunk size
    writeU16LE(buf, 20, 1);  // AudioFormat = 1 (PCM)
    writeU16LE(buf, 22, 1);  // NumChannels = 1 (mono)
    writeU32LE(buf, 24, sample_rate);
    writeU32LE(buf, 28, sample_rate * 2); // ByteRate
    writeU16LE(buf, 32, 2);  // BlockAlign
    writeU16LE(buf, 34, 16); // BitsPerSample

    // data chunk
    @memcpy(buf[36..40], "data");
    writeU32LE(buf, 40, data_bytes);

    let i: usize = 0;
    while (i < num_samples) {
        let phase: f64 = (@as(f64, @floatFromInt(i)) * 2.0 * 3.141592653589793 * 440.0) / @as(f64, @floatFromInt(sample_rate));
        let val: i16 = @intFromFloat(@sin(phase) * 16000.0);
        let uval: u16 = @bitCast(val);
        writeU16LE(buf, 44 + i * 2, uval);
        i += 1;
    }
    return buf;
}

/// Build a valid 2-frame MPEG-1 Layer III (MP3) 128kbps 44100Hz stereo silent stream.
/// Frame size = floor(144 * 128000 / 44100) + 0 = 417 bytes per frame.
fn makeTestMp3(alloc: std.mem.Allocator): ([]u8)! {
    let frame_len: usize = 417;
    let buf: []u8 = try alloc.alloc(u8, frame_len * 2);
    @memset(buf, 0);
    // Frame 0 header: 0xFF 0xFB 0x90 0x00 (MPEG-1, Layer III, no CRC, 128kbps, 44100Hz, stereo)
    buf[0] = 0xFF;
    buf[1] = 0xFB;
    buf[2] = 0x90;
    buf[3] = 0x00;
    // Frame 1 header
    buf[frame_len + 0] = 0xFF;
    buf[frame_len + 1] = 0xFB;
    buf[frame_len + 2] = 0x90;
    buf[frame_len + 3] = 0x00;
    return buf;
}

pub fn main(): void! {
    let alloc = std.heap.page_allocator;

    // 1. Version check
    let ver = version();
    std.debug.assert(std.mem.startsWith(u8, ver, "symphonia-"));
    std.debug.print("[PASS] version = {s}\n", .{ver});

    // 2. WAV probe + decodeF32 + decodeI16
    let wav = try makeTestWav(alloc, 44100, 4410);
    defer alloc.free(wav);

    let info = try probe(alloc, wav, "wav");
    defer info.deinit(alloc);
    std.debug.assert(info.sample_rate == 44100);
    std.debug.assert(info.channels == 1);
    std.debug.assert(info.bits_per_sample == 16);
    std.debug.assert(info.total_frames == 4410);
    std.debug.assert(info.duration_ms == 100);
    std.debug.assert(std.mem.eql(u8, info.codec, "pcm"));
    std.debug.print("[PASS] WAV probe: sr={} ch={} frames={} dur={}ms codec={s}\n", .{
        info.sample_rate, info.channels, info.total_frames, info.duration_ms, info.codec,
    });

    let f32_audio = try decodeF32(alloc, wav, "wav");
    defer f32_audio.deinit(alloc);
    std.debug.assert(f32_audio.sample_rate == 44100);
    std.debug.assert(f32_audio.channels == 1);
    std.debug.assert(f32_audio.frameCount() == 4410);
    std.debug.assert(f32_audio.durationMs() == 100);
    // Sample 0 is sin(0) = 0.0; sample 25 (~1/4 cycle of 440Hz @ 44100Hz) should be near +16000/32768 ≈ 0.488
    std.debug.assert(@abs(f32_audio.samples[0]) < 0.001);
    std.debug.assert(f32_audio.samples[25] > 0.45 && f32_audio.samples[25] < 0.52);
    std.debug.print("[PASS] WAV decodeF32: {} samples, s[25]={d:.4}\n", .{ f32_audio.samples.len, f32_audio.samples[25] });

    let i16_audio = try decodeI16(alloc, wav, "wav");
    defer i16_audio.deinit(alloc);
    std.debug.assert(i16_audio.samples.len == 4410);
    std.debug.assert(i16_audio.samples[0] == 0);
    std.debug.assert(i16_audio.samples[25] > 15500 && i16_audio.samples[25] < 16100);
    std.debug.print("[PASS] WAV decodeI16: {} samples, s[25]={}\n", .{ i16_audio.samples.len, i16_audio.samples[25] });

    // 3. Streaming AudioDecoder + seekMs
    let decoder = try AudioDecoder.openBytes(wav, "wav");
    defer decoder.deinit();
    std.debug.assert(decoder.sample_rate == 44100);
    std.debug.assert(decoder.channels == 1);
    let streamed_total: usize = 0;
    while (true) {
        let maybe_chunk = try decoder.nextFrameF32(alloc);
        if (chunk := maybe_chunk) {
            streamed_total += chunk.len;
            alloc.free(chunk);
        } else {
            break;
        }
    }
    std.debug.assert(streamed_total == 4410);
    try decoder.seekMs(50);
    let after_seek: usize = 0;
    while (true) {
        let maybe_chunk = try decoder.nextFrameF32(alloc);
        if (chunk := maybe_chunk) {
            after_seek += chunk.len;
            alloc.free(chunk);
        } else {
            break;
        }
    }
    std.debug.assert(after_seek > 0 && after_seek < 4410);
    std.debug.print("[PASS] Streaming WAV decode={} samples, after seekMs(50)={} samples\n", .{ streamed_total, after_seek });

    // 4. MP3 probe + decodeF32
    let mp3 = try makeTestMp3(alloc);
    defer alloc.free(mp3);
    let mp3_info = try probe(alloc, mp3, "mp3");
    defer mp3_info.deinit(alloc);
    std.debug.assert(mp3_info.sample_rate == 44100);
    std.debug.assert(mp3_info.channels == 2);
    std.debug.assert(std.mem.eql(u8, mp3_info.codec, "mp3"));

    let mp3_pcm = try decodeF32(alloc, mp3, "mp3");
    defer mp3_pcm.deinit(alloc);
    std.debug.assert(mp3_pcm.sample_rate == 44100);
    std.debug.assert(mp3_pcm.channels == 2);
    std.debug.assert(mp3_pcm.frameCount() >= 1152);
    std.debug.print("[PASS] MP3 probe & decodeF32: sr={} ch={} frames={} codec={s}\n", .{
        mp3_pcm.sample_rate, mp3_pcm.channels, mp3_pcm.frameCount(), mp3_info.codec,
    });

    // 5. Invalid buffer error handling
    let bad_probe = probe(alloc, "not-an-audio-file", "mp3") catch null;
    std.debug.assert(bad_probe == null);
    std.debug.print("[PASS] Invalid input cleanly rejected\n", .{});
    std.debug.print("=== ALL @cap/symphonia TESTS PASSED ===\n", .{});
}
