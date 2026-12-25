// Source: Absorbed from /data/dev/bun/src/http/MimeType.zig | Synced: 2026-11-22T11:12:13Z (WHATWG MIME Sniffing)
const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    WhatwgMimeError,
    essence as whatwgEssence,
    isHtml as whatwgIsHtml,
    isXml as whatwgIsXml,
    isImage as whatwgIsImage,
    isAudioOrVideo as whatwgIsAudioOrVideo,
} from "./whatwg.cp";

type MimeVec16 = @Vector(16, u8);

fn makeMimeSpaceLut(): [u8; 256] {
    @setEvalBranchQuota(20000);
    let lut: [u8; 256] = [0; 256];
    lut[usize(' ')] = 1;
    lut[usize('\t')] = 1;
    lut[usize('\n')] = 1;
    lut[usize('\r')] = 1;
    lut[0x0C] = 1;
    return lut;
}

fn makeMimeBinaryLut(): [u8; 256] {
    @setEvalBranchQuota(20000);
    let lut: [u8; 256] = [0; 256];
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        if (i <= 0x08 || i == 0x0B || (i >= 0x0E && i <= 0x1A) || (i >= 0x1C && i <= 0x1F) || i == 0x7F) {
            lut[i] = 1;
        }
    }
    return lut;
}

const MIME_SPACE_LUT: [u8; 256] = makeMimeSpaceLut();
const MIME_BINARY_LUT: [u8; 256] = makeMimeBinaryLut();

fn eqlBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i + 16 <= a.len) : (i += 16) {
        const va: MimeVec16 = a[i .. i + 16][0..16].*;
        const vb: MimeVec16 = b[i .. i + 16][0..16].*;
        if (@reduce(.Or, va ^ vb) != 0) { return false; }
    }
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}

fn startsWith(buf: []const u8, prefix: []const u8): bool {
    if (buf.len < prefix.len) { return false; }
    return eqlBytes(buf[0..prefix.len], prefix);
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    const lo_A: MimeVec16 = @splat(65 as u8);
    const hi_Z: MimeVec16 = @splat(90 as u8);
    const case_bit: MimeVec16 = @splat(0x20 as u8);
    while (i + 16 <= a.len) : (i += 16) {
        const va: MimeVec16 = a[i .. i + 16][0..16].*;
        const vb: MimeVec16 = b[i .. i + 16][0..16].*;
        const ma = (va >= lo_A) & (va <= hi_Z);
        const mb = (vb >= lo_A) & (vb <= hi_Z);
        const la = @select(u8, ma, va | case_bit, va);
        const lb = @select(u8, mb, vb | case_bit, vb);
        if (@reduce(.Or, la ^ lb) != 0) { return false; }
    }
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') { ca += 32; }
        if (cb >= 'A' && cb <= 'Z') { cb += 32; }
        if (ca != cb) { return false; }
        i += 1;
    }
    return true;
}

fn startsWithIgnoreCaseAscii(buf: []const u8, prefix: []const u8): bool {
    if (buf.len < prefix.len) { return false; }
    return eqlIgnoreCaseAscii(buf[0..prefix.len], prefix);
}

fn isSpace(c: u8): bool {
    return MIME_SPACE_LUT[usize(c)] != 0;
}

fn isTagTerm(c: u8): bool {
    return isSpace(c) || c == '>' || c == '/';
}

fn stripBomAndLeadSpace(buf: []const u8): []const u8 {
    let i: usize = 0;
    if (buf.len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
        i = 3;
    }
    const v_sp: MimeVec16 = @splat(32 as u8);
    const v_tab: MimeVec16 = @splat(9 as u8);
    const v_nl: MimeVec16 = @splat(10 as u8);
    const v_cr: MimeVec16 = @splat(13 as u8);
    const v_ff: MimeVec16 = @splat(12 as u8);
    const v_zero: MimeVec16 = @splat(0 as u8);
    const v_one: MimeVec16 = @splat(1 as u8);
    while (i + 16 <= buf.len) {
        const v: MimeVec16 = buf[i .. i + 16][0..16].*;
        const is_ws = (v == v_sp) | (v == v_tab) | (v == v_nl) | (v == v_cr) | (v == v_ff);
        if (@reduce(.Or, @select(u8, is_ws, v_zero, v_one)) != 0) { break; }
        i += 16;
    }
    while (i < buf.len && isSpace(buf[i])) {
        i += 1;
    }
    return buf[i..buf.len];
}

fn trimEndSpace(buf: []const u8): []const u8 {
    let end = buf.len;
    while (end > 0 && isSpace(buf[end - 1])) {
        end -= 1;
    }
    return buf[0..end];
}

/// 遵循 WHATWG MIME Sniffing §3 判断字节是否为二进制数据字节
pub fn isBinaryDataByte(b: u8): bool {
    return MIME_BINARY_LUT[usize(b)] != 0;
}

/// 检查前 512 字节是否为合法文本数据（支持 UTF-8/UTF-16 BOM，拒绝二进制控制字节与非法 UTF-8 序列）
pub fn isTextData(buf: []const u8): bool {
    if (buf.len == 0) {
        return true;
    }
    // UTF-16BE / UTF-16LE BOM 视为文本
    if (buf.len >= 2 && ((buf[0] == 0xFE && buf[1] == 0xFF) || (buf[0] == 0xFF && buf[1] == 0xFE))) {
        return true;
    }

    let start: usize = 0;
    if (buf.len >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
        start = 3;
    }

    const limit = if (buf.len < 512) buf.len else 512;
    const truncated_window = (buf.len > 512);
    let i = start;
    const v_lo: MimeVec16 = @splat(0x20 as u8);
    const v_hi: MimeVec16 = @splat(0x7E as u8);
    const v_tab: MimeVec16 = @splat(0x09 as u8);
    const v_nl: MimeVec16 = @splat(0x0A as u8);
    const v_cr: MimeVec16 = @splat(0x0D as u8);
    const v_zero: MimeVec16 = @splat(0 as u8);
    const v_one: MimeVec16 = @splat(1 as u8);

    while (i < limit) {
        if (i + 16 <= limit) {
            const v: MimeVec16 = buf[i .. i + 16][0..16].*;
            const safe = ((v >= v_lo) & (v <= v_hi)) | (v == v_tab) | (v == v_nl) | (v == v_cr);
            if (@reduce(.Or, @select(u8, safe, v_zero, v_one)) == 0) {
                i += 16;
                continue;
            }
        }
        const b0 = buf[i];
        if (b0 < 0x80) {
            if (isBinaryDataByte(b0)) {
                return false;
            }
            i += 1;
            continue;
        }

        // UTF-8 多字节校验
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= limit) { return truncated_window; }
            if ((buf[i + 1] & 0xC0) != 0x80) { return false; }
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= limit) { return truncated_window; }
            const b1 = buf[i + 1];
            const b2 = buf[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) { return false; }
            if (b0 == 0xE0 && b1 < 0xA0) { return false; }
            if (b0 == 0xED && b1 >= 0xA0) { return false; } // 拒绝 UTF-16 代理项
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= limit) { return truncated_window; }
            const b1 = buf[i + 1];
            const b2 = buf[i + 2];
            const b3 = buf[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) { return false; }
            if (b0 == 0xF0 && b1 < 0x90) { return false; }
            if (b0 == 0xF4 && b1 >= 0x90) { return false; }
            i += 4;
        } else {
            return false;
        }
    }

    return true;
}

/// 嗅探常见图像格式魔数（PNG/JPEG/GIF87a/GIF89a/WebP/BMP/ICO/SVG）
pub fn sniffImageMime(buf: []const u8): ([]const u8)? {
    if (startsWith(buf, "\x89PNG\r\n\x1A\n")) {
        return "image/png";
    }
    if (buf.len >= 3 && buf[0] == 0xFF && buf[1] == 0xD8 && buf[2] == 0xFF) {
        return "image/jpeg";
    }
    if (startsWith(buf, "GIF87a") || startsWith(buf, "GIF89a")) {
        return "image/gif";
    }
    if (buf.len >= 12 && startsWith(buf, "RIFF") && eqlBytes(buf[8..12], "WEBP")) {
        return "image/webp";
    }
    if (startsWith(buf, "BM")) {
        return "image/bmp";
    }
    if (buf.len >= 4 && buf[0] == 0x00 && buf[1] == 0x00 && buf[2] == 0x01 && buf[3] == 0x00) {
        return "image/x-icon";
    }

    // SVG 文本魔数（支持可选 XML 声明与注释前缀）
    let s = stripBomAndLeadSpace(buf);
    if (startsWithIgnoreCaseAscii(s, "<?xml")) {
        let i: usize = 5;
        const v_q: MimeVec16 = @splat(63 as u8);
        const v_zero: MimeVec16 = @splat(0 as u8);
        const v_one: MimeVec16 = @splat(1 as u8);
        while (i + 1 < s.len) {
            if (i + 17 <= s.len) {
                const v: MimeVec16 = s[i .. i + 16][0..16].*;
                if (@reduce(.Or, @select(u8, v == v_q, v_one, v_zero)) == 0) {
                    i += 16;
                    continue;
                }
            }
            if (s[i] == '?' && s[i + 1] == '>') {
                s = stripBomAndLeadSpace(s[(i + 2)..s.len]);
                break;
            }
            i += 1;
        }
    }
    if (startsWithIgnoreCaseAscii(s, "<svg") && s.len > 4 && isTagTerm(s[4])) {
        return "image/svg+xml";
    }

    return null;
}

/// 嗅探归档、文档与可执行文件魔数（PDF/ZIP/GZIP/ZSTD/BZIP2/XZ/WASM/ELF/SQLite）
pub fn sniffArchiveOrExecMime(buf: []const u8): ([]const u8)? {
    if (startsWith(buf, "%PDF-")) {
        return "application/pdf";
    }
    if (startsWith(buf, "PK\x03\x04") || startsWith(buf, "PK\x05\x06")) {
        return "application/zip";
    }
    if (buf.len >= 3 && buf[0] == 0x1F && buf[1] == 0x8B && buf[2] == 0x08) {
        return "application/gzip";
    }
    if (buf.len >= 4 && buf[0] == 0x28 && buf[1] == 0xB5 && buf[2] == 0x2F && buf[3] == 0xFD) {
        return "application/zstd";
    }
    if (startsWith(buf, "BZh")) {
        return "application/x-bzip2";
    }
    if (startsWith(buf, "\xFD7zXZ\x00")) {
        return "application/x-xz";
    }
    if (startsWith(buf, "\x00asm")) {
        return "application/wasm";
    }
    if (startsWith(buf, "\x7FELF")) {
        return "application/x-elf";
    }
    if (startsWith(buf, "SQLite format 3\x00")) {
        return "application/vnd.sqlite3";
    }
    return null;
}

/// 嗅探音视频格式魔数（WAV/OGG/FLAC/MP3 ID3/MP4 ftyp/WebM EBML）
pub fn sniffAudioVideoMime(buf: []const u8): ([]const u8)? {
    if (buf.len >= 12 && startsWith(buf, "RIFF") && eqlBytes(buf[8..12], "WAVE")) {
        return "audio/wav";
    }
    if (startsWith(buf, "OggS\x00")) {
        return "application/ogg";
    }
    if (startsWith(buf, "fLaC")) {
        return "audio/flac";
    }
    if (startsWith(buf, "ID3")) {
        return "audio/mpeg";
    }
    if (buf.len >= 2 && buf[0] == 0xFF && (buf[1] == 0xFB || buf[1] == 0xF3 || buf[1] == 0xF2)) {
        return "audio/mpeg";
    }
    if (buf.len >= 12 && eqlBytes(buf[4..8], "ftyp")) {
        return "video/mp4";
    }
    if (buf.len >= 4 && buf[0] == 0x1A && buf[1] == 0x45 && buf[2] == 0xDF && buf[3] == 0xA3) {
        return "video/webm";
    }
    return null;
}

fn looksLikeHtml(s: []const u8): bool {
    if (startsWithIgnoreCaseAscii(s, "<!DOCTYPE html") && (s.len == 14 || isTagTerm(s[14]))) {
        return true;
    }
    if (startsWithIgnoreCaseAscii(s, "<html") && s.len > 5 && isTagTerm(s[5])) { return true; }
    if (startsWithIgnoreCaseAscii(s, "<head") && s.len > 5 && isTagTerm(s[5])) { return true; }
    if (startsWithIgnoreCaseAscii(s, "<body") && s.len > 5 && isTagTerm(s[5])) { return true; }
    if (startsWithIgnoreCaseAscii(s, "<script") && s.len > 7 && isTagTerm(s[7])) { return true; }
    if (startsWithIgnoreCaseAscii(s, "<title") && s.len > 6 && isTagTerm(s[6])) { return true; }
    if (startsWithIgnoreCaseAscii(s, "<div") && s.len > 4 && isTagTerm(s[4])) { return true; }
    return false;
}

fn looksLikeJson(s: []const u8): bool {
    const t = trimEndSpace(s);
    if (t.len < 2) { return false; }
    if (t[0] == '{' && t[t.len - 1] == '}') {
        let i: usize = 1;
        while (i < t.len && isSpace(t[i])) { i += 1; }
        return i < t.len && (t[i] == '"' || t[i] == '}');
    }
    if (t[0] == '[' && t[t.len - 1] == ']') {
        let i: usize = 1;
        while (i < t.len && isSpace(t[i])) { i += 1; }
        if (i >= t.len) { return false; }
        const c = t[i];
        return c == ']' || c == '"' || c == '{' || c == '[' || c == '-' ||
            (c >= '0' && c <= '9') || c == 't' || c == 'f' || c == 'n';
    }
    return false;
}

/// 综合 MIME 嗅探：图像 -> 音视频 -> 归档/可执行 -> HTML/XML/JSON 文本探测 -> `text/plain; charset=utf-8` 或 `application/octet-stream`
pub fn sniffMime(buf: []const u8): []const u8 {
    if (m := sniffImageMime(buf)) { return m; }
    if (m := sniffAudioVideoMime(buf)) { return m; }
    if (m := sniffArchiveOrExecMime(buf)) { return m; }

    if (isTextData(buf)) {
        const s = stripBomAndLeadSpace(buf);
        if (looksLikeHtml(s)) {
            return "text/html; charset=utf-8";
        }
        if (startsWithIgnoreCaseAscii(s, "<?xml")) {
            return "application/xml";
        }
        if (looksLikeJson(s)) {
            return "application/json";
        }
        return "text/plain; charset=utf-8";
    }

    return "application/octet-stream";
}

// ============================================================================
// WHATWG MIME Sniffing Standard Context-Aware Sniffing (aligned with moli-web-mime/sniffing.rs)
// ============================================================================

/// WHATWG MIME Sniffing §5.1 recommended resource header prefix length (1445 bytes).
pub const RESOURCE_HEADER_BYTE_LIMIT: usize = 1445;

/// Context for WHATWG computed MIME type sniffing.
pub enum MimeSniffingContext {
    browsing,
    image,
    audio_video,
    plugin,
    style,
    script,
    font,
    text_track,
    cache_manifest,
}

/// Returns the first `min(data.len, RESOURCE_HEADER_BYTE_LIMIT)` bytes.
pub fn resourceHeader(data: []const u8): []const u8 {
    const limit = if (data.len < RESOURCE_HEADER_BYTE_LIMIT) data.len else RESOURCE_HEADER_BYTE_LIMIT;
    return data[0..limit];
}

fn isWhatwgBinaryDataByte(b: u8): bool {
    return b <= 0x08 || b == 0x0B || (b >= 0x0E && b <= 0x1A) || (b >= 0x1C && b <= 0x1F);
}

fn isWhatwgWsByte(b: u8): bool {
    return b == 0x09 || b == 0x0A || b == 0x0C || b == 0x0D || b == 0x20;
}

fn skipWhatwgWs(data: []const u8): []const u8 {
    let i: usize = 0;
    while (i < data.len && isWhatwgWsByte(data[i])) : (i += 1) {}
    return data[i..];
}

fn riffFormMatches(input: []const u8, form_type: []const u8): bool {
    return input.len >= 12 && startsWith(input, "RIFF") && eqlBytes(input[8..12], form_type);
}

fn matchesWhatwgMp4(input: []const u8): bool {
    if (input.len < 12) return false;
    const box_size: usize = ((input[0] as usize) << 24)
        | ((input[1] as usize) << 16)
        | ((input[2] as usize) << 8)
        | (input[3] as usize);
    if (box_size < 12 || input.len < box_size || (box_size % 4) != 0) return false;
    if (!eqlBytes(input[4..8], "ftyp")) return false;
    if (eqlBytes(input[8..11], "mp4")) return true;
    let bytes_read: usize = 16;
    while (bytes_read + 3 <= box_size) : (bytes_read += 4) {
        if (eqlBytes(input[bytes_read .. bytes_read + 3], "mp4")) return true;
    }
    return false;
}

fn ebmlVintSize(input: []const u8): usize? {
    if (input.len == 0) return null;
    const first = input[0];
    let mask: u8 = 0x80;
    let size: usize = 1;
    while (size <= 8) : (size += 1) {
        if ((first & mask) != 0) return size;
        mask >>= 1;
    }
    return null;
}

fn matchesWhatwgWebm(input: []const u8): bool {
    if (input.len < 4 || input[0] != 0x1A || input[1] != 0x45 || input[2] != 0xDF || input[3] != 0xA3) {
        return false;
    }
    let idx: usize = 4;
    while (idx + 1 < input.len && idx < 38) : (idx += 1) {
        if (input[idx] == 0x42 && input[idx + 1] == 0x82) {
            idx += 2;
            const vsz = ebmlVintSize(input[idx..]) ?? return false;
            idx += vsz;
            if (idx + 4 > input.len) return false;
            while (idx < input.len && input[idx] == 0x00) : (idx += 1) {}
            if (idx + 4 > input.len) return false;
            return eqlBytes(input[idx .. idx + 4], "webm");
        }
    }
    return false;
}

fn matchesWhatwgMp3Header(input: []const u8): bool {
    if (input.len < 4) return false;
    if (input[0] != 0xFF || (input[1] & 0xE0) != 0xE0) return false;
    const layer = (input[1] & 0x06) >> 1;
    if (layer == 0) return false;
    const bitrate = (input[2] & 0xF0) >> 4;
    if (bitrate == 0 || bitrate == 15) return false;
    const sample_rate = (input[2] & 0x0C) >> 2;
    return sample_rate != 3;
}

fn startsWithTagPattern(input: []const u8, pattern: []const u8): bool {
    if (input.len <= pattern.len) return false;
    if (!startsWithIgnoreCaseAscii(input, pattern)) return false;
    const next_b = input[pattern.len];
    return isWhatwgWsByte(next_b) || next_b == '/' || next_b == '>';
}

fn sniffScriptableMime(data: []const u8): ([]const u8)? {
    const hdr = skipWhatwgWs(data);
    if (startsWithTagPattern(hdr, "<!DOCTYPE HTML")
        || startsWithTagPattern(hdr, "<HTML")
        || startsWithTagPattern(hdr, "<HEAD")
        || startsWithTagPattern(hdr, "<SCRIPT")
        || startsWithTagPattern(hdr, "<IFRAME")
        || startsWithTagPattern(hdr, "<H1")
        || startsWithTagPattern(hdr, "<DIV")
        || startsWithTagPattern(hdr, "<FONT")
        || startsWithTagPattern(hdr, "<TABLE")
        || startsWithTagPattern(hdr, "<A")
        || startsWithTagPattern(hdr, "<STYLE")
        || startsWithTagPattern(hdr, "<TITLE")
        || startsWithTagPattern(hdr, "<B")
        || startsWithTagPattern(hdr, "<BODY")
        || startsWithTagPattern(hdr, "<BR")
        || startsWithTagPattern(hdr, "<P")
        || startsWithTagPattern(hdr, "<!--"))
    {
        return "text/html";
    }
    if (startsWith(hdr, "<?xml")) return "text/xml";
    if (startsWith(hdr, "%PDF-")) return "application/pdf";
    if (startsWith(hdr, "%!PS-Adobe-")) return "application/postscript";
    if ((hdr.len >= 2 && ((hdr[0] == 0xFE && hdr[1] == 0xFF) || (hdr[0] == 0xFF && hdr[1] == 0xFE)))
        || (hdr.len >= 3 && hdr[0] == 0xEF && hdr[1] == 0xBB && hdr[2] == 0xBF))
    {
        return "text/plain";
    }
    return null;
}

/// WHATWG MIME Sniffing §6.1 Image type pattern matching table.
pub fn sniffWhatwgImageMime(data: []const u8): ([]const u8)? {
    const hdr = resourceHeader(data);
    if (hdr.len >= 4 && hdr[0] == 0x00 && hdr[1] == 0x00 && (hdr[2] == 0x01 || hdr[2] == 0x02) && hdr[3] == 0x00) {
        return "image/x-icon";
    }
    if (startsWith(hdr, "BM")) return "image/bmp";
    if (startsWith(hdr, "GIF87a") || startsWith(hdr, "GIF89a")) return "image/gif";
    if (hdr.len >= 14 && startsWith(hdr, "RIFF") && eqlBytes(hdr[8..14], "WEBPVP")) {
        return "image/webp";
    }
    if (startsWith(hdr, "\x89PNG\r\n\x1A\n")) return "image/png";
    if (hdr.len >= 3 && hdr[0] == 0xFF && hdr[1] == 0xD8 && hdr[2] == 0xFF) {
        return "image/jpeg";
    }
    return null;
}

/// WHATWG MIME Sniffing §6.2 Audio or video type pattern matching table.
pub fn sniffWhatwgAudioVideoMime(data: []const u8): ([]const u8)? {
    const hdr = resourceHeader(data);
    if (riffFormMatches(hdr, "AIFF")) return "audio/aiff";
    if (startsWith(hdr, "ID3") || matchesWhatwgMp3Header(hdr)) return "audio/mpeg";
    if (startsWith(hdr, "OggS\x00")) return "application/ogg";
    if (startsWith(hdr, "MThd\x00\x00\x00\x06")) return "audio/midi";
    if (riffFormMatches(hdr, "AVI ")) return "video/avi";
    if (riffFormMatches(hdr, "WAVE")) return "audio/wave";
    if (matchesWhatwgMp4(hdr)) return "video/mp4";
    if (matchesWhatwgWebm(hdr)) return "video/webm";
    return null;
}

/// WHATWG MIME Sniffing §6.3 Font type pattern matching table.
pub fn sniffFontMime(data: []const u8): ([]const u8)? {
    const hdr = resourceHeader(data);
    if (hdr.len >= 36 && hdr[34] == 'L' && hdr[35] == 'P') {
        return "application/vnd.ms-fontobject";
    }
    if (hdr.len >= 4 && hdr[0] == 0x00 && hdr[1] == 0x01 && hdr[2] == 0x00 && hdr[3] == 0x00) {
        return "font/ttf";
    }
    if (startsWith(hdr, "OTTO")) return "font/otf";
    if (startsWith(hdr, "ttcf")) return "font/collection";
    if (startsWith(hdr, "wOFF")) return "font/woff";
    if (startsWith(hdr, "wOF2")) return "font/woff2";
    return null;
}

/// WHATWG MIME Sniffing §6.4 Archive type pattern matching table.
pub fn sniffArchiveMime(data: []const u8): ([]const u8)? {
    const hdr = resourceHeader(data);
    if (hdr.len >= 3 && hdr[0] == 0x1F && hdr[1] == 0x8B && hdr[2] == 0x08) {
        return "application/x-gzip";
    }
    if (startsWith(hdr, "PK\x03\x04")) return "application/zip";
    if (startsWith(hdr, "Rar!\x1A\x07\x00")) return "application/x-rar-compressed";
    return null;
}

/// WHATWG MIME Sniffing §7.2 Rules for distinguishing if a resource is text or binary.
pub fn sniffTextOrBinary(data: []const u8): []const u8 {
    const hdr = resourceHeader(data);
    if (hdr.len >= 2 && ((hdr[0] == 0xFE && hdr[1] == 0xFF) || (hdr[0] == 0xFF && hdr[1] == 0xFE))) {
        return "text/plain";
    }
    if (hdr.len >= 3 && hdr[0] == 0xEF && hdr[1] == 0xBB && hdr[2] == 0xBF) {
        return "text/plain";
    }
    for (b of hdr) {
        if (isWhatwgBinaryDataByte(b)) {
            return "application/octet-stream";
        }
    }
    return "text/plain";
}

/// WHATWG MIME Sniffing §7.1 Rules for identifying an unknown MIME type.
pub fn sniffUnknownMimeType(data: []const u8, sniff_scriptable: bool): []const u8 {
    const hdr = resourceHeader(data);
    if (sniff_scriptable) {
        if (m := sniffScriptableMime(hdr)) return m;
    }
    if (m := sniffWhatwgImageMime(hdr)) return m;
    if (m := sniffWhatwgAudioVideoMime(hdr)) return m;
    if (m := sniffArchiveMime(hdr)) return m;
    return sniffTextOrBinary(hdr);
}

fn isUnknownSuppliedMime(ess: []const u8): bool {
    return std.mem.eql(u8, ess, "unknown/unknown")
        || std.mem.eql(u8, ess, "application/unknown")
        || std.mem.eql(u8, ess, "*/*");
}

fn isApacheBugPlainText(raw: []const u8): bool {
    return std.mem.eql(u8, raw, "text/plain")
        || std.mem.eql(u8, raw, "text/plain; charset=ISO-8859-1")
        || std.mem.eql(u8, raw, "text/plain; charset=iso-8859-1")
        || std.mem.eql(u8, raw, "text/plain; charset=UTF-8");
}

fn ownedFromSlice(alloc: std.mem.Allocator, s: []const u8): OwnedBytes ! WhatwgMimeError {
    return OwnedBytes.fromSlice(alloc, s) catch return WhatwgMimeError.OutOfMemory;
}

/// WHATWG MIME Sniffing §7 / §8 context-aware computed MIME type.
pub fn computedMimeType(
    alloc: std.mem.Allocator,
    supplied_content_type: ([]const u8)?,
    no_sniff: bool,
    context: MimeSniffingContext,
    data: []const u8,
): OwnedBytes ! WhatwgMimeError {
    const hdr = resourceHeader(data);
    let supplied_opt: OwnedBytes? = null;
    if (raw_ct := supplied_content_type) {
        supplied_opt = whatwgEssence(alloc, raw_ct);
    }
    defer {
        if (*s := supplied_opt) {
            s.deinit();
        }
    }
    const supplied: ([]const u8)? = if (s := supplied_opt) s.asSlice() else null;

    return switch (context) {
        .browsing => {
            if (sup := supplied) {
                if (whatwgIsXml(sup) || whatwgIsHtml(sup)) {
                    return ownedFromSlice(alloc, sup);
                }
                if (isUnknownSuppliedMime(sup)) {
                    return ownedFromSlice(alloc, sniffUnknownMimeType(hdr, !no_sniff));
                }
                if (no_sniff) {
                    return ownedFromSlice(alloc, sup);
                }
                if (raw_ct := supplied_content_type) {
                    if (isApacheBugPlainText(raw_ct)) {
                        return ownedFromSlice(alloc, sniffTextOrBinary(hdr));
                    }
                }
                if (whatwgIsImage(sup)) {
                    if (sniffed := sniffWhatwgImageMime(hdr)) {
                        return ownedFromSlice(alloc, sniffed);
                    }
                }
                if (whatwgIsAudioOrVideo(sup)) {
                    if (sniffed := sniffWhatwgAudioVideoMime(hdr)) {
                        return ownedFromSlice(alloc, sniffed);
                    }
                }
                return ownedFromSlice(alloc, sup);
            } else {
                return ownedFromSlice(alloc, sniffUnknownMimeType(hdr, !no_sniff));
            }
        },
        .image => {
            if (sup := supplied) {
                if (whatwgIsXml(sup)) return ownedFromSlice(alloc, sup);
            }
            if (sniffed := sniffWhatwgImageMime(hdr)) return ownedFromSlice(alloc, sniffed);
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            return ownedFromSlice(alloc, "application/octet-stream");
        },
        .audio_video => {
            if (sup := supplied) {
                if (whatwgIsXml(sup)) return ownedFromSlice(alloc, sup);
            }
            if (sniffed := sniffWhatwgAudioVideoMime(hdr)) return ownedFromSlice(alloc, sniffed);
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            return ownedFromSlice(alloc, "application/octet-stream");
        },
        .plugin => {
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            return ownedFromSlice(alloc, "application/octet-stream");
        },
        .style => {
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            if (no_sniff) return ownedFromSlice(alloc, "application/octet-stream");
            return ownedFromSlice(alloc, "text/css");
        },
        .script => {
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            return ownedFromSlice(alloc, "text/javascript");
        },
        .font => {
            if (sup := supplied) {
                if (whatwgIsXml(sup)) return ownedFromSlice(alloc, sup);
            }
            if (sniffed := sniffFontMime(hdr)) return ownedFromSlice(alloc, sniffed);
            if (sup := supplied) return ownedFromSlice(alloc, sup);
            return ownedFromSlice(alloc, "application/octet-stream");
        },
        .text_track => ownedFromSlice(alloc, "text/vtt"),
        .cache_manifest => ownedFromSlice(alloc, "text/cache-manifest"),
    };
}
