// Multimodal Binary & Subtitle Codecs
// PNG/JPEG/GIF/WebP header & dimension parsers, SRT & WebVTT subtitle parsers,
// image letterboxing/scaling calculator, and media container helpers.

import { strEq } from "cap:ascii";
import { TranscriptionSegment } from "./transcribe.cp";
import { trimWhitespace, startsWith, indexOfChar } from "./util.cp";
const std = @import("std");

// ============================================================================
// Image Dimension & Metadata Parser (PNG, JPEG, GIF, WebP)
// ============================================================================

pub struct ImageDimensions {
    width: u32 = 0,
    height: u32 = 0,
    media_type: string = "application/octet-stream",
    bit_depth: u8 = 8,
    has_alpha: bool = false,
}

pub fn parsePngDimensions(bytes: []const u8): ImageDimensions? {
    if (bytes.len < 26) return null;
    if (bytes[0] != 0x89 || bytes[1] != 'P' || bytes[2] != 'N' || bytes[3] != 'G' ||
        bytes[4] != 0x0D || bytes[5] != 0x0A || bytes[6] != 0x1A || bytes[7] != 0x0A) {
        return null;
    }
    if (!strEq(bytes[12..16], "IHDR")) return null;
    let w = std.mem.readInt(u32, bytes[16..20], .big);
    let h = std.mem.readInt(u32, bytes[20..24], .big);
    let depth = bytes[24];
    let color_type = bytes[25];
    let alpha = (color_type == 4 || color_type == 6);
    return ImageDimensions{
        width: w,
        height: h,
        media_type: "image/png",
        bit_depth: depth,
        has_alpha: alpha,
    };
}

pub fn parseGifDimensions(bytes: []const u8): ImageDimensions? {
    if (bytes.len < 10) return null;
    if (!(strEq(bytes[0..6], "GIF87a") || strEq(bytes[0..6], "GIF89a"))) return null;
    let w: u32 = std.mem.readInt(u16, bytes[6..8], .little);
    let h: u32 = std.mem.readInt(u16, bytes[8..10], .little);
    return ImageDimensions{
        width: w,
        height: h,
        media_type: "image/gif",
        bit_depth: 8,
        has_alpha: true,
    };
}

pub fn parseJpegDimensions(bytes: []const u8): ImageDimensions? {
    if (bytes.len < 4 || bytes[0] != 0xFF || bytes[1] != 0xD8) return null;
    let pos: usize = 2;
    while (pos + 4 <= bytes.len) {
        if (bytes[pos] != 0xFF) return null;
        while (pos < bytes.len && bytes[pos] == 0xFF) pos += 1;
        if (pos >= bytes.len) return null;
        let marker = bytes[pos];
        pos += 1;
        // Standalone markers
        if (marker == 0xD8 || marker == 0xD9 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
            continue;
        }
        if (pos + 2 > bytes.len) return null;
        let seg_len: usize = std.mem.readInt(u16, bytes[pos .. pos + 2][0..2], .big);
        if (seg_len < 2 || pos + seg_len > bytes.len) return null;
        // SOF0..SOF3, SOF5..SOF7, SOF9..SOF11, SOF13..SOF15
        let is_sof = (marker >= 0xC0 && marker <= 0xC3) ||
            (marker >= 0xC5 && marker <= 0xC7) ||
            (marker >= 0xC9 && marker <= 0xCB) ||
            (marker >= 0xCD && marker <= 0xCF);
        if (is_sof && seg_len >= 7) {
            let depth = bytes[pos + 2];
            let h: u32 = std.mem.readInt(u16, bytes[pos + 3 .. pos + 5][0..2], .big);
            let w: u32 = std.mem.readInt(u16, bytes[pos + 5 .. pos + 7][0..2], .big);
            return ImageDimensions{
                width: w,
                height: h,
                media_type: "image/jpeg",
                bit_depth: depth,
                has_alpha: false,
            };
        }
        pos += seg_len;
    }
    return null;
}

pub fn parseImageDimensions(bytes: []const u8): ImageDimensions? {
    if (d := parsePngDimensions(bytes)) return d;
    if (d := parseGifDimensions(bytes)) return d;
    if (d := parseJpegDimensions(bytes)) return d;
    return null;
}

pub struct ScaledDimensions {
    width: u32,
    height: u32,
    scale_factor: f64,
}

pub fn fitDimensionsWithinBox(src_w: u32, src_h: u32, max_w: u32, max_h: u32): ScaledDimensions {
    if (src_w == 0 || src_h == 0) return ScaledDimensions{ width: 0, height: 0, scale_factor: 1.0 };
    if (src_w <= max_w && src_h <= max_h) {
        return ScaledDimensions{ width: src_w, height: src_h, scale_factor: 1.0 };
    }
    let sx = @as(f64, @floatFromInt(max_w)) / @as(f64, @floatFromInt(src_w));
    let sy = @as(f64, @floatFromInt(max_h)) / @as(f64, @floatFromInt(src_h));
    let s = if (sx < sy) sx else sy;
    let nw: u32 = @intFromFloat(@as(f64, @floatFromInt(src_w)) * s + 0.5);
    let nh: u32 = @intFromFloat(@as(f64, @floatFromInt(src_h)) * s + 0.5);
    return ScaledDimensions{
        width: if (nw == 0) 1 else nw,
        height: if (nh == 0) 1 else nh,
        scale_factor: s,
    };
}

// ============================================================================
// Subtitle Parsers (SRT & WebVTT -> []TranscriptionSegment)
// ============================================================================

pub fn parseSubtitleTimestampSeconds(ts_raw: string): f64? {
    let ts = trimWhitespace(ts_raw);
    // Support HH:MM:SS,mmm or HH:MM:SS.mmm or MM:SS.mmm
    let colon1 = indexOfChar(ts, ':') orelse return null;
    let rest1 = ts[colon1 + 1 ..];
    let colon2 = indexOfChar(rest1, ':');

    let hours: u64 = 0;
    let mins: u64 = 0;
    let sec_part: string = "";

    if (c2 := colon2) {
        hours = std.fmt.parseInt(u64, ts[0..colon1], 10) catch return null;
        mins = std.fmt.parseInt(u64, rest1[0..c2], 10) catch return null;
        sec_part = rest1[c2 + 1 ..];
    } else {
        mins = std.fmt.parseInt(u64, ts[0..colon1], 10) catch return null;
        sec_part = rest1;
    }

    let dec_idx = indexOfChar(sec_part, ',') orelse indexOfChar(sec_part, '.');
    let secs: u64 = 0;
    let millis: u64 = 0;
    if (di := dec_idx) {
        secs = std.fmt.parseInt(u64, sec_part[0..di], 10) catch return null;
        millis = std.fmt.parseInt(u64, sec_part[di + 1 ..], 10) catch return null;
    } else {
        secs = std.fmt.parseInt(u64, sec_part, 10) catch return null;
    }

    let total_s: f64 = @floatFromInt(hours * 3600 + mins * 60 + secs);
    return total_s + @as(f64, @floatFromInt(millis)) / 1000.0;
}

pub fn parseSrtSubtitles(allocator: std.mem.Allocator, srt_text: string): ![]TranscriptionSegment {
    let out = std.ArrayListUnmanaged(TranscriptionSegment).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let i: usize = 0;
    let cur_start: f64 = 0.0;
    let cur_end: f64 = 0.0;
    let has_cue: bool = false;
    let text_buf = std.ArrayListUnmanaged(u8).empty;
    defer text_buf.deinit(allocator);

    while (i <= srt_text.len) {
        if (i == srt_text.len || srt_text[i] == '\n') {
            let line = trimWhitespace(srt_text[start..i]);
            if (line.len == 0) {
                if (has_cue && text_buf.items.len > 0) {
                    try out.append(allocator, TranscriptionSegment{
                        text: try allocator.dupe(u8, text_buf.items),
                        start_second: cur_start,
                        end_second: cur_end,
                    });
                }
                has_cue = false;
                text_buf.clearRetainingCapacity();
            } else if (arrow := std.mem.indexOf(u8, line, "-->")) {
                let lhs = trimWhitespace(line[0..arrow]);
                let rhs = trimWhitespace(line[arrow + 3 ..]);
                if (st := parseSubtitleTimestampSeconds(lhs)) {
                    if (en := parseSubtitleTimestampSeconds(rhs)) {
                        cur_start = st;
                        cur_end = en;
                        has_cue = true;
                        text_buf.clearRetainingCapacity();
                    }
                }
            } else if (has_cue) {
                if (text_buf.items.len > 0) try text_buf.append(allocator, ' ');
                try text_buf.appendSlice(allocator, line);
            }
            start = i + 1;
        }
        i += 1;
    }
    if (has_cue && text_buf.items.len > 0) {
        try out.append(allocator, TranscriptionSegment{
            text: try allocator.dupe(u8, text_buf.items),
            start_second: cur_start,
            end_second: cur_end,
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn parseVttSubtitles(allocator: std.mem.Allocator, vtt_text: string): ![]TranscriptionSegment {
    let body = vtt_text;
    if (startsWith(trimWhitespace(body), "WEBVTT")) {
        if (nl := indexOfChar(body, '\n')) {
            body = body[nl + 1 ..];
        }
    }
    return try parseSrtSubtitles(allocator, body);
}
