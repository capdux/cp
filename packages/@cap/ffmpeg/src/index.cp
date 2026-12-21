// Source: FFmpeg 7.1.1 (https://github.com/FFmpeg/FFmpeg, LGPL-2.1-or-later)
// @cap/ffmpeg — Safe RAII CP wrapper over slimmed LGPL FFmpeg shared libraries

const std = @import("std");
import {
    cp_ffmpeg_version,
    cp_ffmpeg_free,
    cp_ffmpeg_probe_file,
    cp_ffmpeg_extract_frame_rgba,
    cp_ffmpeg_encode_frames_rgba,
    cp_ffmpeg_decode_audio_f32,
    cp_ffmpeg_remux_file,
} from "./_ffmpeg.cp";

pub err FfmpegError {
    ProbeFailed,
    DecodeFailed,
    EncodeFailed,
    RemuxFailed,
    OutOfMemory,
}

pub struct MediaInfo {
    duration_ms: i64,
    bit_rate: i64,
    nb_streams: u32,
    video_width: i32,
    video_height: i32,
    video_codec: []u8,
    audio_sample_rate: i32,
    audio_channels: i32,
    audio_codec: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.video_codec.len > 0) {
            unsafe { alloc.free(_.video_codec); }
            _.video_codec = "";
        }
        if (_.audio_codec.len > 0) {
            unsafe { alloc.free(_.audio_codec); }
            _.audio_codec = "";
        }
    }
}

pub struct VideoFrameRgba {
    width: i32,
    height: i32,
    rgba: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rgba.len > 0) {
            unsafe { alloc.free(_.rgba); }
        }
    }
}

pub struct AudioPcmF32 {
    sample_rate: i32,
    channels: i32,
    samples: []f32,

    pub fn frameCount(): usize {
        if (_.channels <= 0) {
            return 0;
        }
        return _.samples.len / @as(usize, @intCast(_.channels));
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.samples.len > 0) {
            unsafe { alloc.free(_.samples); }
        }
    }
}

fn toCString(alloc: std.mem.Allocator, s: []const u8): ([:0]u8)! {
    let buf = alloc.allocSentinel(u8, s.len, 0) catch return FfmpegError.OutOfMemory;
    @memcpy(buf[0..s.len], s);
    return buf;
}

fn cstrLen(buf: []const u8): usize {
    let i: usize = 0;
    while (i < buf.len && buf[i] != 0) {
        i += 1;
    }
    return i;
}

/// Returns the underlying FFmpeg library version string (e.g. "7.1.1").
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_ffmpeg_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "7.1.1";
}

/// Probe media container metadata (duration, bitrate, video/audio stream info).
pub fn probeFile(alloc: std.mem.Allocator, path: []const u8): MediaInfo! {
    let cpath = toCString(alloc, path)?;
    defer { unsafe { alloc.free(cpath); } }

    let dur_ms: i64 = 0;
    let bitrate: i64 = 0;
    let nb_streams: u32 = 0;
    let vw: i32 = 0;
    let vh: i32 = 0;
    let asr: i32 = 0;
    let ach: i32 = 0;
    let vcodec_buf: [64]u8 = std.mem.zeroes([64]u8);
    let acodec_buf: [64]u8 = std.mem.zeroes([64]u8);
    let err_buf: [256]u8 = std.mem.zeroes([256]u8);

    let rc: i32 = 0;
    unsafe {
        rc = cp_ffmpeg_probe_file(
            cpath.ptr,
            &dur_ms,
            &bitrate,
            &nb_streams,
            &vw,
            &vh,
            &vcodec_buf,
            vcodec_buf.len,
            &asr,
            &ach,
            &acodec_buf,
            acodec_buf.len,
            &err_buf,
            err_buf.len,
        );
    }
    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[ffmpeg probeFile error] {s}\n", .{err_buf[0..elen]});
        return FfmpegError.ProbeFailed;
    }

    let vlen = cstrLen(&vcodec_buf);
    let alen = cstrLen(&acodec_buf);
    let vc = unsafe { alloc.dupe(u8, vcodec_buf[0..vlen]) } catch return FfmpegError.OutOfMemory;
    let ac = unsafe { alloc.dupe(u8, acodec_buf[0..alen]) } catch {
        unsafe { alloc.free(vc); }
        return FfmpegError.OutOfMemory;
    };

    return MediaInfo {
        duration_ms: dur_ms,
        bit_rate: bitrate,
        nb_streams: nb_streams,
        video_width: vw,
        video_height: vh,
        video_codec: vc,
        audio_sample_rate: asr,
        audio_channels: ach,
        audio_codec: ac,
    };
}

/// Extract a single video frame at `target_ms` as an RGBA pixel buffer.
pub fn extractFrameRgba(alloc: std.mem.Allocator, path: []const u8, target_ms: i64): VideoFrameRgba! {
    let cpath = toCString(alloc, path)?;
    defer { unsafe { alloc.free(cpath); } }

    let w: i32 = 0;
    let h: i32 = 0;
    let ptr: ([*]u8)? = null;
    let len: usize = 0;
    let err_buf: [256]u8 = std.mem.zeroes([256]u8);

    let rc: i32 = 0;
    unsafe {
        rc = cp_ffmpeg_extract_frame_rgba(
            cpath.ptr,
            target_ms,
            &w,
            &h,
            &ptr,
            &len,
            &err_buf,
            err_buf.len,
        );
    }
    defer {
        if (p := ptr) {
            unsafe { cp_ffmpeg_free(@intFromPtr(p)); }
        }
    }

    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[ffmpeg extractFrameRgba error] {s}\n", .{err_buf[0..elen]});
        return FfmpegError.DecodeFailed;
    }

    let copy: []u8 = if (p := ptr)
        unsafe { alloc.dupe(u8, p[0..len]) } catch return FfmpegError.OutOfMemory
    else
        unsafe { alloc.alloc(u8, 0) } catch return FfmpegError.OutOfMemory;

    return VideoFrameRgba {
        width: w,
        height: h,
        rgba: copy,
    };
}

/// Encode contiguous RGBA frames into a video file (e.g. `.mp4` / `.avi`) using LGPL MPEG-4 / MJPEG.
pub fn encodeFramesRgba(
    alloc: std.mem.Allocator,
    out_path: []const u8,
    width: i32,
    height: i32,
    fps: i32,
    rgba_frames: []const u8,
    num_frames: u32,
): void! {
    let cpath = toCString(alloc, out_path)?;
    defer { unsafe { alloc.free(cpath); } }

    let err_buf: [256]u8 = std.mem.zeroes([256]u8);
    let rc: i32 = 0;
    unsafe {
        rc = cp_ffmpeg_encode_frames_rgba(
            cpath.ptr,
            width,
            height,
            fps,
            rgba_frames.ptr,
            num_frames,
            &err_buf,
            err_buf.len,
        );
    }
    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[ffmpeg encodeFramesRgba error] {s}\n", .{err_buf[0..elen]});
        return FfmpegError.EncodeFailed;
    }
}

/// Decode and optionally resample audio stream to interleaved f32 PCM.
/// Pass `0` for `target_sample_rate` or `target_channels` to keep the source stream's native rate/channels.
pub fn decodeAudioF32(
    alloc: std.mem.Allocator,
    path: []const u8,
    target_sample_rate: i32,
    target_channels: i32,
): AudioPcmF32! {
    let cpath = toCString(alloc, path)?;
    defer { unsafe { alloc.free(cpath); } }

    let sr: i32 = 0;
    let ch: i32 = 0;
    let ptr: ([*]f32)? = null;
    let len: usize = 0;
    let err_buf: [256]u8 = std.mem.zeroes([256]u8);

    let rc: i32 = 0;
    unsafe {
        rc = cp_ffmpeg_decode_audio_f32(
            cpath.ptr,
            target_sample_rate,
            target_channels,
            &sr,
            &ch,
            &ptr,
            &len,
            &err_buf,
            err_buf.len,
        );
    }
    defer {
        if (p := ptr) {
            unsafe { cp_ffmpeg_free(@intFromPtr(p)); }
        }
    }

    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[ffmpeg decodeAudioF32 error] {s}\n", .{err_buf[0..elen]});
        return FfmpegError.DecodeFailed;
    }

    let copy: []f32 = if (p := ptr)
        unsafe { alloc.dupe(f32, p[0..len]) } catch return FfmpegError.OutOfMemory
    else
        unsafe { alloc.alloc(f32, 0) } catch return FfmpegError.OutOfMemory;

    return AudioPcmF32 {
        sample_rate: sr,
        channels: ch,
        samples: copy,
    };
}

/// Fast lossless stream-copy remux (e.g. `.mp4` -> `.mkv` or `.avi` -> `.mp4`).
pub fn remuxFile(alloc: std.mem.Allocator, in_path: []const u8, out_path: []const u8): void! {
    let cin = toCString(alloc, in_path)?;
    defer { unsafe { alloc.free(cin); } }
    let cout = toCString(alloc, out_path)?;
    defer { unsafe { alloc.free(cout); } }

    let err_buf: [256]u8 = std.mem.zeroes([256]u8);
    let rc: i32 = 0;
    unsafe {
        rc = cp_ffmpeg_remux_file(cin.ptr, cout.ptr, &err_buf, err_buf.len);
    }
    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[ffmpeg remuxFile error] {s}\n", .{err_buf[0..elen]});
        return FfmpegError.RemuxFailed;
    }
}
