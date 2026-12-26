// Origin: /data/dev/capcode/src/opencode/core/mediaGenerate.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// Supplementary Origin: /data/dev/capcode/src/opencode/core/automationPushProject.cp & src/opencode/codemode/codemodeEngine.cp
// Pure-CP Strict-RAII Media Magic-Byte Sniffer, SVG XSS Guard, PNG/Image Dimension Parser,
// ICNS Frame Extractor & Content-Addressed Media Cache (cap:media/sniff).
// Zero `unsafe`, zero manual heap allocations (`OwnedBytes` / `ManagedVec` / `ManagedStringMap`).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

// ============================================================================
// 1. Constants, Errors & MediaKind Taxonomy
// ============================================================================

/// Default maximum payload byte size accepted by `MediaSniffStore` (16 MiB).
pub const DEFAULT_MAX_SNIFF_MEDIA_BYTES: usize = 16 * 1024 * 1024;

/// Maximum raster width/height side accepted when selecting embedded ICNS PNG frames.
pub const SNIFF_MAX_RASTER_SIDE: u32 = 16384;

pub err MediaSniffError {
    OutOfMemory,
    InvalidArgument,
    PayloadTooLarge,
    UnsupportedMediaType,
    UnsafeSvgPayload,
    BlobNotFound,
    InvalidImageHeader,
}

/// Detected media container/image/audio format from magic bytes or XML/SVG prologue.
pub enum SniffedMediaKind: u8 {
    Png = 0,
    Jpeg = 1,
    Webp = 2,
    Gif = 3,
    Svg = 4,
    Pdf = 5,
    Mp3 = 6,
    Wav = 7,
    Icns = 8,
    Unknown = 9,

    fn mimeType(): []const u8 {
        return switch (_) {
            SniffedMediaKind.Png => "image/png",
            SniffedMediaKind.Jpeg => "image/jpeg",
            SniffedMediaKind.Webp => "image/webp",
            SniffedMediaKind.Gif => "image/gif",
            SniffedMediaKind.Svg => "image/svg+xml",
            SniffedMediaKind.Pdf => "application/pdf",
            SniffedMediaKind.Mp3 => "audio/mpeg",
            SniffedMediaKind.Wav => "audio/wav",
            SniffedMediaKind.Icns => "image/icns",
            SniffedMediaKind.Unknown => "application/octet-stream",
        };
    }

    fn extension(): []const u8 {
        return switch (_) {
            SniffedMediaKind.Png => ".png",
            SniffedMediaKind.Jpeg => ".jpg",
            SniffedMediaKind.Webp => ".webp",
            SniffedMediaKind.Gif => ".gif",
            SniffedMediaKind.Svg => ".svg",
            SniffedMediaKind.Pdf => ".pdf",
            SniffedMediaKind.Mp3 => ".mp3",
            SniffedMediaKind.Wav => ".wav",
            SniffedMediaKind.Icns => ".icns",
            SniffedMediaKind.Unknown => ".bin",
        };
    }

    /// Returns true only for safe raster inline image types (excludes SVG/ICNS to prevent active script execution).
    fn isInlineImage(): bool {
        return switch (_) {
            SniffedMediaKind.Png,
            SniffedMediaKind.Jpeg,
            SniffedMediaKind.Gif,
            SniffedMediaKind.Webp => true,
            else => false,
        };
    }

    /// Safe HTTP `Content-Type` header value; forces `application/octet-stream` for non-inline formats such as SVG.
    fn responseContentType(): []const u8 {
        return if (_.isInlineImage()) _.mimeType() else "application/octet-stream";
    }
}

// ============================================================================
// 2. Internal ASCII & Binary Helpers
// ============================================================================

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0c;
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiIdentChar(c: u8): bool {
    return isAsciiAlpha(c) || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

fn toLowerAscii(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn startsWithIgnoreCaseAscii(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCaseAscii(haystack[0..prefix.len], prefix);
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn readU16BE(b: []const u8, off: usize): u32 {
    return (@as(u32, b[off]) << 8) | @as(u32, b[off + 1]);
}

fn readU16LE(b: []const u8, off: usize): u32 {
    return @as(u32, b[off]) | (@as(u32, b[off + 1]) << 8);
}

fn readU32BE(b: []const u8, off: usize): u32 {
    return (@as(u32, b[off]) << 24) |
        (@as(u32, b[off + 1]) << 16) |
        (@as(u32, b[off + 2]) << 8) |
        @as(u32, b[off + 3]);
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h *%= 0x100000001b3;
    }
    return h;
}

fn formatHexU64(val: u64, dst: *[16]u8) {
    const alphabet: []const u8 = "0123456789abcdef";
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const shift: u6 = @intCast((15 - i) * 4);
        dst.*[i] = alphabet[@as(usize, @intCast((val >> shift) & 0x0f))];
    }
}

fn isTagBoundary(bytes: []const u8, idx: usize): bool {
    if (idx >= bytes.len) return true;
    const c = bytes[idx];
    return isAsciiSpace(c) || c == '>' || c == '/';
}

// ============================================================================
// 3. Magic-Byte Sniffer & SVG Document Detection
// ============================================================================

/// Returns true if `bytes` begins with an SVG document root (`<svg`), skipping
/// optional UTF-8 BOM, whitespace, XML declarations, comments, and DOCTYPE headers.
pub fn isSvgDocument(bytes: []const u8): bool {
    let pos: usize = 0;
    if (bytes.len >= 3 && bytes[0] == 0xef && bytes[1] == 0xbb && bytes[2] == 0xbf) {
        pos = 3;
    }
    const scan_limit = if (bytes.len < 1024) bytes.len else 1024;
    while (pos < scan_limit) {
        while (pos < scan_limit && isAsciiSpace(bytes[pos])) : (pos += 1) {}
        if (pos >= scan_limit) return false;
        if (startsWithIgnoreCaseAscii(bytes[pos..scan_limit], "<?xml")) {
            const close_rel = std.mem.indexOf(u8, bytes[pos..scan_limit], "?>") orelse return false;
            pos += close_rel + 2;
            continue;
        }
        if (startsWithIgnoreCaseAscii(bytes[pos..scan_limit], "<!--")) {
            const close_rel = std.mem.indexOf(u8, bytes[pos..scan_limit], "-->") orelse return false;
            pos += close_rel + 3;
            continue;
        }
        if (startsWithIgnoreCaseAscii(bytes[pos..scan_limit], "<!doctype")) {
            const close_rel = std.mem.indexOfScalar(u8, bytes[pos..scan_limit], '>') orelse return false;
            pos += close_rel + 1;
            continue;
        }
        if (startsWithIgnoreCaseAscii(bytes[pos..scan_limit], "<svg")) {
            return isTagBoundary(bytes, pos + 4);
        }
        return false;
    }
    return false;
}

/// Magic-byte sniffer for PNG, JPEG, GIF, WebP, WAV, PDF, MP3, ICNS, and SVG.
pub fn sniffMediaKind(bytes: []const u8): SniffedMediaKind {
    if (bytes.len >= 8 &&
        bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4e && bytes[3] == 0x47 &&
        bytes[4] == 0x0d && bytes[5] == 0x0a && bytes[6] == 0x1a && bytes[7] == 0x0a)
    {
        return SniffedMediaKind.Png;
    }
    if (bytes.len >= 3 && bytes[0] == 0xff && bytes[1] == 0xd8 && bytes[2] == 0xff) {
        return SniffedMediaKind.Jpeg;
    }
    if (bytes.len >= 6 &&
        bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == '8' &&
        (bytes[4] == '7' || bytes[4] == '9') && bytes[5] == 'a')
    {
        return SniffedMediaKind.Gif;
    }
    if (bytes.len >= 12 &&
        bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F')
    {
        if (bytes[8] == 'W' && bytes[9] == 'E' && bytes[10] == 'B' && bytes[11] == 'P') {
            return SniffedMediaKind.Webp;
        }
        if (bytes[8] == 'W' && bytes[9] == 'A' && bytes[10] == 'V' && bytes[11] == 'E') {
            return SniffedMediaKind.Wav;
        }
    }
    if (bytes.len >= 5 &&
        bytes[0] == '%' && bytes[1] == 'P' && bytes[2] == 'D' && bytes[3] == 'F' && bytes[4] == '-')
    {
        return SniffedMediaKind.Pdf;
    }
    if (bytes.len >= 8 &&
        bytes[0] == 'i' && bytes[1] == 'c' && bytes[2] == 'n' && bytes[3] == 's' &&
        readU32BE(bytes, 4) >= 8)
    {
        return SniffedMediaKind.Icns;
    }
    if (bytes.len >= 3 && bytes[0] == 'I' && bytes[1] == 'D' && bytes[2] == '3') {
        return SniffedMediaKind.Mp3;
    }
    if (bytes.len >= 2 && bytes[0] == 0xff && (bytes[1] & 0xe0) == 0xe0 && (bytes[1] & 0x06) != 0) {
        return SniffedMediaKind.Mp3;
    }
    if (isSvgDocument(bytes)) {
        return SniffedMediaKind.Svg;
    }
    return SniffedMediaKind.Unknown;
}

// ============================================================================
// 4. SVG Active-Content / Script / Event-Handler Safety Inspector
// ============================================================================

/// Specific safety rule violated by an untrusted SVG payload.
pub enum SvgSafetyViolation: u8 {
    None = 0,
    ScriptTag = 1,
    EventHandlerAttr = 2,
    JavascriptUri = 3,
    ForeignObject = 4,
    DataHtmlUri = 5,
    EmbeddedObject = 6,
}

/// Inspection verdict returned by `inspectSvgSafety`.
pub struct SvgSafetyReport {
    pub safe: bool = true,
    pub violation: SvgSafetyViolation = SvgSafetyViolation.None,
    pub offset: usize = 0,
}

fn matchSchemeIgnoringControls(bytes: []const u8, start: usize, scheme: []const u8): bool {
    let p = start;
    let s_idx: usize = 0;
    while (p < bytes.len && s_idx < scheme.len) : (p += 1) {
        const c = bytes[p];
        if (c <= 0x20) continue;
        if (toLowerAscii(c) != scheme[s_idx]) return false;
        s_idx += 1;
    }
    return s_idx == scheme.len;
}

/// Scans an SVG document and rejects `<script>`, `<foreignObject>`, `<iframe/object/embed>`,
/// inline event-handler attributes (`on*=`), `javascript:`/`vbscript:` URIs, and `data:text/html` URIs.
pub fn inspectSvgSafety(bytes: []const u8): SvgSafetyReport {
    let i: usize = 0;
    let in_tag: bool = false;
    let quote: u8 = 0;

    while (i < bytes.len) {
        const c = bytes[i];

        if (!in_tag) {
            if (c == '<') {
                // Skip XML comments safely
                if (i + 4 <= bytes.len && std.mem.eql(u8, bytes[i .. i + 4], "<!--")) {
                    const close = std.mem.indexOf(u8, bytes[i + 4 ..], "-->") orelse return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.ScriptTag, offset: i };
                    i += 4 + close + 3;
                    continue;
                }
                if (startsWithIgnoreCaseAscii(bytes[i..], "<script") && isTagBoundary(bytes, i + 7)) {
                    return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.ScriptTag, offset: i };
                }
                if (startsWithIgnoreCaseAscii(bytes[i..], "<foreignobject") && isTagBoundary(bytes, i + 14)) {
                    return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.ForeignObject, offset: i };
                }
                if ((startsWithIgnoreCaseAscii(bytes[i..], "<iframe") && isTagBoundary(bytes, i + 7)) ||
                    (startsWithIgnoreCaseAscii(bytes[i..], "<object") && isTagBoundary(bytes, i + 7)) ||
                    (startsWithIgnoreCaseAscii(bytes[i..], "<embed") && isTagBoundary(bytes, i + 6)))
                {
                    return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.EmbeddedObject, offset: i };
                }
                in_tag = true;
                quote = 0;
            }
            i += 1;
            continue;
        }

        // Inside an opening/closing tag
        if (quote != 0) {
            if (c == quote) {
                quote = 0;
                i += 1;
                continue;
            }
            if (toLowerAscii(c) == 'j' && matchSchemeIgnoringControls(bytes, i, "javascript:")) {
                return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.JavascriptUri, offset: i };
            }
            if (toLowerAscii(c) == 'v' && matchSchemeIgnoringControls(bytes, i, "vbscript:")) {
                return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.JavascriptUri, offset: i };
            }
            if (toLowerAscii(c) == 'd' &&
                (matchSchemeIgnoringControls(bytes, i, "data:text/html") ||
                    matchSchemeIgnoringControls(bytes, i, "data:application/xhtml")))
            {
                return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.DataHtmlUri, offset: i };
            }
            i += 1;
            continue;
        }

        if (c == '"' || c == '\'') {
            quote = c;
            i += 1;
            continue;
        }
        if (c == '>') {
            in_tag = false;
            i += 1;
            continue;
        }

        // Detect inline event-handler attributes (`on<ident> =`) preceded by whitespace or `/`
        if ((c == 'o' || c == 'O') && i > 0 && (isAsciiSpace(bytes[i - 1]) || bytes[i - 1] == '/')) {
            if (i + 2 < bytes.len && (bytes[i + 1] == 'n' || bytes[i + 1] == 'N') && isAsciiAlpha(bytes[i + 2])) {
                let p = i + 2;
                while (p < bytes.len && isAsciiIdentChar(bytes[p])) : (p += 1) {}
                while (p < bytes.len && isAsciiSpace(bytes[p])) : (p += 1) {}
                if (p < bytes.len && bytes[p] == '=') {
                    return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.EventHandlerAttr, offset: i };
                }
            }
        }

        // Also catch unquoted attribute URI schemes
        if (toLowerAscii(c) == 'j' && matchSchemeIgnoringControls(bytes, i, "javascript:")) {
            return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.JavascriptUri, offset: i };
        }
        if (toLowerAscii(c) == 'v' && matchSchemeIgnoringControls(bytes, i, "vbscript:")) {
            return SvgSafetyReport { safe: false, violation: SvgSafetyViolation.JavascriptUri, offset: i };
        }

        i += 1;
    }

    return SvgSafetyReport { safe: true, violation: SvgSafetyViolation.None, offset: 0 };
}

/// Returns true iff `bytes` passes all SVG active-content / script / event-handler safety checks.
pub fn isSafeSvg(bytes: []const u8): bool {
    return inspectSvgSafety(bytes).safe;
}

/// Sniffs media type and enforces SVG safety rejection + non-unknown validation.
pub fn sniffSafeMediaKind(bytes: []const u8): SniffedMediaKind ! MediaSniffError {
    if (bytes.len == 0) return MediaSniffError.InvalidArgument;
    const kind = sniffMediaKind(bytes);
    if (kind == SniffedMediaKind.Unknown) return MediaSniffError.UnsupportedMediaType;
    if (kind == SniffedMediaKind.Svg && !isSafeSvg(bytes)) {
        return MediaSniffError.UnsafeSvgPayload;
    }
    return kind;
}

// ============================================================================
// 5. PNG Dimensions, Multi-Format Image Header Parser & ICNS Frame Extractor
// ============================================================================

/// Width and height decoded from a PNG `IHDR` chunk.
pub struct PngDimensions {
    pub width: u32 = 0,
    pub height: u32 = 0,
}

/// Decoded image format and pixel dimensions for PNG, GIF, WebP, or JPEG.
pub struct SniffedImageDims {
    pub kind: SniffedMediaKind = SniffedMediaKind.Unknown,
    pub width: u32 = 0,
    pub height: u32 = 0,
}

/// Parses width and height from a PNG `IHDR` chunk (validates 8-byte PNG signature & non-zero dims).
pub fn parsePngDimensions(bytes: []const u8): PngDimensions? {
    if (bytes.len < 24) return null;
    if (bytes[0] != 0x89 || bytes[1] != 0x50 || bytes[2] != 0x4e || bytes[3] != 0x47 ||
        bytes[4] != 0x0d || bytes[5] != 0x0a || bytes[6] != 0x1a || bytes[7] != 0x0a)
    {
        return null;
    }
    if (!std.mem.eql(u8, bytes[12..16], "IHDR")) return null;
    const w = readU32BE(bytes, 16);
    const h = readU32BE(bytes, 20);
    if (w == 0 || h == 0) return null;
    return PngDimensions { width: w, height: h };
}

/// Parses binary headers for PNG (IHDR), GIF (LSD), WebP (VP8X/VP8/VP8L), and JPEG (SOF0/SOF1/SOF2).
pub fn detectImageDimensions(bytes: []const u8): SniffedImageDims? {
    if (png := parsePngDimensions(bytes)) {
        return SniffedImageDims { kind: SniffedMediaKind.Png, width: png.width, height: png.height };
    }
    if (bytes.len >= 10 &&
        bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == '8' &&
        (bytes[4] == '7' || bytes[4] == '9') && bytes[5] == 'a')
    {
        const w = readU16LE(bytes, 6);
        const h = readU16LE(bytes, 8);
        if (w == 0 || h == 0) return null;
        return SniffedImageDims { kind: SniffedMediaKind.Gif, width: w, height: h };
    }
    if (bytes.len >= 30 &&
        bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F' &&
        bytes[8] == 'W' && bytes[9] == 'E' && bytes[10] == 'B' && bytes[11] == 'P')
    {
        if (bytes[12] == 'V' && bytes[13] == 'P' && bytes[14] == '8' && bytes[15] == 'X') {
            const w = (@as(u32, bytes[24]) | (@as(u32, bytes[25]) << 8) | (@as(u32, bytes[26]) << 16)) + 1;
            const h = (@as(u32, bytes[27]) | (@as(u32, bytes[28]) << 8) | (@as(u32, bytes[29]) << 16)) + 1;
            return SniffedImageDims { kind: SniffedMediaKind.Webp, width: w, height: h };
        }
        if (bytes[12] == 'V' && bytes[13] == 'P' && bytes[14] == '8' && bytes[15] == ' ') {
            const w = readU16LE(bytes, 26) & 0x3fff;
            const h = readU16LE(bytes, 28) & 0x3fff;
            if (w == 0 || h == 0) return null;
            return SniffedImageDims { kind: SniffedMediaKind.Webp, width: w, height: h };
        }
        if (bytes[12] == 'V' && bytes[13] == 'P' && bytes[14] == '8' && bytes[15] == 'L' && bytes.len >= 25 && bytes[20] == 0x2f) {
            const b0: u32 = bytes[21];
            const b1: u32 = bytes[22];
            const b2: u32 = bytes[23];
            const b3: u32 = bytes[24];
            const w = (b0 | ((b1 & 0x3f) << 8)) + 1;
            const h = (((b1 >> 6) | (b2 << 2) | ((b3 & 0x0f) << 10))) + 1;
            return SniffedImageDims { kind: SniffedMediaKind.Webp, width: w, height: h };
        }
    }
    if (bytes.len >= 4 && bytes[0] == 0xff && bytes[1] == 0xd8) {
        let pos: usize = 2;
        while (pos + 4 < bytes.len) {
            if (bytes[pos] != 0xff) break;
            while (pos < bytes.len && bytes[pos] == 0xff) : (pos += 1) {}
            if (pos >= bytes.len) break;
            const marker = bytes[pos];
            pos += 1;
            if (marker == 0xd9 || marker == 0xda) break;
            if (marker == 0x01 || (marker >= 0xd0 && marker <= 0xd8)) continue;
            if (pos + 2 > bytes.len) break;
            const seg_len: usize = @as(usize, readU16BE(bytes, pos));
            if (seg_len < 2 || pos + seg_len > bytes.len) break;
            if ((marker == 0xc0 || marker == 0xc1 || marker == 0xc2) && pos + 7 <= bytes.len) {
                const h = readU16BE(bytes, pos + 3);
                const w = readU16BE(bytes, pos + 5);
                if (w == 0 || h == 0) return null;
                return SniffedImageDims { kind: SniffedMediaKind.Jpeg, width: w, height: h };
            }
            pos += seg_len;
        }
    }
    return null;
}

/// Zero-copy view of a single frame inside an Apple ICNS container.
pub struct IcnsFrame {
    pub tag: [4]u8 = [0; 4],
    pub payload: []const u8 = "",
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub is_png: bool = false,

    pub fn tagSlice(): []const u8 {
        return _.tag[0..4];
    }
}

/// Zero-allocation iterator over all frames inside an Apple ICNS container.
pub struct IcnsFrameIter {
    bytes: []const u8 = "",
    offset: usize = 0,
    end: usize = 0,

    pub static fn init(bytes: []const u8): IcnsFrameIter {
        if (bytes.len < 8 || !std.mem.eql(u8, bytes[0..4], "icns")) {
            return IcnsFrameIter { bytes: bytes, offset: 0, end: 0 };
        }
        const declared = readU32BE(bytes, 4);
        if (declared < 8) {
            return IcnsFrameIter { bytes: bytes, offset: 0, end: 0 };
        }
        const limit: usize = if (@as(usize, declared) < bytes.len) @as(usize, declared) else bytes.len;
        return IcnsFrameIter { bytes: bytes, offset: 8, end: limit };
    }

    pub fn next(*_): IcnsFrame? {
        if (_.offset + 8 > _.end) return null;
        const length: usize = @as(usize, readU32BE(_.bytes, _.offset + 4));
        if (length < 8 || _.offset + length > _.end) {
            _.offset = _.end;
            return null;
        }
        let tag_arr: [4]u8 = [0; 4];
        tag_arr[0] = _.bytes[_.offset];
        tag_arr[1] = _.bytes[_.offset + 1];
        tag_arr[2] = _.bytes[_.offset + 2];
        tag_arr[3] = _.bytes[_.offset + 3];
        const payload = _.bytes[_.offset + 8 .. _.offset + length];
        _.offset += length;

        if (dims := parsePngDimensions(payload)) {
            return IcnsFrame {
                tag: tag_arr,
                payload: payload,
                width: dims.width,
                height: dims.height,
                is_png: true,
            };
        }
        return IcnsFrame {
            tag: tag_arr,
            payload: payload,
            width: 0,
            height: 0,
            is_png: false,
        };
    }
}

/// Extracts the best embedded PNG payload slice from an Apple ICNS container.
/// Honors priority order (`ic07`, `ic13`, `ic08`, `ic12`, `ic14`, `ic09`, `ic11`, `ic10`),
/// bounds dimensions to `SNIFF_MAX_RASTER_SIDE`, and fits within `max_data_url_bytes` when non-zero.
pub fn extractIcnsPng(bytes: []const u8, max_data_url_bytes: usize): ([]const u8)? {
    let it = IcnsFrameIter.init(bytes);
    if (it.end == 0) return null;

    let order: [8][]const u8 = [""; 8];
    order[0] = "ic07";
    order[1] = "ic13";
    order[2] = "ic08";
    order[3] = "ic12";
    order[4] = "ic14";
    order[5] = "ic09";
    order[6] = "ic11";
    order[7] = "ic10";

    let matched: [8]([]const u8)? = [null; 8];
    let first_any: ([]const u8)? = null;

    while (frame := it.next()) {
        if (!frame.is_png) continue;
        if (frame.width > SNIFF_MAX_RASTER_SIDE || frame.height > SNIFF_MAX_RASTER_SIDE) continue;
        if (first_any == null) first_any = frame.payload;
        let k: usize = 0;
        while (k < 8) : (k += 1) {
            if (matched[k] == null && std.mem.eql(u8, frame.tagSlice(), order[k])) {
                matched[k] = frame.payload;
            }
        }
    }

    const prefix_len: usize = "data:image/png;base64,".len;
    const enforce_budget: bool = max_data_url_bytes > 0;
    const max_raw: usize = if (max_data_url_bytes > prefix_len) ((max_data_url_bytes - prefix_len) * 3) / 4 else 0;

    let first_ordered: ([]const u8)? = null;
    let j: usize = 0;
    while (j < 8) : (j += 1) {
        if (p := matched[j]) {
            if (first_ordered == null) first_ordered = p;
            if (!enforce_budget || p.len <= max_raw) return p;
        }
    }
    return first_ordered orelse first_any;
}

// ============================================================================
// 6. HTTP `If-None-Match` Helper & Content-Addressed MediaSniffStore
// ============================================================================

/// Evaluates HTTP `If-None-Match` against a quoted ETag (supports `*` and weak `W/` prefixes).
pub fn matchesIfNoneMatch(if_none_match: []const u8, etag: []const u8): bool {
    if (if_none_match.len == 0 || etag.len == 0) return false;
    let pos: usize = 0;
    while (pos <= if_none_match.len) {
        const comma = std.mem.indexOfScalarPos(u8, if_none_match, pos, ',') orelse if_none_match.len;
        let tag = trimAscii(if_none_match[pos..comma]);
        if (std.mem.eql(u8, tag, "*")) return true;
        if (tag.len >= 2 && (tag[0] == 'W' || tag[0] == 'w') && tag[1] == '/') tag = tag[2..];
        if (std.mem.eql(u8, tag, etag)) return true;
        if (comma == if_none_match.len) break;
        pos = comma + 1;
    }
    return false;
}

/// Content-addressed metadata record returned by `MediaSniffStore`.
pub struct SniffedBlobMeta {
    pub hash_hex: [16]u8 = [0; 16],
    pub hash_u64: u64 = 0,
    pub kind: SniffedMediaKind = SniffedMediaKind.Unknown,
    pub byte_len: usize = 0,
    pub ref_count: u32 = 0,
    pub created_at_ms: i64 = 0,
    pub deduplicated: bool = false,

    pub fn hashSlice(): []const u8 {
        return _.hash_hex[0..16];
    }

    pub fn formatEtag(dst: []u8): []const u8 {
        if (dst.len < 18) return "";
        dst[0] = '"';
        @memcpy(dst[1..17], _.hash_hex[0..16]);
        dst[17] = '"';
        return dst[0..18];
    }
}

/// Internal RAII blob entry holding metadata and owned payload bytes.
pub struct SniffedBlobRecord {
    pub meta: SniffedBlobMeta,
    pub data: OwnedBytes,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.data.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

fn freeSniffedBlobVec(vec: *ManagedVec<SniffedBlobRecord>) {
    let i: usize = 0;
    while (i < vec.length()) : (i += 1) {
        if (rec := vec.atMut(i)) rec.deinit();
    }
    vec.deinit();
}

/// Strict-RAII content-hash deduplicated media blob store with magic-byte sniffing and SVG safety rejection.
pub struct MediaSniffStore {
    alloc: std.mem.Allocator,
    max_bytes: usize,
    blobs: ManagedVec<SniffedBlobRecord>,
    hash_index: ManagedStringMap<usize>,
    total_bytes: usize = 0,
    dedup_hits: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, max_bytes: usize): MediaSniffStore {
        return MediaSniffStore {
            alloc: alloc,
            max_bytes: if (max_bytes == 0) DEFAULT_MAX_SNIFF_MEDIA_BYTES else max_bytes,
            blobs: ManagedVec<SniffedBlobRecord>.init(alloc),
            hash_index: ManagedStringMap<usize>.init(alloc),
            total_bytes: 0,
            dedup_hits: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            freeSniffedBlobVec(*_.blobs);
            _.hash_index.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn maxBytes(): usize { return _.max_bytes; }
    pub fn blobCount(): usize { return _.blobs.length(); }
    pub fn totalBytes(): usize { return _.total_bytes; }
    pub fn dedupHits(): u64 { return _.dedup_hits; }

    /// Sniffs magic bytes, enforces max-byte guard & SVG XSS rejection, and stores deduplicated media.
    pub fn put(*_, payload: []const u8, now_ms: i64): SniffedBlobMeta ! MediaSniffError {
        if (payload.len == 0) return MediaSniffError.InvalidArgument;
        if (payload.len > _.max_bytes) return MediaSniffError.PayloadTooLarge;
        const kind = sniffSafeMediaKind(payload)?;

        const hash_u64 = fnv1a64(payload);
        let hex: [16]u8 = [0; 16];
        formatHexU64(hash_u64, *hex);

        if (idx_ptr := _.hash_index.getPtr(hex[0..16])) {
            if (existing := _.blobs.atMut(idx_ptr.*)) {
                existing.meta.ref_count += 1;
                _.dedup_hits += 1;
                let res = existing.meta;
                res.deduplicated = true;
                return res;
            }
        }

        const meta = SniffedBlobMeta {
            hash_hex: hex,
            hash_u64: hash_u64,
            kind: kind,
            byte_len: payload.len,
            ref_count: 1,
            created_at_ms: now_ms,
            deduplicated: false,
        };
        _.blobs.reserve(1) catch return MediaSniffError.OutOfMemory;
        const owned = OwnedBytes.fromSlice(_.alloc, payload) catch return MediaSniffError.OutOfMemory;
        let rec = SniffedBlobRecord { meta: meta, data: owned, active: true };
        const new_idx = _.blobs.length();
        _.blobs.push(move rec) catch return MediaSniffError.OutOfMemory;
        _.hash_index.put(hex[0..16], new_idx) catch return MediaSniffError.OutOfMemory;
        _.total_bytes += payload.len;
        return meta;
    }

    pub fn getMeta(*_, hash_hex: []const u8): SniffedBlobMeta? {
        const idx_ptr = _.hash_index.getPtr(hash_hex) orelse return null;
        const rec = _.blobs.atMut(idx_ptr.*) orelse return null;
        return rec.meta;
    }

    pub fn getBytes(*_, hash_hex: []const u8): ([]const u8)? {
        const idx_ptr = _.hash_index.getPtr(hash_hex) orelse return null;
        const rec = _.blobs.atMut(idx_ptr.*) orelse return null;
        return rec.data.asSlice();
    }

    pub fn checkNotModified(*_, hash_hex: []const u8, if_none_match: []const u8): bool ! MediaSniffError {
        const meta = _.getMeta(hash_hex) orelse return MediaSniffError.BlobNotFound;
        let etag_buf: [20]u8 = [0; 20];
        return matchesIfNoneMatch(if_none_match, meta.formatEtag(etag_buf[0..]));
    }

    pub fn releaseRef(*_, hash_hex: []const u8): u32 ! MediaSniffError {
        const idx_ptr = _.hash_index.getPtr(hash_hex) orelse return MediaSniffError.BlobNotFound;
        let rec = _.blobs.atMut(idx_ptr.*) orelse return MediaSniffError.BlobNotFound;
        if (rec.meta.ref_count > 0) rec.meta.ref_count -= 1;
        return rec.meta.ref_count;
    }

    /// Reclaims all blobs with `ref_count == 0` and rebuilds the hash index.
    pub fn pruneUnreferenced(*_): usize ! MediaSniffError {
        let kept = ManagedVec<SniffedBlobRecord>.init(_.alloc);
        let new_index = ManagedStringMap<usize>.init(_.alloc);
        let removed: usize = 0;
        let new_total: usize = 0;

        let i: usize = 0;
        while (i < _.blobs.length()) : (i += 1) {
            if (rec := _.blobs.atMut(i)) {
                if (rec.meta.ref_count == 0) {
                    rec.deinit();
                    removed += 1;
                } else {
                    kept.reserve(1) catch {
                        freeSniffedBlobVec(*kept);
                        new_index.deinit();
                        return MediaSniffError.OutOfMemory;
                    };
                    const copy_bytes = OwnedBytes.fromSlice(_.alloc, rec.data.asSlice()) catch {
                        freeSniffedBlobVec(*kept);
                        new_index.deinit();
                        return MediaSniffError.OutOfMemory;
                    };
                    let moved_rec = SniffedBlobRecord { meta: rec.meta, data: copy_bytes, active: true };
                    const new_idx = kept.length();
                    kept.push(move moved_rec) catch {
                        freeSniffedBlobVec(*kept);
                        new_index.deinit();
                        return MediaSniffError.OutOfMemory;
                    };
                    new_index.put(rec.meta.hashSlice(), new_idx) catch {
                        freeSniffedBlobVec(*kept);
                        new_index.deinit();
                        return MediaSniffError.OutOfMemory;
                    };
                    new_total += rec.meta.byte_len;
                    rec.deinit();
                }
            }
        }
        _.blobs.deinit();
        _.hash_index.deinit();
        _.blobs = kept;
        _.hash_index = new_index;
        _.total_bytes = new_total;
        return removed;
    }
}
