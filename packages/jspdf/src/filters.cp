// Pure CP port of jsPDF 4.2.1 PDF stream filters (ASCIIHex, ASCII85, FlateDecode via cap:zlib, RunLength, PNG predictors).
const std = @import("std");
import {
    compressZlib,
    decompressZlib,
    crc32,
    adler32,
} from "cap:deflate";
import { JsPdfError } from "./types.cp";
import { hexNibble } from "./utils.cp";

/// Supported PDF stream filter names.
pub enum PdfFilter {
    ASCIIHexEncode,
    ASCII85Encode,
    FlateEncode,
    RunLengthEncode,

    pub fn pdfDecodeName(): []const u8 {
        return switch (_) {
            .ASCIIHexEncode => "/ASCIIHexDecode",
            .ASCII85Encode => "/ASCII85Decode",
            .FlateEncode => "/FlateDecode",
            .RunLengthEncode => "/RunLengthDecode",
        };
    }

    pub static fn fromString(filter_name: []const u8): PdfFilter? {
        if (std.ascii.eqlIgnoreCase(filter_name, "ASCIIHexEncode") or std.ascii.eqlIgnoreCase(filter_name, "ASCIIHexDecode")) {
            return .ASCIIHexEncode;
        }
        if (std.ascii.eqlIgnoreCase(filter_name, "ASCII85Encode") or std.ascii.eqlIgnoreCase(filter_name, "ASCII85Decode")) {
            return .ASCII85Encode;
        }
        if (std.ascii.eqlIgnoreCase(filter_name, "FlateEncode") or std.ascii.eqlIgnoreCase(filter_name, "FlateDecode")) {
            return .FlateEncode;
        }
        if (std.ascii.eqlIgnoreCase(filter_name, "RunLengthEncode") or std.ascii.eqlIgnoreCase(filter_name, "RunLengthDecode")) {
            return .RunLengthEncode;
        }
        return null;
    }
}

/// ASCIIHexEncode filter: encodes each byte as two uppercase hex digits followed by `>`.
pub fn asciiHexEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = try alloc.alloc(u8, data.len * 2 + 1);
    let idx: usize = 0;
    while (idx < data.len) {
        const b = data[idx];
        out[idx * 2] = hex[(b >> 4) & 0x0F];
        out[idx * 2 + 1] = hex[b & 0x0F];
        idx += 1;
    }
    out[data.len * 2] = '>';
    return out;
}

/// ASCIIHexDecode filter: decodes hex digits until `>` or EOF.
pub fn asciiHexDecode(alloc: std.mem.Allocator, encoded: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let high: u8? = null;
    for (c of encoded) {
        if (c == '>') break;
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') continue;
        const nib = hexNibble(c) orelse return JsPdfError.InvalidHex;
        if (h := high) {
            try out.append(alloc, (h << 4) | nib);
            high = null;
        } else {
            high = nib;
        }
    }
    if (h := high) {
        try out.append(alloc, h << 4);
    }
    return out.toOwnedSlice(alloc);
}

/// ASCII85Encode (Base85 / Adobe) filter, ending with `~>`.
pub fn ascii85Encode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < data.len) {
        const rem = data.len - i;
        const chunk_len = @min(rem, 4);
        let val: u32 = 0;
        let k: usize = 0;
        while (k < 4) {
            val <<= 8;
            if (k < chunk_len) {
                val |= data[i + k];
            }
            k += 1;
        }

        if (chunk_len == 4 and val == 0) {
            try out.append(alloc, 'z');
        } else {
            let digits: [5]u8 = undefined;
            let n: u32 = val;
            let d: usize = 5;
            while (d > 0) {
                d -= 1;
                digits[d] = @intCast((n % 85) + 33);
                n /= 85;
            }
            const emit = chunk_len + 1;
            try out.appendSlice(alloc, digits[0..emit]);
        }
        i += chunk_len;
    }
    try out.appendSlice(alloc, "~>");
    return out.toOwnedSlice(alloc);
}

/// ASCII85Decode filter: decodes Adobe Base85 until `~>` or EOF.
pub fn ascii85Decode(alloc: std.mem.Allocator, encoded: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let tuple: [5]u32 = [0; 5];
    let count: usize = 0;
    let i: usize = 0;
    while (i < encoded.len) {
        const c = encoded[i];
        i += 1;
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') continue;
        if (c == '~') {
            if (i < encoded.len and encoded[i] == '>') break;
            return JsPdfError.InvalidFilter;
        }
        if (c == 'z') {
            if (count != 0) return JsPdfError.InvalidFilter;
            try out.appendSlice(alloc, &.{ 0, 0, 0, 0 });
            continue;
        }
        if (c < 33 or c > 117) return JsPdfError.InvalidFilter;
        tuple[count] = c - 33;
        count += 1;
        if (count == 5) {
            let val: u64 = 0;
            for (digit of tuple) {
                val = val * 85 + digit;
            }
            if (val > 0xFFFFFFFF) return JsPdfError.InvalidFilter;
            const v32: u32 = @intCast(val);
            try out.append(alloc, @truncate((v32 >> 24) & 0xFF));
            try out.append(alloc, @truncate((v32 >> 16) & 0xFF));
            try out.append(alloc, @truncate((v32 >> 8) & 0xFF));
            try out.append(alloc, @truncate(v32 & 0xFF));
            count = 0;
        }
    }

    if (count > 0) {
        if (count == 1) return JsPdfError.InvalidFilter;
        let k = count;
        while (k < 5) {
            tuple[k] = 84;
            k += 1;
        }
        let val: u64 = 0;
        for (digit of tuple) {
            val = val * 85 + digit;
        }
        const v32: u32 = @truncate(val);
        const emit = count - 1;
        if (emit >= 1) try out.append(alloc, @truncate((v32 >> 24) & 0xFF));
        if (emit >= 2) try out.append(alloc, @truncate((v32 >> 16) & 0xFF));
        if (emit >= 3) try out.append(alloc, @truncate((v32 >> 8) & 0xFF));
    }
    return out.toOwnedSlice(alloc);
}

/// FlateEncode filter backed by `cap:deflate` (`compressZlib`).
pub fn flateEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    return compressZlib(alloc, data) catch return JsPdfError.CompressionFailed;
}

/// FlateEncode with explicit compression level hint (backed by `cap:deflate`).
pub fn flateEncodeWithLevel(alloc: std.mem.Allocator, data: []const u8, level: u8): ![]u8 {
    * = level;
    return compressZlib(alloc, data) catch return JsPdfError.CompressionFailed;
}

/// FlateDecode filter backed by `cap:deflate` (`decompressZlib`).
pub fn flateDecode(alloc: std.mem.Allocator, compressed: []const u8): ![]u8 {
    return decompressZlib(alloc, compressed) catch return JsPdfError.DecompressionFailed;
}

/// FlateDecode with max output guard backed by `cap:deflate`.
pub fn flateDecodeMax(alloc: std.mem.Allocator, compressed: []const u8, max_bytes: usize): ![]u8 {
    const out = decompressZlib(alloc, compressed) catch return JsPdfError.DecompressionFailed;
    if (out.len > max_bytes) {
        alloc.free(out);
        return JsPdfError.BufferTooSmall;
    }
    return out;
}

/// Expose cap:zlib checksums for PDF/PNG integrity verification.
pub fn computeCrc32(data: []const u8): u32 {
    return crc32(data);
}

pub fn computeAdler32(data: []const u8): u32 {
    return adler32(data);
}

/// PDF RunLengthEncode filter (PackBits-style, terminated with EOD byte 0x80).
pub fn runLengthEncode(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < data.len) {
        // Check for a run of identical bytes (min length 3)
        let run_len: usize = 1;
        while (i + run_len < data.len and run_len < 128 and data[i + run_len] == data[i]) {
            run_len += 1;
        }
        if (run_len >= 3) {
            const ctrl: u8 = @intCast(257 - run_len);
            try out.append(alloc, ctrl);
            try out.append(alloc, data[i]);
            i += run_len;
        } else {
            // Literal run
            const start = i;
            let lit_len: usize = 0;
            while (i < data.len and lit_len < 128) {
                if (i + 2 < data.len and data[i] == data[i + 1] and data[i] == data[i + 2]) {
                    break;
                }
                i += 1;
                lit_len += 1;
            }
            if (lit_len > 0) {
                try out.append(alloc, @intCast(lit_len - 1));
                try out.appendSlice(alloc, data[start .. start + lit_len]);
            }
        }
    }
    try out.append(alloc, 0x80); // EOD marker
    return out.toOwnedSlice(alloc);
}

/// PDF RunLengthDecode filter.
pub fn runLengthDecode(alloc: std.mem.Allocator, encoded: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < encoded.len) {
        const len_byte = encoded[i];
        i += 1;
        if (len_byte == 0x80) break; // EOD
        if (len_byte < 128) {
            const count: usize = @as(usize, len_byte) + 1;
            if (i + count > encoded.len) return JsPdfError.InvalidFilter;
            try out.appendSlice(alloc, encoded[i .. i + count]);
            i += count;
        } else {
            const count: usize = 257 - @as(usize, len_byte);
            if (i >= encoded.len) return JsPdfError.InvalidFilter;
            const val = encoded[i];
            i += 1;
            let k: usize = 0;
            while (k < count) {
                try out.append(alloc, val);
                k += 1;
            }
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Apply an ordered chain of PDF stream filters (jsPDF `processDataByFilters`).
pub fn applyFilters(alloc: std.mem.Allocator, data: []const u8, filters: []const PdfFilter): ![]u8 {
    let current = try alloc.dupe(u8, data);
    errdefer alloc.free(current);

    for (filter of filters) {
        const next = switch (filter) {
            .ASCIIHexEncode => try asciiHexEncode(alloc, current),
            .ASCII85Encode => try ascii85Encode(alloc, current),
            .FlateEncode => try flateEncode(alloc, current),
            .RunLengthEncode => try runLengthEncode(alloc, current),
        };
        alloc.free(current);
        current = next;
    }
    return current;
}

/// PNG Paeth predictor function (RFC 2083 Section 6.6).
pub fn paethPredictor(left: u8, up: u8, up_left: u8): u8 {
    const a: i32 = left as i32;
    const b: i32 = up as i32;
    const c: i32 = up_left as i32;
    const p: i32 = a + b - c;
    const pa: i32 = @intCast(@abs(p - a));
    const pb: i32 = @intCast(@abs(p - b));
    const pc: i32 = @intCast(@abs(p - c));
    if (pa <= pb and pa <= pc) return left;
    if (pb <= pc) return up;
    return up_left;
}

/// Apply PNG scanline filter (0=None, 1=Sub, 2=Up, 3=Average, 4=Paeth) for PDF predictor compression.
pub fn applyPngScanlineFilter(
    alloc: std.mem.Allocator,
    line: []const u8,
    prev_line: ([]const u8)?,
    bpp: usize,
    filter_type: u8,
): ![]u8 {
    let out = try alloc.alloc(u8, line.len + 1);
    out[0] = filter_type;
    let i: usize = 0;
    while (i < line.len) {
        const cur = line[i];
        const left: u8 = if (i >= bpp) line[i - bpp] else 0;
        let up: u8 = 0;
        let up_left: u8 = 0;
        if (p := prev_line) {
            up = p[i];
            if (i >= bpp) up_left = p[i - bpp];
        }
        out[i + 1] = switch (filter_type) {
            0 => cur,
            1 => cur -% left,
            2 => cur -% up,
            3 => cur -% @as(u8, @intCast((@as(u16, left) + @as(u16, up)) / 2)),
            4 => cur -% paethPredictor(left, up, up_left),
            else => cur,
        };
        i += 1;
    }
    return out;
}

/// Reverse PNG scanline filter (unfilter) in-place on a decoded row.
pub fn unfilterPngScanline(
    filter_type: u8,
    row: []u8,
    prev_row: ([]const u8)?,
    bpp: usize,
): !void {
    switch (filter_type) {
        0 => {},
        1 => {
            let i: usize = bpp;
            while (i < row.len) {
                row[i] = row[i] +% row[i - bpp];
                i += 1;
            }
        },
        2 => {
            if (prev := prev_row) {
                let i: usize = 0;
                while (i < row.len) {
                    row[i] = row[i] +% prev[i];
                    i += 1;
                }
            }
        },
        3 => {
            let i: usize = 0;
            while (i < row.len) {
                const left: u16 = if (i >= bpp) row[i - bpp] else 0;
                let up: u16 = 0;
                if (prev := prev_row) {
                    up = prev[i];
                }
                row[i] = row[i] +% @as(u8, @intCast((left + up) >> 1));
                i += 1;
            }
        },
        4 => {
            let i: usize = 0;
            while (i < row.len) {
                const left: u8 = if (i >= bpp) row[i - bpp] else 0;
                let up: u8 = 0;
                let up_left: u8 = 0;
                if (prev := prev_row) {
                    up = prev[i];
                    if (i >= bpp) up_left = prev[i - bpp];
                }
                row[i] = row[i] +% paethPredictor(left, up, up_left);
                i += 1;
            }
        },
        else => return JsPdfError.CorruptImageData,
    }
}
