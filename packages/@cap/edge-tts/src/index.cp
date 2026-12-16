// Source: node-edge-tts@1.2.12 (MIT)
// @cap/edge-tts — Pure-CP Microsoft Edge Neural TTS WebSocket protocol library.
// Zero native/C dependencies, zero anyopaque, zero-copy binary audio frame extraction.

const std = @import("std");
import { sha256Raw } from "cap:crypto";

pub const DEFAULT_VOICE: []const u8 = "zh-CN-XiaoxiaoNeural";
pub const DEFAULT_RATE: []const u8 = "+0%";
pub const DEFAULT_PITCH: []const u8 = "+0Hz";
pub const DEFAULT_VOLUME: []const u8 = "+0%";
pub const DEFAULT_OUTPUT_FORMAT: []const u8 = "audio-24khz-48kbitrate-mono-mp3";

/// Seconds between Windows FileTime epoch (1601-01-01T00:00:00Z) and Unix epoch (1970-01-01T00:00:00Z).
pub const WINDOWS_EPOCH_OFFSET_SEC: i64 = 11644473600;

pub err EdgeTtsError {
    InvalidVoice,
    EmptyText,
    MalformedFrame,
    OutOfMemory,
}

/// Configuration for Microsoft Edge Neural TTS synthesis.
pub struct EdgeTtsConfig {
    voice: []const u8 = "zh-CN-XiaoxiaoNeural",
    rate: []const u8 = "+0%",
    pitch: []const u8 = "+0Hz",
    volume: []const u8 = "+0%",
    output_format: []const u8 = "audio-24khz-48kbitrate-mono-mp3",
}

/// Zero-copy view over a parsed Edge TTS binary WebSocket audio frame.
/// All slices borrow directly from the incoming frame buffer.
pub struct EdgeBinaryFrame {
    header_text: []const u8 = "",
    path: []const u8 = "",
    request_id: []const u8 = "",
    audio_bytes: []const u8 = "",
}

// ============================================================================
// Internal Helpers
// ============================================================================

fn appendSlice(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    buf.appendSlice(alloc, s) catch return EdgeTtsError.OutOfMemory;
}

fn appendByte(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, b: u8): void! {
    buf.append(alloc, b) catch return EdgeTtsError.OutOfMemory;
}

fn hasCrlfOrControl(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn isValidVoiceName(voice: []const u8): bool {
    if (voice.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < voice.len) {
        let c = voice[i];
        if (c <= 0x20 || c >= 0x7f || c == '<' || c == '>' || c == '\'' || c == '"' || c == '&') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isValidProsodyAttr(val: []const u8): bool {
    if (val.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < val.len) {
        let c = val[i];
        if (c <= 0x20 || c >= 0x7f || c == '<' || c == '>' || c == '\'' || c == '"' || c == '&') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn extractVoiceLang(voice: []const u8): []const u8 {
    let first_dash: usize = 0;
    let found_first = false;
    let i: usize = 0;
    while (i < voice.len) {
        if (voice[i] == '-') {
            if (!found_first) {
                first_dash = i;
                found_first = true;
            } else {
                if (first_dash > 0 && i > first_dash + 1) {
                    return voice[0..i];
                }
                break;
            }
        }
        i += 1;
    }
    return "en-US";
}

fn trimAsciiWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

// ============================================================================
// XML Escaping & SSML Builder
// ============================================================================

/// Escape XML special characters (`&`, `<`, `>`, `"`, `'`) for safe SSML embedding.
/// Caller owns the returned `[]u8` slice.
pub fn escapeXml(alloc: std.mem.Allocator, text: []const u8): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    let i: usize = 0;
    while (i < text.len) {
        let c = text[i];
        if (c == '&') {
            appendSlice(&buf, alloc, "&amp;")?;
        } else if (c == '<') {
            appendSlice(&buf, alloc, "&lt;")?;
        } else if (c == '>') {
            appendSlice(&buf, alloc, "&gt;")?;
        } else if (c == '"') {
            appendSlice(&buf, alloc, "&quot;")?;
        } else if (c == '\'') {
            appendSlice(&buf, alloc, "&apos;")?;
        } else {
            appendByte(&buf, alloc, c)?;
        }
        i += 1;
    }

    return buf.toOwnedSlice(alloc) catch return EdgeTtsError.OutOfMemory;
}

/// Build a standard Microsoft Edge Neural TTS SSML document:
/// `<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='...'><voice name='...'><prosody pitch='...' rate='...' volume='...'>...</prosody></voice></speak>`
/// Caller owns the returned `[]u8` slice.
pub fn buildSsml(alloc: std.mem.Allocator, text: []const u8, cfg: EdgeTtsConfig): ([]u8)! {
    if (text.len == 0) {
        return EdgeTtsError.EmptyText;
    }
    if (!isValidVoiceName(cfg.voice)) {
        return EdgeTtsError.InvalidVoice;
    }
    let rate = if (cfg.rate.len > 0) cfg.rate else DEFAULT_RATE;
    let pitch = if (cfg.pitch.len > 0) cfg.pitch else DEFAULT_PITCH;
    let volume = if (cfg.volume.len > 0) cfg.volume else DEFAULT_VOLUME;
    if (!isValidProsodyAttr(rate) || !isValidProsodyAttr(pitch) || !isValidProsodyAttr(volume)) {
        return EdgeTtsError.InvalidVoice;
    }

    let escaped = escapeXml(alloc, text)?;
    defer alloc.free(escaped);

    let lang = extractVoiceLang(cfg.voice);

    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    appendSlice(&buf, alloc, "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='")?;
    appendSlice(&buf, alloc, lang)?;
    appendSlice(&buf, alloc, "'><voice name='")?;
    appendSlice(&buf, alloc, cfg.voice)?;
    appendSlice(&buf, alloc, "'><prosody pitch='")?;
    appendSlice(&buf, alloc, pitch)?;
    appendSlice(&buf, alloc, "' rate='")?;
    appendSlice(&buf, alloc, rate)?;
    appendSlice(&buf, alloc, "' volume='")?;
    appendSlice(&buf, alloc, volume)?;
    appendSlice(&buf, alloc, "'>")?;
    appendSlice(&buf, alloc, escaped)?;
    appendSlice(&buf, alloc, "</prosody></voice></speak>")?;

    return buf.toOwnedSlice(alloc) catch return EdgeTtsError.OutOfMemory;
}

// ============================================================================
// WebSocket Text Wire Framing (speech.config & ssml)
// ============================================================================

/// Build the Edge TTS `Path:speech.config` CRLF-delimited WebSocket text frame.
/// Caller owns the returned `[]u8` slice.
pub fn buildSpeechConfigFrame(
    alloc: std.mem.Allocator,
    output_format: []const u8,
    timestamp_iso: []const u8,
): ([]u8)! {
    let fmt = if (output_format.len > 0) output_format else DEFAULT_OUTPUT_FORMAT;
    if (hasCrlfOrControl(fmt) || hasCrlfOrControl(timestamp_iso)) {
        return EdgeTtsError.MalformedFrame;
    }

    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    if (timestamp_iso.len > 0) {
        appendSlice(&buf, alloc, "X-Timestamp:")?;
        appendSlice(&buf, alloc, timestamp_iso)?;
        appendSlice(&buf, alloc, "\r\n")?;
    }
    appendSlice(&buf, alloc, "Content-Type:application/json; charset=utf-8\r\n")?;
    appendSlice(&buf, alloc, "Path:speech.config\r\n\r\n")?;
    appendSlice(&buf, alloc, "{\"context\":{\"synthesis\":{\"audio\":{\"metadataoptions\":{\"sentenceBoundaryEnabled\":\"false\",\"wordBoundaryEnabled\":\"false\"},\"outputFormat\":\"")?;
    appendSlice(&buf, alloc, fmt)?;
    appendSlice(&buf, alloc, "\"}}}}")?;

    return buf.toOwnedSlice(alloc) catch return EdgeTtsError.OutOfMemory;
}

/// Build the Edge TTS `Path:ssml` CRLF-delimited WebSocket text frame.
/// Caller owns the returned `[]u8` slice.
pub fn buildSsmlRequestFrame(
    alloc: std.mem.Allocator,
    request_id: []const u8,
    timestamp_iso: []const u8,
    ssml: []const u8,
): ([]u8)! {
    if (request_id.len == 0 || hasCrlfOrControl(request_id) || hasCrlfOrControl(timestamp_iso)) {
        return EdgeTtsError.MalformedFrame;
    }
    if (ssml.len == 0) {
        return EdgeTtsError.EmptyText;
    }

    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);

    appendSlice(&buf, alloc, "X-RequestId:")?;
    appendSlice(&buf, alloc, request_id)?;
    appendSlice(&buf, alloc, "\r\nContent-Type:application/ssml+xml\r\n")?;
    if (timestamp_iso.len > 0) {
        appendSlice(&buf, alloc, "X-Timestamp:")?;
        appendSlice(&buf, alloc, timestamp_iso)?;
        appendSlice(&buf, alloc, "\r\n")?;
    }
    appendSlice(&buf, alloc, "Path:ssml\r\n\r\n")?;
    appendSlice(&buf, alloc, ssml)?;

    return buf.toOwnedSlice(alloc) catch return EdgeTtsError.OutOfMemory;
}

// ============================================================================
// Sec-MS-GEC Token Generation (SHA-256 over 5-min Rounded Windows FileTime)
// ============================================================================

/// Compute the Microsoft Edge TTS `Sec-MS-GEC` 64-character uppercase hexadecimal SHA-256 token.
/// Converts `unix_sec` to Windows FileTime (1601 epoch), rounds down to the nearest 5 minutes (300s),
/// converts to 100ns ticks (`* 10_000_000`), concatenates `trusted_client_token`, and hashes via `cap:crypto` `sha256Raw`.
pub fn computeSecMsGec(unix_sec: i64, trusted_client_token: []const u8): [64]u8 {
    let win_sec: i64 = unix_sec + WINDOWS_EPOCH_OFFSET_SEC;
    if (win_sec < 0) {
        win_sec = 0;
    }
    let rounded_sec: i64 = @divFloor(win_sec, 300) * 300;
    let ticks_100ns: i128 = (rounded_sec as i128) * 10000000;

    let input_buf: [256]u8 = undefined;
    let ticks_str = std.fmt.bufPrint(&input_buf, "{d}", .{ticks_100ns}) catch "";
    let prefix_len = ticks_str.len;
    let max_tok_len = input_buf.len - prefix_len;
    let tok_len = if (trusted_client_token.len <= max_tok_len) trusted_client_token.len else max_tok_len;
    if (tok_len > 0) {
        @memcpy(input_buf[prefix_len..(prefix_len + tok_len)], trusted_client_token[0..tok_len]);
    }

    let digest: [32]u8 = undefined;
    sha256Raw(&digest, input_buf[0..(prefix_len + tok_len)]);

    const upper_hex = "0123456789ABCDEF";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        let b = digest[i];
        out[i * 2] = upper_hex[((b >> 4) & 0x0F) as usize];
        out[i * 2 + 1] = upper_hex[(b & 0x0F) as usize];
        i += 1;
    }
    return out;
}

// ============================================================================
// Binary Audio Frame Parser & Turn-End Detection
// ============================================================================

/// Zero-copy parser for Edge TTS binary WebSocket audio frames.
/// Frame wire format: `[2-byte big-endian header_len][CRLF header_text][raw audio bytes]`.
/// Validates that `Path` equals `"audio"` and returns slices borrowing directly from `raw`.
pub fn parseBinaryAudioFrame(raw: []const u8): EdgeBinaryFrame! {
    if (raw.len < 2) {
        return EdgeTtsError.MalformedFrame;
    }
    let header_len: usize = ((raw[0] as usize) << 8) | (raw[1] as usize);
    if (2 + header_len > raw.len) {
        return EdgeTtsError.MalformedFrame;
    }

    let header_text = raw[2..(2 + header_len)];
    let audio_bytes = raw[(2 + header_len)..raw.len];

    let path: []const u8 = "";
    let request_id: []const u8 = "";

    let pos: usize = 0;
    while (pos < header_text.len) {
        let line_start = pos;
        while (pos < header_text.len && header_text[pos] != '\n') {
            pos += 1;
        }
        let line_end = pos;
        if (pos < header_text.len && header_text[pos] == '\n') {
            pos += 1;
        }
        if (line_end > line_start && header_text[line_end - 1] == '\r') {
            line_end -= 1;
        }
        let line = header_text[line_start..line_end];
        if (line.len == 0) {
            continue;
        }
        let colon_opt = std.mem.indexOfScalar(u8, line, ':');
        if (colon_opt != null) {
            let colon = colon_opt.?;
            let k = trimAsciiWs(line[0..colon]);
            let v = trimAsciiWs(line[(colon + 1)..line.len]);
            if (std.mem.eql(u8, k, "Path")) {
                path = v;
            } else if (std.mem.eql(u8, k, "X-RequestId")) {
                request_id = v;
            }
        }
    }

    if (!std.mem.eql(u8, path, "audio")) {
        return EdgeTtsError.MalformedFrame;
    }

    return EdgeBinaryFrame {
        header_text: header_text,
        path: path,
        request_id: request_id,
        audio_bytes: audio_bytes,
    };
}

/// Check whether an incoming Edge TTS WebSocket text frame signals `Path:turn.end`.
pub fn isTurnEndFrame(text_frame: []const u8): bool {
    let header_end = text_frame.len;
    let sep_opt = std.mem.indexOf(u8, text_frame, "\r\n\r\n");
    if (sep_opt != null) {
        header_end = sep_opt.?;
    }
    let headers = text_frame[0..header_end];

    let pos: usize = 0;
    while (pos < headers.len) {
        let line_start = pos;
        while (pos < headers.len && headers[pos] != '\n') {
            pos += 1;
        }
        let line_end = pos;
        if (pos < headers.len && headers[pos] == '\n') {
            pos += 1;
        }
        if (line_end > line_start && headers[line_end - 1] == '\r') {
            line_end -= 1;
        }
        let line = headers[line_start..line_end];
        let colon_opt = std.mem.indexOfScalar(u8, line, ':');
        if (colon_opt != null) {
            let colon = colon_opt.?;
            let k = trimAsciiWs(line[0..colon]);
            let v = trimAsciiWs(line[(colon + 1)..line.len]);
            if (std.mem.eql(u8, k, "Path") && std.mem.eql(u8, v, "turn.end")) {
                return true;
            }
        }
    }
    return false;
}
