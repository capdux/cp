// Audio Transcription (transcribe, TranscriptionResult, TranscriptionSegment, SRT/VTT)
// (1:1 port of ai@7.1.1 src/transcribe/*).

import { AIError, noTranscriptGeneratedError } from "./errors.cp";
import {
    TranscriptionModelV2,
    TranscriptionModelV2CallOptions,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair, decodeBase64, detectMediaType } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct TranscriptionSegment {
    text: string = "",
    start_second: f64 = 0.0,
    end_second: f64 = 0.0,
    speaker: string = "",
    confidence: f64 = 1.0,

    pub fn durationSeconds(): f64 {
        if (_.end_second <= _.start_second) return 0.0;
        return _.end_second - _.start_second;
    }
}

pub struct TranscribeOptions {
    model: TranscriptionModelV2,
    audio_bytes: []const u8 = [],
    audio_base64: string = "",
    media_type: string = "",
    language: string = "",
    prompt: string = "",
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct TranscriptionResult {
    text: string = "",
    segments: []const TranscriptionSegment = [],
    language: string = "",
    duration_in_seconds: f64? = null,
    warnings: []const CallWarning = [],
    responses: []const ResponseMetadata = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,

    pub fn toSrt(allocator: std.mem.Allocator): !string {
        return try segmentsToSrt(allocator, _.segments);
    }

    pub fn toVtt(allocator: std.mem.Allocator): !string {
        return try segmentsToVtt(allocator, _.segments);
    }

    pub fn findSegmentAt(second: f64): TranscriptionSegment? {
        for (seg of _.segments) {
            if (second >= seg.start_second && second <= seg.end_second) return seg;
        }
        return null;
    }
}

pub fn transcribe(allocator: std.mem.Allocator, opts: TranscribeOptions): !TranscriptionResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    let gen_fn = opts.model.do_generate;
    if (gen_fn == null) {
        return TranscriptionResult{
            err_info: noTranscriptGeneratedError("Transcription model does not implement do_generate."),
        };
    }

    let bytes = opts.audio_bytes;
    if (bytes.len == 0 && opts.audio_base64.len > 0) {
        bytes = try decodeBase64(allocator, opts.audio_base64);
    }
    let mt = if (opts.media_type.len > 0) opts.media_type else detectMediaType(bytes);

    let res = try gen_fn.?(allocator, opts.model.ctx_id, TranscriptionModelV2CallOptions{
        audio_bytes: bytes,
        media_type: mt,
        language: opts.language,
        prompt: opts.prompt,
        headers: opts.headers,
        provider_options: opts.provider_options,
    });
    if (ei := res.err_info) {
        return TranscriptionResult{ err_info: ei };
    }

    let segs = try unsafe { allocator.alloc(TranscriptionSegment, res.segments.len) };
    let i: usize = 0;
    while (i < res.segments.len) {
        segs[i] = TranscriptionSegment{
            text: res.segments[i].text,
            start_second: res.segments[i].start_second,
            end_second: res.segments[i].end_second,
        };
        i += 1;
    }

    let responses = try unsafe { allocator.alloc(ResponseMetadata, 1) };
    responses[0] = res.response;

    return TranscriptionResult{
        text: res.text,
        segments: segs,
        language: res.language,
        duration_in_seconds: res.duration_in_seconds,
        warnings: res.warnings,
        responses: responses,
        provider_metadata: res.provider_metadata,
    };
}

pub fn formatTimestamp(allocator: std.mem.Allocator, seconds: f64, decimal_sep: u8): !string {
    let clamped = if (seconds < 0.0) 0.0 else seconds;
    let total_ms: u64 = @intFromFloat(clamped * 1000.0 + 0.5);
    let ms = total_ms % 1000;
    let total_s = total_ms / 1000;
    let s = total_s % 60;
    let total_m = total_s / 60;
    let m = total_m % 60;
    let h = total_m / 60;
    return try std.fmt.allocPrint(allocator, "{d:0>2}:{d:0>2}:{d:0>2}{c}{d:0>3}", .{ h, m, s, decimal_sep, ms });
}

pub fn segmentsToSrt(allocator: std.mem.Allocator, segments: []const TranscriptionSegment): !string {
    let buf = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        let seg = segments[i];
        let start_ts = try formatTimestamp(allocator, seg.start_second, ',');
        defer { unsafe { allocator.free(start_ts); } }
        let end_ts = try formatTimestamp(allocator, seg.end_second, ',');
        defer { unsafe { allocator.free(end_ts); } }
        let block = try std.fmt.allocPrint(allocator, "{d}\n{s} --> {s}\n{s}\n\n", .{
            i + 1,
            start_ts,
            end_ts,
            seg.text,
        });
        defer { unsafe { allocator.free(block); } }
        try buf.appendSlice(block);
        i += 1;
    }
    return try buf.toOwnedSlice();
}

pub fn segmentsToVtt(allocator: std.mem.Allocator, segments: []const TranscriptionSegment): !string {
    let buf = OwnedBytes.init(allocator);
    try buf.appendSlice("WEBVTT\n\n");
    for (seg of segments) {
        let start_ts = try formatTimestamp(allocator, seg.start_second, '.');
        defer { unsafe { allocator.free(start_ts); } }
        let end_ts = try formatTimestamp(allocator, seg.end_second, '.');
        defer { unsafe { allocator.free(end_ts); } }
        let block = try std.fmt.allocPrint(allocator, "{s} --> {s}\n{s}\n\n", .{
            start_ts,
            end_ts,
            seg.text,
        });
        defer { unsafe { allocator.free(block); } }
        try buf.appendSlice(block);
    }
    return try buf.toOwnedSlice();
}

pub fn mergeAdjacentSegments(
    allocator: std.mem.Allocator,
    segments: []const TranscriptionSegment,
    max_gap_seconds: f64
): ![]TranscriptionSegment {
    if (segments.len == 0) return try unsafe { allocator.alloc(TranscriptionSegment, 0) };
    let out = std.ArrayListUnmanaged(TranscriptionSegment).empty;
    errdefer out.deinit(allocator);

    let cur = segments[0];
    let i: usize = 1;
    while (i < segments.len) {
        let nxt = segments[i];
        if (nxt.start_second - cur.end_second <= max_gap_seconds) {
            let joined = try std.fmt.allocPrint(allocator, "{s} {s}", .{ cur.text, nxt.text });
            cur = TranscriptionSegment{
                text: joined,
                start_second: cur.start_second,
                end_second: nxt.end_second,
                speaker: cur.speaker,
                confidence: (cur.confidence + nxt.confidence) / 2.0,
            };
        } else {
            try out.append(allocator, cur);
            cur = nxt;
        }
        i += 1;
    }
    try out.append(allocator, cur);
    return try out.toOwnedSlice(allocator);
}
