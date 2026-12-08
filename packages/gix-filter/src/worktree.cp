// Working-tree-encoding filter: bidirectional UTF-8 <-> UTF-16/UTF-32/Latin-1/UTF-8-BOM conversion.
// Mirrors crates.io/gix-filter/src/worktree/{mod,encoding,encode_to_git,encode_to_worktree}.rs.

const std = @import("std");
import { isValidUtf8 } from "cap:utf8";

/// Supported Git `working-tree-encoding` codecs.
pub enum WorktreeEncoding: u8 {
    utf8,
    utf8_bom,
    utf16_le,
    utf16_be,
    utf16_le_bom,
    utf16_be_bom,
    utf32_le,
    utf32_be,
    latin1,
    ascii,

    /// Parse a Git `working-tree-encoding` attribute value (case-insensitive).
    pub static fn parse(enc_name: []const u8): WorktreeEncoding? {
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-8") || std.ascii.eqlIgnoreCase(enc_name, "utf8")) return WorktreeEncoding.utf8;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-8-bom") || std.ascii.eqlIgnoreCase(enc_name, "utf8-bom")) return WorktreeEncoding.utf8_bom;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-16le") || std.ascii.eqlIgnoreCase(enc_name, "utf-16-le")) return WorktreeEncoding.utf16_le;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-16be") || std.ascii.eqlIgnoreCase(enc_name, "utf-16-be")) return WorktreeEncoding.utf16_be;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-16") || std.ascii.eqlIgnoreCase(enc_name, "utf-16le-bom")) return WorktreeEncoding.utf16_le_bom;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-16be-bom")) return WorktreeEncoding.utf16_be_bom;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-32le") || std.ascii.eqlIgnoreCase(enc_name, "utf-32-le")) return WorktreeEncoding.utf32_le;
        if (std.ascii.eqlIgnoreCase(enc_name, "utf-32be") || std.ascii.eqlIgnoreCase(enc_name, "utf-32-be") || std.ascii.eqlIgnoreCase(enc_name, "utf-32")) return WorktreeEncoding.utf32_be;
        if (std.ascii.eqlIgnoreCase(enc_name, "iso-8859-1") || std.ascii.eqlIgnoreCase(enc_name, "latin1") || std.ascii.eqlIgnoreCase(enc_name, "latin-1")) return WorktreeEncoding.latin1;
        if (std.ascii.eqlIgnoreCase(enc_name, "ascii") || std.ascii.eqlIgnoreCase(enc_name, "us-ascii")) return WorktreeEncoding.ascii;
        return null;
    }

    pub fn asName(): []const u8 {
        return switch (_) {
            .utf8 => "UTF-8",
            .utf8_bom => "UTF-8-BOM",
            .utf16_le => "UTF-16LE",
            .utf16_be => "UTF-16BE",
            .utf16_le_bom => "UTF-16LE-BOM",
            .utf16_be_bom => "UTF-16BE-BOM",
            .utf32_le => "UTF-32LE",
            .utf32_be => "UTF-32BE",
            .latin1 => "ISO-8859-1",
            .ascii => "ASCII",
        };
    }

    pub fn hasBom(): bool {
        return switch (_) {
            .utf8_bom, .utf16_le_bom, .utf16_be_bom => true,
            else => false,
        };
    }
}

/// Errors returned by working-tree-encoding conversions.
pub const WorktreeEncodingError = error {
    InvalidInputEncoding,
    MissingBom,
    UnexpectedBom,
    UnencodableCodepoint,
    RoundTripMismatch,
    OutOfMemory,
};

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): !void {
    let tmp: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &tmp) catch return error.InvalidInputEncoding;
    try out.appendSlice(alloc, tmp[0..n]);
}

/// Decode `src` from `encoding` into canonical Git UTF-8 (no BOM), writing into `buf`.
pub fn encodeToGit(
    alloc: std.mem.Allocator,
    src: []const u8,
    encoding: WorktreeEncoding,
    check_roundtrip: bool,
    buf: *std.ArrayListUnmanaged(u8),
): !void {
    buf.clearRetainingCapacity();

    switch (encoding) {
        .utf8 => {
            if (!isValidUtf8(src)) return error.InvalidInputEncoding;
            try buf.appendSlice(alloc, src);
        },
        .utf8_bom => {
            if (src.len < 3 || src[0] != 0xEF || src[1] != 0xBB || src[2] != 0xBF) {
                return error.MissingBom;
            }
            const body = src[3..];
            if (!isValidUtf8(body)) return error.InvalidInputEncoding;
            try buf.appendSlice(alloc, body);
        },
        .ascii => {
            for (b of src) {
                if (b >= 0x80) return error.InvalidInputEncoding;
            }
            try buf.appendSlice(alloc, src);
        },
        .latin1 => {
            for (b of src) {
                try appendUtf8Codepoint(alloc, buf, @as(u21, b));
            }
        },
        .utf16_le, .utf16_le_bom, .utf16_be, .utf16_be_bom => {
            const is_le = (encoding == WorktreeEncoding.utf16_le || encoding == WorktreeEncoding.utf16_le_bom);
            const expect_bom = (encoding == WorktreeEncoding.utf16_le_bom || encoding == WorktreeEncoding.utf16_be_bom);
            if (src.len % 2 != 0) return error.InvalidInputEncoding;

            let start: usize = 0;
            if (expect_bom) {
                if (src.len < 2) return error.MissingBom;
                if (is_le && !(src[0] == 0xFF && src[1] == 0xFE)) return error.MissingBom;
                if (!is_le && !(src[0] == 0xFE && src[1] == 0xFF)) return error.MissingBom;
                start = 2;
            } else if (src.len >= 2) {
                if ((is_le && src[0] == 0xFF && src[1] == 0xFE) || (!is_le && src[0] == 0xFE && src[1] == 0xFF)) {
                    return error.UnexpectedBom;
                }
            }

            let i: usize = start;
            while (i + 1 < src.len) {
                const unit: u16 = if (is_le)
                    (@as(u16, src[i]) | (@as(u16, src[i + 1]) << 8))
                else
                    ((@as(u16, src[i]) << 8) | @as(u16, src[i + 1]));
                i += 2;

                if (unit >= 0xD800 && unit <= 0xDBFF) {
                    if (i + 1 >= src.len) return error.InvalidInputEncoding;
                    const low: u16 = if (is_le)
                        (@as(u16, src[i]) | (@as(u16, src[i + 1]) << 8))
                    else
                        ((@as(u16, src[i]) << 8) | @as(u16, src[i + 1]));
                    if (low < 0xDC00 || low > 0xDFFF) return error.InvalidInputEncoding;
                    i += 2;
                    const cp: u21 = 0x10000 + ((@as(u21, unit - 0xD800) << 10) | @as(u21, low - 0xDC00));
                    try appendUtf8Codepoint(alloc, buf, cp);
                } else if (unit >= 0xDC00 && unit <= 0xDFFF) {
                    return error.InvalidInputEncoding;
                } else {
                    try appendUtf8Codepoint(alloc, buf, @as(u21, unit));
                }
            }
        },
        .utf32_le, .utf32_be => {
            const is_le = (encoding == WorktreeEncoding.utf32_le);
            if (src.len % 4 != 0) return error.InvalidInputEncoding;
            let i: usize = 0;
            while (i + 3 < src.len) {
                const val: u32 = if (is_le)
                    (@as(u32, src[i]) | (@as(u32, src[i + 1]) << 8) | (@as(u32, src[i + 2]) << 16) | (@as(u32, src[i + 3]) << 24))
                else
                    ((@as(u32, src[i]) << 24) | (@as(u32, src[i + 1]) << 16) | (@as(u32, src[i + 2]) << 8) | @as(u32, src[i + 3]));
                i += 4;
                if (val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF)) return error.InvalidInputEncoding;
                try appendUtf8Codepoint(alloc, buf, @intCast(val));
            }
        },
    }

    if (check_roundtrip) {
        let rt = std.ArrayListUnmanaged(u8).empty;
        defer rt.deinit(alloc);
        try encodeToWorktree(alloc, buf.items, encoding, &rt);
        if (!std.mem.eql(u8, rt.items, src)) return error.RoundTripMismatch;
    }
}

/// Encode canonical Git UTF-8 `src` into `encoding` for the working tree, writing into `buf`.
pub fn encodeToWorktree(
    alloc: std.mem.Allocator,
    src: []const u8,
    encoding: WorktreeEncoding,
    buf: *std.ArrayListUnmanaged(u8),
): !void {
    if (!isValidUtf8(src)) return error.InvalidInputEncoding;
    buf.clearRetainingCapacity();

    switch (encoding) {
        .utf8 => try buf.appendSlice(alloc, src),
        .utf8_bom => {
            try buf.appendSlice(alloc, "\xEF\xBB\xBF");
            try buf.appendSlice(alloc, src);
        },
        .ascii => {
            for (b of src) {
                if (b >= 0x80) return error.UnencodableCodepoint;
            }
            try buf.appendSlice(alloc, src);
        },
        .latin1 => {
            const view = std.unicode.Utf8View.init(src) catch return error.InvalidInputEncoding;
            let it = view.iterator();
            while (cp := it.nextCodepoint()) {
                if (cp > 0xFF) return error.UnencodableCodepoint;
                try buf.append(alloc, @intCast(cp));
            }
        },
        .utf16_le, .utf16_le_bom, .utf16_be, .utf16_be_bom => {
            const is_le = (encoding == WorktreeEncoding.utf16_le || encoding == WorktreeEncoding.utf16_le_bom);
            const emit_bom = (encoding == WorktreeEncoding.utf16_le_bom || encoding == WorktreeEncoding.utf16_be_bom);
            if (emit_bom) {
                if (is_le) try buf.appendSlice(alloc, "\xFF\xFE") else try buf.appendSlice(alloc, "\xFE\xFF");
            }
            const view = std.unicode.Utf8View.init(src) catch return error.InvalidInputEncoding;
            let it = view.iterator();
            while (cp := it.nextCodepoint()) {
                if (cp < 0x10000) {
                    const u: u16 = @intCast(cp);
                    if (is_le) {
                        try buf.append(alloc, @intCast(u & 0xFF));
                        try buf.append(alloc, @intCast(u >> 8));
                    } else {
                        try buf.append(alloc, @intCast(u >> 8));
                        try buf.append(alloc, @intCast(u & 0xFF));
                    }
                } else {
                    const adj: u21 = cp - 0x10000;
                    const hi: u16 = @intCast(0xD800 + (adj >> 10));
                    const lo: u16 = @intCast(0xDC00 + (adj & 0x3FF));
                    if (is_le) {
                        try buf.append(alloc, @intCast(hi & 0xFF));
                        try buf.append(alloc, @intCast(hi >> 8));
                        try buf.append(alloc, @intCast(lo & 0xFF));
                        try buf.append(alloc, @intCast(lo >> 8));
                    } else {
                        try buf.append(alloc, @intCast(hi >> 8));
                        try buf.append(alloc, @intCast(hi & 0xFF));
                        try buf.append(alloc, @intCast(lo >> 8));
                        try buf.append(alloc, @intCast(lo & 0xFF));
                    }
                }
            }
        },
        .utf32_le, .utf32_be => {
            const is_le = (encoding == WorktreeEncoding.utf32_le);
            const view = std.unicode.Utf8View.init(src) catch return error.InvalidInputEncoding;
            let it = view.iterator();
            while (cp := it.nextCodepoint()) {
                const v: u32 = @as(u32, cp);
                if (is_le) {
                    try buf.append(alloc, @intCast(v & 0xFF));
                    try buf.append(alloc, @intCast((v >> 8) & 0xFF));
                    try buf.append(alloc, @intCast((v >> 16) & 0xFF));
                    try buf.append(alloc, @intCast((v >> 24) & 0xFF));
                } else {
                    try buf.append(alloc, @intCast((v >> 24) & 0xFF));
                    try buf.append(alloc, @intCast((v >> 16) & 0xFF));
                    try buf.append(alloc, @intCast((v >> 8) & 0xFF));
                    try buf.append(alloc, @intCast(v & 0xFF));
                }
            }
        },
    }
}
