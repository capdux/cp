// Source: npm/mdurl@2.1.0 (https://github.com/markdown-it/mdurl, MIT) | Upstream LOC: 541 -> CP LOC: 438 (81.0%)
const std = @import("std");

pub const ENCODE_DEFAULT_CHARS: []const u8 = ";/?:@&=+$,-_.!~*'()#";
pub const ENCODE_COMPONENT_CHARS: []const u8 = "-_.!~*'()";
pub const DECODE_DEFAULT_CHARS: []const u8 = ";/?:@&=+$,#";
pub const DECODE_COMPONENT_CHARS: []const u8 = "";

const HEX_UPPER: []const u8 = "0123456789ABCDEF";
const UTF8_REPLACEMENT: [3]u8 = [0xEF, 0xBF, 0xBD];
const HOSTNAME_MAX_LEN: usize = 255;
const HOST_ENDING_CHARS: []const u8 = "/?#";
const NON_HOST_CHARS: []const u8 = "%/?;#'{}|\\^`<>\" \r\n\t";

fn hexVal(ch: u8) -> u8 {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return (ch - 'a') + 10;
    if (ch >= 'A' && ch <= 'F') return (ch - 'A') + 10;
    return 0;
}

fn isWhitespace(ch: u8) -> bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0B || ch == 0x0C;
}

fn isProtoChar(ch: u8) -> bool {
    return std.ascii.isAlphanumeric(ch) || ch == '.' || ch == '+' || ch == '-';
}

fn isHostnamePartChar(ch: u8) -> bool {
    return std.ascii.isAlphanumeric(ch) || ch == '+' || ch == '_' || ch == '-';
}

fn appendPercentByte(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), byte: u8) -> !void {
    const seq: [3]u8 = [ '%', HEX_UPPER[(byte >> 4) & 0x0F], HEX_UPPER[byte & 0x0F] ];
    try out.appendSlice(allocator, &seq);
}

fn buildEncodeAllowTable(exclude: []const u8) -> [128]bool {
    let allow: [128]bool = [false; 128];
    for (i of 0..128) {
        if (std.ascii.isAlphanumeric(@intCast(i))) allow[i] = true;
    }
    for (b of exclude) {
        if (b < 128) allow[b] = true;
    }
    return allow;
}

pub fn encodeWith(allocator: std.mem.Allocator, input: []const u8, exclude: []const u8, keep_escaped: bool) -> ![]u8 {
    const allow = buildEncodeAllowTable(exclude);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const b0 = input[i];
        if (keep_escaped && b0 == 0x25 && i + 2 < input.len && std.ascii.isHex(input[i + 1]) && std.ascii.isHex(input[i + 2])) {
            try out.appendSlice(allocator, input[i..i + 3]);
            i += 3;
            continue;
        }
        if (b0 < 128) {
            if (allow[b0]) {
                try out.append(allocator, b0);
            } else {
                try appendPercentByte(allocator, &out, b0);
            }
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch 0;
        if (seq_len >= 2 && i + seq_len <= input.len) {
            const valid = (std.unicode.utf8Decode(input[i..i + seq_len]) catch 0) != 0;
            if (valid) {
                for (b of input[i..i + seq_len]) try appendPercentByte(allocator, &out, b);
                i += seq_len;
                continue;
            }
        }
        try out.appendSlice(allocator, "%EF%BF%BD");
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub fn encode(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return encodeWith(allocator, input, ENCODE_DEFAULT_CHARS, true);
}

fn buildDecodeExcludeTable(exclude: []const u8) -> [128]bool {
    let excluded: [128]bool = [false; 128];
    for (b of exclude) {
        if (b < 128) excluded[b] = true;
    }
    return excluded;
}

fn parseHexByte(hi: u8, lo: u8) -> u8 {
    return (hexVal(hi) << 4) | hexVal(lo);
}

pub fn decodeWith(allocator: std.mem.Allocator, input: []const u8, exclude: []const u8) -> ![]u8 {
    const excluded = buildDecodeExcludeTable(exclude);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        if (!(input[pos] == '%' && pos + 2 < input.len && std.ascii.isHex(input[pos + 1]) && std.ascii.isHex(input[pos + 2]))) {
            try out.append(allocator, input[pos]);
            pos += 1;
            continue;
        }

        let run_end: usize = pos;
        while (run_end + 2 < input.len && input[run_end] == '%' && std.ascii.isHex(input[run_end + 1]) && std.ascii.isHex(input[run_end + 2])) {
            run_end += 3;
        }

        const seq = input[pos..run_end];
        let i: usize = 0;
        while (i < seq.len) {
            const b1 = parseHexByte(seq[i + 1], seq[i + 2]);
            if (b1 < 0x80) {
                if (excluded[b1]) {
                    try appendPercentByte(allocator, &out, b1);
                } else {
                    try out.append(allocator, b1);
                }
                i += 3;
                continue;
            }
            if ((b1 & 0xE0) == 0xC0 && i + 3 < seq.len) {
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                if ((b2 & 0xC0) == 0x80) {
                    const chr: u32 = (((b1 as u32) << 6) & 0x7C0) | ((b2 as u32) & 0x3F);
                    if (chr < 0x80) {
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                    } else {
                        const tmp2: [2]u8 = [b1, b2];
                        try out.appendSlice(allocator, tmp2[0..]);
                    }
                    i += 6;
                    continue;
                }
            }
            if ((b1 & 0xF0) == 0xE0 && i + 6 < seq.len) {
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                const b3 = parseHexByte(seq[i + 7], seq[i + 8]);
                if ((b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
                    const chr: u32 = (((b1 as u32) << 12) & 0xF000) | (((b2 as u32) << 6) & 0xFC0) | ((b3 as u32) & 0x3F);
                    if (chr < 0x800 || (chr >= 0xD800 && chr <= 0xDFFF)) {
                        for (k of 0..3) { * = k; try out.appendSlice(allocator, &UTF8_REPLACEMENT); }
                    } else {
                        const tmp3: [3]u8 = [b1, b2, b3];
                        try out.appendSlice(allocator, tmp3[0..]);
                    }
                    i += 9;
                    continue;
                }
            }
            if ((b1 & 0xF8) == 0xF0 && i + 9 < seq.len) {
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                const b3 = parseHexByte(seq[i + 7], seq[i + 8]);
                const b4 = parseHexByte(seq[i + 10], seq[i + 11]);
                if ((b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80 && (b4 & 0xC0) == 0x80) {
                    const chr: u32 = (((b1 as u32) << 18) & 0x1C0000) | (((b2 as u32) << 12) & 0x3F000) |
                        (((b3 as u32) << 6) & 0xFC0) | ((b4 as u32) & 0x3F);
                    if (chr < 0x10000 || chr > 0x10FFFF) {
                        for (k of 0..4) { * = k; try out.appendSlice(allocator, &UTF8_REPLACEMENT); }
                    } else {
                        const tmp4: [4]u8 = [b1, b2, b3, b4];
                        try out.appendSlice(allocator, tmp4[0..]);
                    }
                    i += 12;
                    continue;
                }
            }
            try out.appendSlice(allocator, &UTF8_REPLACEMENT);
            i += 3;
        }
        pos = run_end;
    }
    return out.toOwnedSlice(allocator);
}

pub fn decode(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return decodeWith(allocator, input, DECODE_DEFAULT_CHARS);
}

fn isHostlessProtocol(proto: []const u8) -> bool {
    return std.mem.eql(u8, proto, "javascript") || std.mem.eql(u8, proto, "javascript:");
}

fn isSlashedProtocol(proto: []const u8, ignore_case: bool) -> bool {
    const p = if (proto.len > 0 && proto[proto.len - 1] == ':') proto[0..proto.len - 1] else proto;
    const names: [5][]const u8 = ["http", "https", "ftp", "gopher", "file"];
    for (n of names) {
        if (ignore_case) {
            if (std.ascii.eqlIgnoreCase(p, n)) return true;
        } else {
            if (std.mem.eql(u8, p, n)) return true;
        }
    }
    return false;
}

fn matchProtocol(rest: []const u8) -> usize? {
    let i: usize = 0;
    while (i < rest.len && isProtoChar(rest[i])) i += 1;
    return if (i > 0 && i < rest.len && rest[i] == ':') i + 1 else null;
}

fn matchesDoubleSlashAuth(rest: []const u8) -> bool {
    if (rest.len < 5 || rest[0] != '/' || rest[1] != '/') return false;
    let i: usize = 2;
    while (i < rest.len && rest[i] != '@' && rest[i] != '/') i += 1;
    if (i == 2 || i >= rest.len || rest[i] != '@') return false;
    i += 1;
    const right_start = i;
    while (i < rest.len && rest[i] != '@' && rest[i] != '/') i += 1;
    return i > right_start;
}

fn isValidHostnamePart(part: []const u8, allow_non_ascii: bool) -> bool {
    if (part.len > 63) return false;
    for (ch of part) {
        if (!isHostnamePartChar(ch) && !(allow_non_ascii && ch > 127)) return false;
    }
    return true;
}

fn hostnamePartStartLen(part: []const u8) -> usize {
    let i: usize = 0;
    const limit: usize = @min(part.len, 63);
    while (i < limit && isHostnamePartChar(part[i])) i += 1;
    return i;
}

pub struct Url {
    pub protocol: ([]const u8)? = null,
    pub slashes: bool = false,
    pub auth: ([]const u8)? = null,
    pub port: ([]const u8)? = null,
    pub hostname: ([]const u8)? = null,
    pub hash: ([]const u8)? = null,
    pub search: ([]const u8)? = null,
    pub pathname: ([]const u8)? = null,
    alloc: std.mem.Allocator? = null,
    owned_hostname: ([]u8)? = null,
    owned_rest: ([]u8)? = null,

    pub static fn init() -> Url { return Url {}; }

    pub fn deinit(*_) {
        if (a := _.alloc) {
            if (h := _.owned_hostname) { a.free(h); _.owned_hostname = null; }
            if (r := _.owned_rest) { a.free(r); _.owned_rest = null; }
            _.alloc = null;
        }
    }

    pub fn parseHost(*_, host_in: []const u8) {
        let host = host_in;
        if (host.len > 0) {
            let i: usize = host.len;
            while (i > 0 && host[i - 1] >= '0' && host[i - 1] <= '9') i -= 1;
            if (i > 0 && host[i - 1] == ':') {
                if (host.len - (i - 1) > 1) _.port = host[i..host.len];
                host = host[0..i - 1];
            }
        }
        if (host.len > 0) _.hostname = host;
    }
}

fn tryParseSimplePath(u: *Url, rest: []const u8) -> bool {
    if (rest.len == 0 || rest[0] != '/') return false;
    let idx: usize = 1;
    if (idx < rest.len && rest[idx] == '/') {
        idx += 1;
        if (idx < rest.len && rest[idx] == '/') return false;
    }
    let qm_pos: usize? = null;
    while (idx < rest.len) : (idx += 1) {
        const ch = rest[idx];
        if (isWhitespace(ch)) return false;
        if (ch == '?' && qm_pos == null) { qm_pos = idx; break; }
    }
    if (q := qm_pos) {
        for (ch of rest[q + 1..rest.len]) {
            if (isWhitespace(ch)) return false;
        }
        u.pathname = rest[0..q];
        u.search = rest[q..rest.len];
    } else {
        u.pathname = rest;
    }
    return true;
}

pub fn parse(allocator: std.mem.Allocator, url_str: []const u8, slashes_denote_host: bool) -> !Url {
    let u = Url.init();
    u.alloc = allocator;
    let rest = std.mem.trim(u8, url_str, " \t\n\r\x0b\x0c");

    if (!slashes_denote_host && std.mem.indexOfScalar(u8, url_str, '#') == null) {
        if (tryParseSimplePath(&u, rest)) return u;
    }

    let proto: ([]const u8)? = null;
    if (plen := matchProtocol(rest)) {
        proto = rest[0..plen];
        u.protocol = proto;
        rest = rest[plen..rest.len];
    }

    let has_slashes: bool = false;
    const proto_is_hostless = if (p := proto) isHostlessProtocol(p) else false;
    if (slashes_denote_host || proto != null || matchesDoubleSlashAuth(rest)) {
        has_slashes = rest.len >= 2 && rest[0] == '/' && rest[1] == '/';
        if (has_slashes && !proto_is_hostless) {
            rest = rest[2..rest.len];
            u.slashes = true;
        }
    }

    const proto_is_slashed = if (p := proto) isSlashedProtocol(p, false) else false;
    if (!proto_is_hostless && (has_slashes || (proto != null && !proto_is_slashed))) {
        const host_end = std.mem.indexOfAny(u8, rest, HOST_ENDING_CHARS);
        const search_slice = if (he := host_end) rest[0..@min(he + 1, rest.len)] else rest;
        if (at_pos := std.mem.lastIndexOfScalar(u8, search_slice, '@')) {
            u.auth = rest[0..at_pos];
            rest = rest[at_pos + 1..rest.len];
        }

        let end_idx: usize = std.mem.indexOfAny(u8, rest, NON_HOST_CHARS) ?? rest.len;
        if (end_idx > 0 && rest[end_idx - 1] == ':') end_idx -= 1;

        u.parseHost(rest[0..end_idx]);
        rest = rest[end_idx..rest.len];
        if (u.hostname == null) u.hostname = "";

        const hn = u.hostname.?;
        const ipv6_hostname = hn.len >= 2 && hn[0] == '[' && hn[hn.len - 1] == ']';

        if (!ipv6_hostname && hn.len > 0) {
            let label_start: usize = 0;
            while (label_start <= hn.len) {
                const label_end = std.mem.indexOfScalarPos(u8, hn, label_start, '.') ?? hn.len;
                const part = hn[label_start..label_end];
                if (part.len > 0 && !isValidHostnamePart(part, false) && !isValidHostnamePart(part, true)) {
                    const valid_prefix = if (label_start > 0) hn[0..label_start - 1] else "";
                    const bit_len = hostnamePartStartLen(part);

                    let hn_buf: std.ArrayListUnmanaged(u8) = .empty;
                    errdefer hn_buf.deinit(allocator);
                    if (valid_prefix.len > 0) {
                        try hn_buf.appendSlice(allocator, valid_prefix);
                        try hn_buf.append(allocator, '.');
                    }
                    try hn_buf.appendSlice(allocator, part[0..bit_len]);
                    u.owned_hostname = try hn_buf.toOwnedSlice(allocator);
                    u.hostname = u.owned_hostname;

                    let rest_buf: std.ArrayListUnmanaged(u8) = .empty;
                    errdefer rest_buf.deinit(allocator);
                    try rest_buf.appendSlice(allocator, part[bit_len..part.len]);
                    if (label_end < hn.len) try rest_buf.appendSlice(allocator, hn[label_end..hn.len]);
                    try rest_buf.appendSlice(allocator, rest);
                    u.owned_rest = try rest_buf.toOwnedSlice(allocator);
                    rest = u.owned_rest.?;
                    break;
                }
                if (label_end >= hn.len) break;
                label_start = label_end + 1;
            }
        }

        if (h := u.hostname) {
            if (h.len > HOSTNAME_MAX_LEN) u.hostname = "";
        }
        if (ipv6_hostname) {
            if (h := u.hostname) {
                if (h.len >= 2) u.hostname = h[1..h.len - 1];
            }
        }
    }

    if (hp := std.mem.indexOfScalar(u8, rest, '#')) {
        u.hash = rest[hp..rest.len];
        rest = rest[0..hp];
    }
    if (qp := std.mem.indexOfScalar(u8, rest, '?')) {
        u.search = rest[qp..rest.len];
        rest = rest[0..qp];
    }
    if (rest.len > 0) u.pathname = rest;
    if (p := proto) {
        if (isSlashedProtocol(p, true) && u.hostname != null && u.pathname == null) u.pathname = "";
    }
    return u;
}

pub fn parseDefault(allocator: std.mem.Allocator, url_str: []const u8) -> !Url {
    return parse(allocator, url_str, false);
}

pub fn format(allocator: std.mem.Allocator, url: Url) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    if (p := url.protocol) try out.appendSlice(allocator, p);
    if (url.slashes) try out.appendSlice(allocator, "//");
    if (a := url.auth) {
        if (a.len > 0) {
            try out.appendSlice(allocator, a);
            try out.append(allocator, '@');
        }
    }
    if (hn := url.hostname) {
        if (std.mem.indexOfScalar(u8, hn, ':') != null) {
            try out.append(allocator, '[');
            try out.appendSlice(allocator, hn);
            try out.append(allocator, ']');
        } else {
            try out.appendSlice(allocator, hn);
        }
    }
    if (port := url.port) {
        if (port.len > 0) {
            try out.append(allocator, ':');
            try out.appendSlice(allocator, port);
        }
    }
    if (pn := url.pathname) try out.appendSlice(allocator, pn);
    if (s := url.search) try out.appendSlice(allocator, s);
    if (h := url.hash) try out.appendSlice(allocator, h);
    return out.toOwnedSlice(allocator);
}
