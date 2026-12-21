// Source: crates.io/symphonia@0.5.4 (https://github.com/pdeljanov/Symphonia, MPL-2.0) | Class B Native Rust cdylib
// @cap/symphonia — Lightweight safe RAII CP wrapper over native Rust Symphonia audio demuxer & decoder

const std = @import("std");
import {
    cp_symphonia_version,
    cp_symphonia_probe,
    cp_symphonia_decode_f32,
    cp_symphonia_decode_i16,
    cp_symphonia_decoder_open,
    cp_symphonia_decoder_open_file,
    cp_symphonia_decoder_next_f32,
    cp_symphonia_decoder_seek_ms,
    cp_symphonia_decoder_close,
    cp_symphonia_free_u8,
    cp_symphonia_free_f32,
    cp_symphonia_free_i16,
} from "./_symphonia.cp";

pub err SymphoniaError {
    ProbeFailed,
    DecodeFailed,
    OpenFailed,
    SeekFailed,
    InvalidHandle,
    OutOfMemory,
}

/// Probed audio stream metadata.
pub struct AudioInfo {
    sample_rate: u32,
    channels: u32,
    bits_per_sample: u32,
    total_frames: u64,
    duration_ms: u64,
    codec: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.codec.len > 0) {
            unsafe { alloc.free(_.codec); }
            _.codec = "";
        }
    }
}

/// Interleaved f32 PCM samples (normalized to [-1.0, 1.0]).
pub struct DecodedAudioF32 {
    samples: []f32,
    sample_rate: u32,
    channels: u32,

    pub fn frameCount(): usize {
        if (_.channels == 0) {
            return 0;
        }
        return _.samples.len / @as(usize, _.channels);
    }

    pub fn durationMs(): u64 {
        if (_.sample_rate == 0 || _.channels == 0) {
            return 0;
        }
        let frames: u64 = @as(u64, _.frameCount());
        return (frames * 1000) / @as(u64, _.sample_rate);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.samples.len > 0) {
            unsafe { alloc.free(_.samples); }
        }
    }
}

/// Interleaved signed 16-bit PCM samples.
pub struct DecodedAudioI16 {
    samples: []i16,
    sample_rate: u32,
    channels: u32,

    pub fn frameCount(): usize {
        if (_.channels == 0) {
            return 0;
        }
        return _.samples.len / @as(usize, _.channels);
    }

    pub fn durationMs(): u64 {
        if (_.sample_rate == 0 || _.channels == 0) {
            return 0;
        }
        let frames: u64 = @as(u64, _.frameCount());
        return (frames * 1000) / @as(u64, _.sample_rate);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.samples.len > 0) {
            unsafe { alloc.free(_.samples); }
        }
    }
}

/// Returns the underlying Symphonia crate version string (e.g. "symphonia-0.5.4").
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_symphonia_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "symphonia";
}

/// Probe audio container & codec metadata without decoding all frames.
/// `hint_ext` may be empty `""` or a format hint like `"mp3"`, `"wav"`, `"flac"`, `"ogg"`, `"m4a"`.
pub fn probe(alloc: std.mem.Allocator, data: []const u8, hint_ext: []const u8): AudioInfo! {
    let sr: u32 = 0;
    let ch: u32 = 0;
    let bps: u32 = 0;
    let n_frames: u64 = 0;
    let dur_ms: u64 = 0;
    let codec_ptr: ([*]u8)? = null;
    let codec_len: usize = 0;
    let err_ptr: ([*]u8)? = null;
    let err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_symphonia_probe(
            data.ptr,
            data.len,
            hint_ext.ptr,
            hint_ext.len,
            &sr,
            &ch,
            &bps,
            &n_frames,
            &dur_ms,
            &codec_ptr,
            &codec_len,
            &err_ptr,
            &err_len,
        );
    }
    defer {
        unsafe {
            cp_symphonia_free_u8(codec_ptr, codec_len);
            cp_symphonia_free_u8(err_ptr, err_len);
        }
    }

    if (rc != 0) {
        if (ep := err_ptr) {
            std.debug.print("[symphonia probe error] {s}\n", .{ep[0..err_len]});
        }
        return SymphoniaError.ProbeFailed;
    }

    let codec_copy: []u8 = if (cp := codec_ptr)
        unsafe { alloc.dupe(u8, cp[0..codec_len]) } catch return SymphoniaError.OutOfMemory
    else
        unsafe { alloc.dupe(u8, "unknown") } catch return SymphoniaError.OutOfMemory;

    return AudioInfo {
        sample_rate: sr,
        channels: ch,
        bits_per_sample: bps,
        total_frames: n_frames,
        duration_ms: dur_ms,
        codec: codec_copy,
    };
}

/// Decode an entire audio buffer into interleaved f32 PCM samples.
pub fn decodeF32(alloc: std.mem.Allocator, data: []const u8, hint_ext: []const u8): DecodedAudioF32! {
    let out_ptr: ([*]f32)? = null;
    let out_len: usize = 0;
    let sr: u32 = 0;
    let ch: u32 = 0;
    let err_ptr: ([*]u8)? = null;
    let err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_symphonia_decode_f32(
            data.ptr,
            data.len,
            hint_ext.ptr,
            hint_ext.len,
            &out_ptr,
            &out_len,
            &sr,
            &ch,
            &err_ptr,
            &err_len,
        );
    }
    defer {
        unsafe {
            cp_symphonia_free_f32(out_ptr, out_len);
            cp_symphonia_free_u8(err_ptr, err_len);
        }
    }

    if (rc != 0) {
        if (ep := err_ptr) {
            std.debug.print("[symphonia decodeF32 error] {s}\n", .{ep[0..err_len]});
        }
        return SymphoniaError.DecodeFailed;
    }

    let buf: []f32 = if (sp := out_ptr)
        unsafe { alloc.dupe(f32, sp[0..out_len]) } catch return SymphoniaError.OutOfMemory
    else
        unsafe { alloc.alloc(f32, 0) } catch return SymphoniaError.OutOfMemory;

    return DecodedAudioF32 {
        samples: buf,
        sample_rate: sr,
        channels: ch,
    };
}

/// Decode an entire audio buffer into interleaved i16 PCM samples.
pub fn decodeI16(alloc: std.mem.Allocator, data: []const u8, hint_ext: []const u8): DecodedAudioI16! {
    let out_ptr: ([*]i16)? = null;
    let out_len: usize = 0;
    let sr: u32 = 0;
    let ch: u32 = 0;
    let err_ptr: ([*]u8)? = null;
    let err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_symphonia_decode_i16(
            data.ptr,
            data.len,
            hint_ext.ptr,
            hint_ext.len,
            &out_ptr,
            &out_len,
            &sr,
            &ch,
            &err_ptr,
            &err_len,
        );
    }
    defer {
        unsafe {
            cp_symphonia_free_i16(out_ptr, out_len);
            cp_symphonia_free_u8(err_ptr, err_len);
        }
    }

    if (rc != 0) {
        if (ep := err_ptr) {
            std.debug.print("[symphonia decodeI16 error] {s}\n", .{ep[0..err_len]});
        }
        return SymphoniaError.DecodeFailed;
    }

    let buf: []i16 = if (sp := out_ptr)
        unsafe { alloc.dupe(i16, sp[0..out_len]) } catch return SymphoniaError.OutOfMemory
    else
        unsafe { alloc.alloc(i16, 0) } catch return SymphoniaError.OutOfMemory;

    return DecodedAudioI16 {
        samples: buf,
        sample_rate: sr,
        channels: ch,
    };
}

/// Streaming RAII audio decoder (packet-by-packet f32 decoding + millisecond seeking).
pub struct AudioDecoder {
    handle: usize,
    sample_rate: u32,
    channels: u32,
    total_frames: u64,

    pub static fn openBytes(data: []const u8, hint_ext: []const u8): AudioDecoder! {
        let sr: u32 = 0;
        let ch: u32 = 0;
        let n_frames: u64 = 0;
        let err_ptr: ([*]u8)? = null;
        let err_len: usize = 0;

        let h: usize = 0;
        unsafe {
            h = cp_symphonia_decoder_open(
                data.ptr,
                data.len,
                hint_ext.ptr,
                hint_ext.len,
                &sr,
                &ch,
                &n_frames,
                &err_ptr,
                &err_len,
            );
        }
        defer {
            unsafe { cp_symphonia_free_u8(err_ptr, err_len); }
        }

        if (h == 0) {
            if (ep := err_ptr) {
                std.debug.print("[symphonia openBytes error] {s}\n", .{ep[0..err_len]});
            }
            return SymphoniaError.OpenFailed;
        }

        return AudioDecoder {
            handle: h,
            sample_rate: sr,
            channels: ch,
            total_frames: n_frames,
        };
    }

    pub static fn openFile(path: []const u8): AudioDecoder! {
        let sr: u32 = 0;
        let ch: u32 = 0;
        let n_frames: u64 = 0;
        let err_ptr: ([*]u8)? = null;
        let err_len: usize = 0;

        let h: usize = 0;
        unsafe {
            h = cp_symphonia_decoder_open_file(
                path.ptr,
                path.len,
                &sr,
                &ch,
                &n_frames,
                &err_ptr,
                &err_len,
            );
        }
        defer {
            unsafe { cp_symphonia_free_u8(err_ptr, err_len); }
        }

        if (h == 0) {
            if (ep := err_ptr) {
                std.debug.print("[symphonia openFile error] {s}\n", .{ep[0..err_len]});
            }
            return SymphoniaError.OpenFailed;
        }

        return AudioDecoder {
            handle: h,
            sample_rate: sr,
            channels: ch,
            total_frames: n_frames,
        };
    }

    /// Decode the next packet into interleaved f32 PCM samples.
    /// Returns `null` when EOF is reached. Caller owns returned slice (`alloc.free`).
    pub fn nextFrameF32(alloc: std.mem.Allocator): ([]f32)?! {
        if (_.handle == 0) {
            return SymphoniaError.InvalidHandle;
        }
        let out_ptr: ([*]f32)? = null;
        let out_len: usize = 0;
        let eof: u8 = 0;
        let err_ptr: ([*]u8)? = null;
        let err_len: usize = 0;

        let rc: i32 = 0;
        unsafe {
            rc = cp_symphonia_decoder_next_f32(
                _.handle,
                &out_ptr,
                &out_len,
                &eof,
                &err_ptr,
                &err_len,
            );
        }
        defer {
            unsafe {
                cp_symphonia_free_f32(out_ptr, out_len);
                cp_symphonia_free_u8(err_ptr, err_len);
            }
        }

        if (rc != 0) {
            if (ep := err_ptr) {
                std.debug.print("[symphonia nextFrameF32 error] {s}\n", .{ep[0..err_len]});
            }
            return SymphoniaError.DecodeFailed;
        }
        if (eof != 0) {
            return null;
        }
        if (sp := out_ptr) {
            return unsafe { alloc.dupe(f32, sp[0..out_len]) } catch return SymphoniaError.OutOfMemory;
        }
        return unsafe { alloc.alloc(f32, 0) } catch return SymphoniaError.OutOfMemory;
    }

    /// Seek to the given timestamp in milliseconds.
    pub fn seekMs(target_ms: u64): void! {
        if (_.handle == 0) {
            return SymphoniaError.InvalidHandle;
        }
        let err_ptr: ([*]u8)? = null;
        let err_len: usize = 0;
        let rc: i32 = 0;
        unsafe {
            rc = cp_symphonia_decoder_seek_ms(_.handle, target_ms, &err_ptr, &err_len);
        }
        defer {
            unsafe { cp_symphonia_free_u8(err_ptr, err_len); }
        }
        if (rc != 0) {
            if (ep := err_ptr) {
                std.debug.print("[symphonia seekMs error] {s}\n", .{ep[0..err_len]});
            }
            return SymphoniaError.SeekFailed;
        }
    }

    pub fn deinit(*_) {
        if (_.handle != 0) {
            unsafe { cp_symphonia_decoder_close(_.handle); }
            _.handle = 0;
        }
    }
}
