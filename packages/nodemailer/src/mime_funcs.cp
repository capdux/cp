// packages/nodemailer/src/mime_funcs.cp
// RFC 2047 Q/B encoded-word codec, RFC 2231 parameter continuation,
// RFC 5322 header folding, header value parsing/building, and plain-text detection.

import { trim } from "cap:ascii";
import { base64Encode } from "./encoding_codecs.cp";

const std = @import("std");

pub const MimeWordEncoding = enum(u8) {
    Q = 0,
    B = 1,
};

pub fn isPlainText(input: []const u8): bool {
    if (input.len == 0) return true;
    for (b of input) {
        if (b < 0x09 or (b >= 0x0B and b <= 0x0C) or (b >= 0x0E and b <= 0x1F) or b >= 0x7F) {
            return false;
        }
    }
    return true;
}

pub fn hasLongerLines(input: []const u8, max_len: usize): bool {
    let cur: usize = 0;
    for (b of input) {
        if (b == '\r' or b == '\n') {
            cur = 0;
        } else {
            cur += 1;
            if (cur > max_len) return true;
        }
    }
    return false;
}

/// RFC 2047 encode a single string as `=?UTF-8?Q?...?=` or `=?UTF-8?B?...?=`.
pub fn encodeMimeWord(alloc: std.mem.Allocator, input: []const u8, encoding: MimeWordEncoding, max_len: usize): ![]u8 {
    const limit = if (max_len < 20) 52 else max_len;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    if (encoding == .B) {
        const chunk_bytes = ((limit - 12) / 4) * 3;
        const step = if (chunk_bytes == 0) 3 else chunk_bytes;
        let pos: usize = 0;
        while (pos < input.len) {
            if (pos > 0) try out.append(alloc, ' ');
            let end = @min(pos + step, input.len);
            // Avoid splitting UTF-8 continuation bytes
            while (end < input.len and end > pos and (input[end] & 0xC0) == 0x80) {
                end -= 1;
            }
            if (end == pos) end = @min(pos + step, input.len);
            const b64 = try base64Encode(alloc, input[pos..end]);
            defer alloc.free(b64);
            try out.appendSlice(alloc, "=?UTF-8?B?");
            try out.appendSlice(alloc, b64);
            try out.appendSlice(alloc, "?=");
            pos = end;
        }
        if (input.len == 0) try out.appendSlice(alloc, "=?UTF-8?B??=");
        return try out.toOwnedSlice(alloc);
    }

    // Q-encoding
    const hex = "0123456789ABCDEF";
    try out.appendSlice(alloc, "=?UTF-8?Q?");
    let cur_len: usize = 10;
    for (b of input) {
        const add_len: usize = if (b == ' ' or isQWordSafe(b)) 1 else 3;
        if (cur_len + add_len + 2 > limit) {
            try out.appendSlice(alloc, "?= =?UTF-8?Q?");
            cur_len = 10;
        }
        if (b == ' ') {
            try out.append(alloc, '_');
        } else if (isQWordSafe(b)) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '=');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
        cur_len += add_len;
    }
    try out.appendSlice(alloc, "?=");
    return try out.toOwnedSlice(alloc);
}

fn isQWordSafe(b: u8): bool {
    if ((b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z') or (b >= '0' and b <= '9')) return true;
    return b == '!' or b == '*' or b == '+' or b == '-' or b == '/' or b == '.';
}

/// Encode only non-ASCII words in a header string (RFC 2047).
pub fn encodeMimeWords(alloc: std.mem.Allocator, input: []const u8, encoding: MimeWordEncoding, max_len: usize): ![]u8 {
    if (isPlainText(input)) return try alloc.dupe(u8, input);
    return try encodeMimeWord(alloc, input, encoding, max_len);
}

pub const HeaderParam = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.key);
        alloc.free(_.value);
    }
};

pub const ParsedHeaderValue = struct {
    value: []u8,
    params: std.ArrayList(HeaderParam),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.value);
        for (*p of _.params.items) p.deinit(alloc);
        _.params.deinit(alloc);
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.ascii.eqlIgnoreCase(p.key, key)) return p.value;
        }
        return null;
    }
};

pub fn parseHeaderValue(alloc: std.mem.Allocator, raw: []const u8): !ParsedHeaderValue {
    let it = std.mem.splitScalar(u8, raw, ';');
    const first = trim(it.next() orelse "");
    let res = ParsedHeaderValue{
        value: try alloc.dupe(u8, first),
        params: .empty,
    };
    errdefer res.deinit(alloc);

    while (part_raw := it.next()) {
        const part = trim(part_raw);
        if (part.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, part, '=')) {
            const k = trim(part[0..eq]);
            let v = trim(part[eq + 1 ..]);
            if (v.len >= 2 and v[0] == '"' and v[v.len - 1] == '"') {
                v = v[1 .. v.len - 1];
            }
            if (k.len > 0) {
                const dk = try alloc.dupe(u8, k);
                errdefer alloc.free(dk);
                const dv = try alloc.dupe(u8, v);
                try res.params.append(alloc, .{ key: dk, value: dv });
            }
        }
    }
    return res;
}

/// Build an RFC 2231 / RFC 5322 header value with parameters (e.g. `attachment; filename="a.pdf"`).
pub fn buildHeaderValue(alloc: std.mem.Allocator, value: []const u8, params: []const HeaderParam): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, value);
    for (p of params) {
        if (!isPlainText(p.value)) {
            // RFC 2231 extended parameter: key*=utf-8''percent-encoded
            try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, p.key);
            try out.appendSlice(alloc, "*=utf-8''");
            try appendRfc2231Encoded(alloc, &out, p.value);
        } else {
            try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, p.key);
            try out.appendSlice(alloc, "=\"");
            for (c of p.value) {
                if (c == '"' or c == '\\') try out.append(alloc, '\\');
                try out.append(alloc, c);
            }
            try out.append(alloc, '"');
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn appendRfc2231Encoded(alloc: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (b of input) {
        const safe = (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z') or (b >= '0' and b <= '9') or
            b == '-' or b == '.' or b == '_' or b == '~';
        if (safe) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
    }
}

/// Fold long RFC 5322 header lines at whitespace boundaries (CRLF + single space).
pub fn foldHeaderLines(alloc: std.mem.Allocator, str: []const u8, line_len: usize, after_space: bool): ![]u8 {
    const limit = if (line_len < 20) 76 else line_len;
    if (str.len <= limit) return try alloc.dupe(u8, str);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < str.len) {
        const rem = str.len - pos;
        if (rem <= limit) {
            try out.appendSlice(alloc, str[pos..]);
            break;
        }
        // Find last space within limit
        let split_at: usize? = null;
        let k = pos + limit;
        while (k > pos) {
            k -= 1;
            if (str[k] == ' ' or str[k] == '\t') {
                split_at = k;
                break;
            }
        }
        if (sp := split_at) {
            if (after_space) {
                try out.appendSlice(alloc, str[pos .. sp + 1]);
                try out.appendSlice(alloc, "\r\n ");
                pos = sp + 1;
            } else {
                try out.appendSlice(alloc, str[pos..sp]);
                try out.appendSlice(alloc, "\r\n");
                pos = sp;
            }
        } else {
            try out.appendSlice(alloc, str[pos .. pos + limit]);
            try out.appendSlice(alloc, "\r\n ");
            pos += limit;
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn normalizeHeaderKey(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
    let out = try alloc.alloc(u8, key.len);
    let cap_next = true;
    for (i of 0..key.len) {
        const c = key[i];
        if (c == '-') {
            out[i] = '-';
            cap_next = true;
        } else if (cap_next) {
            out[i] = std.ascii.toUpper(c);
            cap_next = false;
        } else {
            out[i] = std.ascii.toLower(c);
        }
    }
    return out;
}
