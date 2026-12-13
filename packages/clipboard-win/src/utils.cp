// clipboard_win::utils — UTF-8/UTF-16LE codecs, CF_HDROP DROPFILES codec, and BMP/DIB header helpers
const std = @import("std");
import { ClipboardError } from "./types.cp";

/// Encode a UTF-8 string into NUL-terminated UTF-16LE bytes (Windows `CF_UNICODETEXT` wire format).
pub fn utf8ToUtf16LeBytes(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let view = std.unicode.Utf8View.init(text) catch return ClipboardError.InvalidUtf8;
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (cp <= 0xFFFF) {
            const u: u16 = @intCast(cp);
            try out.append(allocator, @intCast(u & 0xFF));
            try out.append(allocator, @intCast((u >> 8) & 0xFF));
        } else {
            const adj = cp - 0x10000;
            const hi: u16 = @intCast(0xD800 + (adj >> 10));
            const lo: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            try out.append(allocator, @intCast(hi & 0xFF));
            try out.append(allocator, @intCast((hi >> 8) & 0xFF));
            try out.append(allocator, @intCast(lo & 0xFF));
            try out.append(allocator, @intCast((lo >> 8) & 0xFF));
        }
    }
    // Trailing UTF-16 NUL terminator
    try out.append(allocator, 0);
    try out.append(allocator, 0);
    return try out.toOwnedSlice(allocator);
}

/// Decode a UTF-16LE byte slice (stopping at the first NUL code unit) into UTF-8.
pub fn utf16LeBytesToUtf8(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    if ((bytes.len % 2) != 0) return ClipboardError.InvalidUtf16;
    const unit_count = bytes.len / 2;

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < unit_count) {
        const u: u16 = @as(u16, bytes[i * 2]) | (@as(u16, bytes[i * 2 + 1]) << 8);
        if (u == 0) break;

        let cp: u21 = 0;
        if (u >= 0xD800 and u <= 0xDBFF and i + 1 < unit_count) {
            const lo: u16 = @as(u16, bytes[(i + 1) * 2]) | (@as(u16, bytes[(i + 1) * 2 + 1]) << 8);
            if (lo >= 0xDC00 and lo <= 0xDFFF) {
                cp = 0x10000 + ((@as(u21, u - 0xD800) << 10) | @as(u21, lo - 0xDC00));
                i += 2;
            } else {
                cp = 0xFFFD;
                i += 1;
            }
        } else if (u >= 0xDC00 and u <= 0xDFFF) {
            cp = 0xFFFD;
            i += 1;
        } else {
            cp = @intCast(u);
            i += 1;
        }

        let enc: [4]u8 = std.mem.zeroes([4]u8);
        const n = std.unicode.utf8Encode(cp, &enc) catch 0;
        if (n > 0) try out.appendSlice(allocator, enc[0..n]);
    }
    return try out.toOwnedSlice(allocator);
}

/// Win32 `DROPFILES` header size (20 bytes: pFiles=u32, pt.x=i32, pt.y=i32, fNC=u32, fWide=u32).
pub const DROPFILES_HEADER_SIZE: usize = 20;

/// Encode a slice of file paths into a Windows `CF_HDROP` (`DROPFILES` + double-NUL UTF-16LE) payload.
pub fn encodeDropFiles(allocator: std.mem.Allocator, paths: []const []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let hdr: [DROPFILES_HEADER_SIZE]u8 = std.mem.zeroes([DROPFILES_HEADER_SIZE]u8);
    std.mem.writeInt(u32, hdr[0..4], @intCast(DROPFILES_HEADER_SIZE), .little);
    // fWide = 1 (UTF-16LE paths)
    std.mem.writeInt(u32, hdr[16..20], 1, .little);
    try out.appendSlice(allocator, &hdr);

    for (p of paths) {
        const w = try utf8ToUtf16LeBytes(allocator, p);
        defer allocator.free(w);
        try out.appendSlice(allocator, w);
    }
    // Final extra NUL terminating the double-NUL list
    try out.append(allocator, 0);
    try out.append(allocator, 0);
    return try out.toOwnedSlice(allocator);
}

/// Decode a Windows `CF_HDROP` (`DROPFILES`) payload into an owned list of UTF-8 file paths.
pub fn decodeDropFiles(allocator: std.mem.Allocator, payload: []const u8): ![][]u8 {
    if (payload.len < DROPFILES_HEADER_SIZE) return ClipboardError.InvalidDropFiles;
    const p_files = @as(usize, std.mem.readInt(u32, payload[0..4], .little));
    const f_wide = std.mem.readInt(u32, payload[16..20], .little);
    if (p_files > payload.len) return ClipboardError.InvalidDropFiles;

    let list: std.ArrayList([]u8) = .empty;
    errdefer {
        for (item of list.items) allocator.free(item);
        list.deinit(allocator);
    }

    const body = payload[p_files..];
    if (f_wide != 0) {
        let pos: usize = 0;
        while (pos + 1 < body.len) {
            const unit0: u16 = @as(u16, body[pos]) | (@as(u16, body[pos + 1]) << 8);
            if (unit0 == 0) break;
            let end = pos;
            while (end + 1 < body.len) : (end += 2) {
                const u: u16 = @as(u16, body[end]) | (@as(u16, body[end + 1]) << 8);
                if (u == 0) break;
            }
            const decoded = try utf16LeBytesToUtf8(allocator, body[pos..end]);
            try list.append(allocator, decoded);
            pos = end + 2;
        }
    } else {
        let pos: usize = 0;
        while (pos < body.len and body[pos] != 0) {
            let end = pos;
            while (end < body.len and body[end] != 0) : (end += 1) {}
            try list.append(allocator, try allocator.dupe(u8, body[pos..end]));
            pos = end + 1;
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Size of a Windows `BITMAPFILEHEADER` (14 bytes: `"BM"`, file size, reserved, pixel offset).
pub const BITMAP_FILE_HEADER_SIZE: usize = 14;
/// Minimum size of a Windows `BITMAPINFOHEADER` (40 bytes).
pub const BITMAP_INFO_HEADER_MIN_SIZE: usize = 40;

/// Wrap a raw `CF_DIB` payload with a 14-byte `BITMAPFILEHEADER` to produce a standalone `.bmp` file buffer.
pub fn dibToBmp(allocator: std.mem.Allocator, dib: []const u8): ![]u8 {
    if (dib.len < BITMAP_INFO_HEADER_MIN_SIZE) return ClipboardError.InvalidBitmapHeader;
    const header_size = @as(usize, std.mem.readInt(u32, dib[0..4], .little));
    if (header_size < BITMAP_INFO_HEADER_MIN_SIZE or header_size > dib.len) return ClipboardError.InvalidBitmapHeader;

    const total_size = BITMAP_FILE_HEADER_SIZE + dib.len;
    const pixel_offset = BITMAP_FILE_HEADER_SIZE + header_size;

    let out = try allocator.alloc(u8, total_size);
    out[0] = 'B';
    out[1] = 'M';
    std.mem.writeInt(u32, out[2..6], @intCast(total_size), .little);
    std.mem.writeInt(u32, out[6..10], 0, .little);
    std.mem.writeInt(u32, out[10..14], @intCast(pixel_offset), .little);
    @memcpy(out[BITMAP_FILE_HEADER_SIZE..], dib);
    return out;
}

/// Strip a 14-byte `BITMAPFILEHEADER` (`"BM"`) from a `.bmp` buffer to extract the raw `CF_DIB` payload.
pub fn bmpToDib(allocator: std.mem.Allocator, bmp: []const u8): ![]u8 {
    if (bmp.len < BITMAP_FILE_HEADER_SIZE + BITMAP_INFO_HEADER_MIN_SIZE) return ClipboardError.InvalidBitmapHeader;
    if (bmp[0] != 'B' or bmp[1] != 'M') return ClipboardError.InvalidBitmapHeader;
    return try allocator.dupe(u8, bmp[BITMAP_FILE_HEADER_SIZE..]);
}

/// Normalize LF (`\n`) to CRLF (`\r\n`) for Windows clipboard text interoperability.
pub fn normalizeToCrlf(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n' and (i == 0 or text[i - 1] != '\r')) {
            try out.append(allocator, '\r');
        }
        try out.append(allocator, text[i]);
    }
    return try out.toOwnedSlice(allocator);
}
