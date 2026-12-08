// packages/nodemailer/src/encoding_codecs.cp
// RFC 2045 Quoted-Printable & Base64 line-wrapping codecs + MIME line-ending
// normalizers (LeUnix, LeWindows, LastNewline) migrated from nodemailer@10.6.4.

import { Base64 } from "cap:encoding";

const std = @import("std");

pub const DEFAULT_LINE_LENGTH: usize = 76;

pub fn checkQpSafeByte(b: u8): bool {
    if (b == '\r' or b == '\n' or b == '\t' or b == ' ') return true;
    if (b >= 33 and b <= 60) return true;
    if (b >= 62 and b <= 126) return true;
    return false;
}

pub fn qpEncode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        // Normalize bare LF or CR to CRLF
        if (b == '\r') {
            if (i + 1 < input.len and input[i + 1] == '\n') {
                try out.appendSlice(alloc, "\r\n");
                i += 2;
                continue;
            }
            try out.appendSlice(alloc, "\r\n");
            i += 1;
            continue;
        }
        if (b == '\n') {
            try out.appendSlice(alloc, "\r\n");
            i += 1;
            continue;
        }
        // Encode trailing space/tab before line end or EOF
        const is_ws = (b == ' ' or b == '\t');
        const at_eol = (i + 1 >= input.len) or (input[i + 1] == '\r') or (input[i + 1] == '\n');
        if (is_ws and at_eol) {
            try out.append(alloc, '=');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
            i += 1;
            continue;
        }
        // Leading dot at start of line: encode as =2E for SMTP safety
        const at_bol = (i == 0) or (input[i - 1] == '\n') or (input[i - 1] == '\r');
        if (b == '.' and at_bol) {
            try out.appendSlice(alloc, "=2E");
            i += 1;
            continue;
        }
        if (checkQpSafeByte(b)) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '=');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn qpWrap(alloc: std.mem.Allocator, encoded: []const u8, max_line_len: usize): ![]u8 {
    const limit = if (max_line_len < 4) DEFAULT_LINE_LENGTH else max_line_len;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let line_len: usize = 0;
    let i: usize = 0;
    while (i < encoded.len) {
        if (encoded[i] == '\r' and i + 1 < encoded.len and encoded[i + 1] == '\n') {
            try out.appendSlice(alloc, "\r\n");
            line_len = 0;
            i += 2;
            continue;
        }
        if (encoded[i] == '\n') {
            try out.appendSlice(alloc, "\r\n");
            line_len = 0;
            i += 1;
            continue;
        }
        // Keep =XX escape sequences atomic
        const token_len: usize = if (encoded[i] == '=' and i + 2 < encoded.len) 3 else 1;
        if (line_len + token_len >= limit) {
            try out.appendSlice(alloc, "=\r\n");
            line_len = 0;
        }
        try out.appendSlice(alloc, encoded[i .. i + token_len]);
        line_len += token_len;
        i += token_len;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn qpEncodeAndWrap(alloc: std.mem.Allocator, input: []const u8, line_len: usize): ![]u8 {
    const enc = try qpEncode(alloc, input);
    defer alloc.free(enc);
    return try qpWrap(alloc, enc, line_len);
}

pub fn qpDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '=') {
            // Soft line break: =\r\n or =\n
            if (i + 2 < input.len and input[i + 1] == '\r' and input[i + 2] == '\n') {
                i += 3;
                continue;
            }
            if (i + 1 < input.len and input[i + 1] == '\n') {
                i += 2;
                continue;
            }
            if (i + 2 < input.len) {
                const hi = qpHexVal(input[i + 1]);
                const lo = qpHexVal(input[i + 2]);
                if (hi != null and lo != null) {
                    try out.append(alloc, (hi.? << 4) | lo.?);
                    i += 3;
                    continue;
                }
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

fn qpHexVal(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn base64Encode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) return try alloc.dupe(u8, "");
    const cap_len = ((input.len + 2) / 3) * 4;
    let out = try alloc.alloc(u8, cap_len);
    errdefer alloc.free(out);
    const n = Base64.encode(out, input);
    if (n == cap_len) return out;
    const exact = try alloc.dupe(u8, out[0..n]);
    alloc.free(out);
    return exact;
}

pub fn base64Wrap(alloc: std.mem.Allocator, b64: []const u8, line_len: usize): ![]u8 {
    const limit = if (line_len == 0) DEFAULT_LINE_LENGTH else line_len;
    if (b64.len <= limit) return try alloc.dupe(u8, b64);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < b64.len) {
        if (pos > 0) try out.appendSlice(alloc, "\r\n");
        const end = @min(pos + limit, b64.len);
        try out.appendSlice(alloc, b64[pos..end]);
        pos = end;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn base64EncodeAndWrap(alloc: std.mem.Allocator, input: []const u8, line_len: usize): ![]u8 {
    const raw = try base64Encode(alloc, input);
    defer alloc.free(raw);
    return try base64Wrap(alloc, raw, line_len);
}

pub fn base64Decode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    // Strip whitespace/CR/LF before decoding
    let clean: std.ArrayList(u8) = .empty;
    defer clean.deinit(alloc);
    for (c of input) {
        if (c != '\r' and c != '\n' and c != ' ' and c != '\t') {
            try clean.append(alloc, c);
        }
    }
    if (clean.items.len == 0) return try alloc.dupe(u8, "");
    let tmp = try alloc.alloc(u8, (clean.items.len * 3) / 4 + 4);
    errdefer alloc.free(tmp);
    const n = try Base64.decode(tmp, clean.items);
    const exact = try alloc.dupe(u8, tmp[0..n]);
    alloc.free(tmp);
    return exact;
}

/// Normalize all line endings to Unix `\n` (mime-node/le-unix.js).
pub fn normalizeLineEndingsUnix(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r') {
            if (i + 1 < input.len and input[i + 1] == '\n') {
                try out.append(alloc, '\n');
                i += 2;
            } else {
                try out.append(alloc, '\n');
                i += 1;
            }
        } else {
            try out.append(alloc, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Normalize all line endings to Windows/SMTP `\r\n` (mime-node/le-windows.js).
pub fn normalizeLineEndingsWindows(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r') {
            try out.appendSlice(alloc, "\r\n");
            if (i + 1 < input.len and input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
        } else if (input[i] == '\n') {
            try out.appendSlice(alloc, "\r\n");
            i += 1;
        } else {
            try out.append(alloc, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Ensure stream/payload ends with a trailing newline (mime-node/last-newline.js).
pub fn ensureTrailingNewline(alloc: std.mem.Allocator, input: []const u8, use_crlf: bool): ![]u8 {
    if (input.len == 0) return try alloc.dupe(u8, "");
    if (input[input.len - 1] == '\n') return try alloc.dupe(u8, input);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, input);
    if (use_crlf) {
        try out.appendSlice(alloc, "\r\n");
    } else {
        try out.append(alloc, '\n');
    }
    return try out.toOwnedSlice(alloc);
}

pub struct Base64StreamEncoder {
    alloc: std.mem.Allocator,
    line_length: usize = DEFAULT_LINE_LENGTH,
    pending: [3]u8 = [0, 0, 0],
    pending_len: usize = 0,
    output: std.ArrayList(u8),
    current_line_len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, line_length: usize): Base64StreamEncoder {
        return .{
            alloc: alloc,
            line_length: if (line_length == 0) DEFAULT_LINE_LENGTH else line_length,
            pending_len: 0,
            output: .empty,
            current_line_len: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.alloc);
    }

    pub fn write(*_, chunk: []const u8): !void {
        let combined: std.ArrayList(u8) = .empty;
        defer combined.deinit(_.alloc);
        if (_.pending_len > 0) {
            try combined.appendSlice(_.alloc, _.pending[0.._.pending_len]);
            _.pending_len = 0;
        }
        try combined.appendSlice(_.alloc, chunk);

        const full_triples = (combined.items.len / 3) * 3;
        const rem = combined.items.len - full_triples;
        if (full_triples > 0) {
            const enc = try base64Encode(_.alloc, combined.items[0..full_triples]);
            defer _.alloc.free(enc);
            try _.appendWrapped(enc);
        }
        if (rem > 0) {
            let k: usize = 0;
            while (k < rem) {
                _.pending[k] = combined.items[full_triples + k];
                k += 1;
            }
            _.pending_len = rem;
        }
    }

    pub fn finish(*_): ![]const u8 {
        if (_.pending_len > 0) {
            const enc = try base64Encode(_.alloc, _.pending[0.._.pending_len]);
            defer _.alloc.free(enc);
            try _.appendWrapped(enc);
            _.pending_len = 0;
        }
        return _.output.items;
    }

    fn appendWrapped(*_, text: []const u8): !void {
        for (c of text) {
            if (_.current_line_len >= _.line_length) {
                try _.output.appendSlice(_.alloc, "\r\n");
                _.current_line_len = 0;
            }
            try _.output.append(_.alloc, c);
            _.current_line_len += 1;
        }
    }
}
