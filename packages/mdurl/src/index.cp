// Source: npm/mdurl@2.1.0 (https://github.com/markdown-it/mdurl, MIT) | Upstream LOC: 541 -> CP LOC: 835 (154.3%)

const std = @import("std");

// ============================================================================
// Constants & Character Classification Helpers
// ============================================================================

/// Default characters excluded from percent-encoding by `encode()`.
pub const ENCODE_DEFAULT_CHARS: []const u8 = ";/?:@&=+$,-_.!~*'()#";

/// Component characters excluded from percent-encoding (like `encodeURIComponent`).
pub const ENCODE_COMPONENT_CHARS: []const u8 = "-_.!~*'()";

/// Default characters kept percent-encoded by `decode()`.
pub const DECODE_DEFAULT_CHARS: []const u8 = ";/?:@&=+$,#";

/// Component characters kept percent-encoded by `decode()` (none).
pub const DECODE_COMPONENT_CHARS: []const u8 = "";

const HEX_UPPER: []const u8 = "0123456789ABCDEF";
const UTF8_REPLACEMENT: [3]u8 = [0xEF, 0xBF, 0xBD];
const HOSTNAME_MAX_LEN: usize = 255;

/// RFC 2396 delimiters, unwise characters, auto-escape, and non-host characters.
const HOST_ENDING_CHARS: []const u8 = "/?#";
const NON_HOST_CHARS: []const u8 = "%/?;#'{}|\\^`<>\" \r\n\t";

fn isAsciiAlphaNum(ch: u8) -> bool {
    return (ch >= '0' && ch <= '9') ||
        (ch >= 'a' && ch <= 'z') ||
        (ch >= 'A' && ch <= 'Z');
}

fn isHexDigit(ch: u8) -> bool {
    return (ch >= '0' && ch <= '9') ||
        (ch >= 'a' && ch <= 'f') ||
        (ch >= 'A' && ch <= 'F');
}

fn hexVal(ch: u8) -> u8 {
    if (ch >= '0' && ch <= '9') { return ch - '0'; }
    if (ch >= 'a' && ch <= 'f') { return (ch - 'a') + 10; }
    if (ch >= 'A' && ch <= 'F') { return (ch - 'A') + 10; }
    return 0;
}

fn toLowerAscii(ch: u8) -> u8 {
    if (ch >= 'A' && ch <= 'Z') { return ch + 32; }
    return ch;
}

fn isWhitespace(ch: u8) -> bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0B || ch == 0x0C;
}

fn isProtoChar(ch: u8) -> bool {
    return isAsciiAlphaNum(ch) || ch == '.' || ch == '+' || ch == '-';
}

fn isHostnamePartChar(ch: u8) -> bool {
    return isAsciiAlphaNum(ch) || ch == '+' || ch == '_' || ch == '-';
}

fn containsByte(haystack: []const u8, needle: u8) -> bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) { return true; }
        i += 1;
    }
    return false;
}

fn indexOfByte(haystack: []const u8, needle: u8) -> usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) { return i; }
        i += 1;
    }
    return null;
}

fn lastIndexOfByteUpTo(haystack: []const u8, needle: u8, limit_inclusive: usize) -> usize? {
    if (haystack.len == 0) { return null; }
    let idx: usize = if (limit_inclusive < haystack.len) { limit_inclusive } else { haystack.len - 1 };
    while (true) {
        if (haystack[idx] == needle) { return idx; }
        if (idx == 0) { break; }
        idx -= 1;
    }
    return null;
}

fn trimAsciiWhitespace(input: []const u8) -> []const u8 {
    let start: usize = 0;
    while (start < input.len && isWhitespace(input[start])) {
        start += 1;
    }
    let end: usize = input.len;
    while (end > start && isWhitespace(input[end - 1])) {
        end -= 1;
    }
    return input[start..end];
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) { return false; }
        i += 1;
    }
    return true;
}

fn appendPercentByte(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), byte: u8) -> !void {
    try out.append(allocator, '%');
    try out.append(allocator, HEX_UPPER[(byte >> 4) & 0x0F]);
    try out.append(allocator, HEX_UPPER[byte & 0x0F]);
}

// ============================================================================
// encode (lib/encode.mjs)
// ============================================================================

/// Build a 128-entry ASCII allow-table where alphanumeric characters and
/// characters in `exclude` are left unencoded.
fn buildEncodeAllowTable(exclude: []const u8) -> [128]bool {
    let allow: [128]bool = [false; 128];
    let i: usize = 0;
    while (i < 128) {
        if (isAsciiAlphaNum(i as u8)) {
            allow[i] = true;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < exclude.len) {
        const b = exclude[j];
        if (b < 128) {
            allow[b] = true;
        }
        j += 1;
    }
    return allow;
}

/// Encode unsafe characters with percent-encoding, with explicit `exclude` set
/// and `keep_escaped` flag.
///
/// - `input`        - UTF-8 string to encode
/// - `exclude`      - list of ASCII characters to ignore (in addition to `a-zA-Z0-9`)
/// - `keep_escaped` - don't encode `%` in a valid `%HH` escape sequence
pub fn encodeWith(
    allocator: std.mem.Allocator,
    input: []const u8,
    exclude: []const u8,
    keep_escaped: bool,
) -> ![]u8 {
    const allow = buildEncodeAllowTable(exclude);
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        const b0 = input[i];

        if (keep_escaped && b0 == 0x25 && i + 2 < input.len) {
            if (isHexDigit(input[i + 1]) && isHexDigit(input[i + 2])) {
                try out.appendSlice(allocator, input[i..i + 3]);
                i += 3;
                continue;
            }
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

        // Validate UTF-8 multi-byte sequence and percent-encode each byte.
        // Invalid byte sequences or surrogate codepoints encode as `%EF%BF%BD` (U+FFFD).
        if ((b0 & 0xE0) == 0xC0 && i + 1 < input.len) {
            const b1 = input[i + 1];
            if ((b1 & 0xC0) == 0x80) {
                const cp: u32 = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
                if (cp >= 0x80) {
                    try appendPercentByte(allocator, &out, b0);
                    try appendPercentByte(allocator, &out, b1);
                    i += 2;
                    continue;
                }
            }
        } else if ((b0 & 0xF0) == 0xE0 && i + 2 < input.len) {
            const b1 = input[i + 1];
            const b2 = input[i + 2];
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
                const cp: u32 = (((b0 & 0x0F) as u32) << 12) |
                    (((b1 & 0x3F) as u32) << 6) |
                    ((b2 & 0x3F) as u32);
                if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                    try appendPercentByte(allocator, &out, b0);
                    try appendPercentByte(allocator, &out, b1);
                    try appendPercentByte(allocator, &out, b2);
                    i += 3;
                    continue;
                }
            }
        } else if ((b0 & 0xF8) == 0xF0 && i + 3 < input.len) {
            const b1 = input[i + 1];
            const b2 = input[i + 2];
            const b3 = input[i + 3];
            if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
                const cp: u32 = (((b0 & 0x07) as u32) << 18) |
                    (((b1 & 0x3F) as u32) << 12) |
                    (((b2 & 0x3F) as u32) << 6) |
                    ((b3 & 0x3F) as u32);
                if (cp >= 0x10000 && cp <= 0x10FFFF) {
                    try appendPercentByte(allocator, &out, b0);
                    try appendPercentByte(allocator, &out, b1);
                    try appendPercentByte(allocator, &out, b2);
                    try appendPercentByte(allocator, &out, b3);
                    i += 4;
                    continue;
                }
            }
        }

        try out.appendSlice(allocator, "%EF%BF%BD");
        i += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Encode unsafe characters with percent-encoding using `ENCODE_DEFAULT_CHARS`
/// and `keep_escaped = true`.
pub fn encode(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return encodeWith(allocator, input, ENCODE_DEFAULT_CHARS, true);
}

// ============================================================================
// decode (lib/decode.mjs)
// ============================================================================

/// Build a 128-entry ASCII exclude-table for `decodeWith()`.
fn buildDecodeExcludeTable(exclude: []const u8) -> [128]bool {
    let excluded: [128]bool = [false; 128];
    let i: usize = 0;
    while (i < exclude.len) {
        const b = exclude[i];
        if (b < 128) {
            excluded[b] = true;
        }
        i += 1;
    }
    return excluded;
}

fn parseHexByte(hi: u8, lo: u8) -> u8 {
    return (hexVal(hi) << 4) | hexVal(lo);
}

/// Decode a percent-encoded string, preserving percent-encoding for ASCII
/// characters listed in `exclude`.
///
/// Malformed UTF-8 sequences are replaced with U+FFFD (`\u{FFFD}`) matching
/// upstream `mdurl/lib/decode.mjs`.
pub fn decodeWith(
    allocator: std.mem.Allocator,
    input: []const u8,
    exclude: []const u8,
) -> ![]u8 {
    const excluded = buildDecodeExcludeTable(exclude);
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        // Check if a `(%[a-f0-9]{2})+` run starts at `pos`.
        if (!(input[pos] == '%' && pos + 2 < input.len && isHexDigit(input[pos + 1]) && isHexDigit(input[pos + 2]))) {
            try out.append(allocator, input[pos]);
            pos += 1;
            continue;
        }

        // Find end of contiguous `%HH` run.
        let run_end: usize = pos;
        while (run_end + 2 < input.len &&
            input[run_end] == '%' &&
            isHexDigit(input[run_end + 1]) &&
            isHexDigit(input[run_end + 2]))
        {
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
                // 110xxxxx 10xxxxxx
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                if ((b2 & 0xC0) == 0x80) {
                    const chr: u32 = ((((b1 as u32) << 6) & 0x7C0) | ((b2 as u32) & 0x3F));
                    if (chr < 0x80) {
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                    } else {
                        try out.append(allocator, b1);
                        try out.append(allocator, b2);
                    }
                    i += 6;
                    continue;
                }
            }

            if ((b1 & 0xF0) == 0xE0 && i + 6 < seq.len) {
                // 1110xxxx 10xxxxxx 10xxxxxx
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                const b3 = parseHexByte(seq[i + 7], seq[i + 8]);
                if ((b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
                    const chr: u32 = ((((b1 as u32) << 12) & 0xF000) |
                        (((b2 as u32) << 6) & 0xFC0) |
                        ((b3 as u32) & 0x3F));
                    if (chr < 0x800 || (chr >= 0xD800 && chr <= 0xDFFF)) {
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                    } else {
                        try out.append(allocator, b1);
                        try out.append(allocator, b2);
                        try out.append(allocator, b3);
                    }
                    i += 9;
                    continue;
                }
            }

            if ((b1 & 0xF8) == 0xF0 && i + 9 < seq.len) {
                // 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
                const b2 = parseHexByte(seq[i + 4], seq[i + 5]);
                const b3 = parseHexByte(seq[i + 7], seq[i + 8]);
                const b4 = parseHexByte(seq[i + 10], seq[i + 11]);
                if ((b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80 && (b4 & 0xC0) == 0x80) {
                    const chr: u32 = ((((b1 as u32) << 18) & 0x1C0000) |
                        (((b2 as u32) << 12) & 0x3F000) |
                        (((b3 as u32) << 6) & 0xFC0) |
                        ((b4 as u32) & 0x3F));
                    if (chr < 0x10000 || chr > 0x10FFFF) {
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                        try out.appendSlice(allocator, &UTF8_REPLACEMENT);
                    } else {
                        try out.append(allocator, b1);
                        try out.append(allocator, b2);
                        try out.append(allocator, b3);
                        try out.append(allocator, b4);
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

/// Decode a percent-encoded string using `DECODE_DEFAULT_CHARS`.
pub fn decode(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    return decodeWith(allocator, input, DECODE_DEFAULT_CHARS);
}

// ============================================================================
// Url & parse (lib/parse.mjs)
// ============================================================================

/// Protocols that never have a hostname.
fn isHostlessProtocol(proto: []const u8) -> bool {
    return std.mem.eql(u8, proto, "javascript") || std.mem.eql(u8, proto, "javascript:");
}

/// Protocols that always contain a `//` bit.
fn isSlashedProtocol(proto: []const u8) -> bool {
    return std.mem.eql(u8, proto, "http") ||
        std.mem.eql(u8, proto, "https") ||
        std.mem.eql(u8, proto, "ftp") ||
        std.mem.eql(u8, proto, "gopher") ||
        std.mem.eql(u8, proto, "file") ||
        std.mem.eql(u8, proto, "http:") ||
        std.mem.eql(u8, proto, "https:") ||
        std.mem.eql(u8, proto, "ftp:") ||
        std.mem.eql(u8, proto, "gopher:") ||
        std.mem.eql(u8, proto, "file:");
}

/// Case-insensitive version of `isSlashedProtocol` (for `lowerProto`).
fn isSlashedProtocolIgnoreCase(proto: []const u8) -> bool {
    return eqlIgnoreCaseAscii(proto, "http") ||
        eqlIgnoreCaseAscii(proto, "https") ||
        eqlIgnoreCaseAscii(proto, "ftp") ||
        eqlIgnoreCaseAscii(proto, "gopher") ||
        eqlIgnoreCaseAscii(proto, "file") ||
        eqlIgnoreCaseAscii(proto, "http:") ||
        eqlIgnoreCaseAscii(proto, "https:") ||
        eqlIgnoreCaseAscii(proto, "ftp:") ||
        eqlIgnoreCaseAscii(proto, "gopher:") ||
        eqlIgnoreCaseAscii(proto, "file:");
}

/// Match `^([a-z0-9.+-]+:)` case-insensitively. Returns the slice length if matched.
fn matchProtocol(rest: []const u8) -> usize? {
    let i: usize = 0;
    while (i < rest.len && isProtoChar(rest[i])) {
        i += 1;
    }
    if (i > 0 && i < rest.len && rest[i] == ':') {
        return i + 1;
    }
    return null;
}

/// Match `^\/\/[^@\/]+@[^@\/]+` for user@host relative URLs.
fn matchesDoubleSlashAuth(rest: []const u8) -> bool {
    if (rest.len < 5 || rest[0] != '/' || rest[1] != '/') {
        return false;
    }
    let i: usize = 2;
    let left_len: usize = 0;
    while (i < rest.len && rest[i] != '@' && rest[i] != '/') {
        left_len += 1;
        i += 1;
    }
    if (left_len == 0 || i >= rest.len || rest[i] != '@') {
        return false;
    }
    i += 1;
    let right_len: usize = 0;
    while (i < rest.len && rest[i] != '@' && rest[i] != '/') {
        right_len += 1;
        i += 1;
    }
    return right_len > 0;
}

/// Check if a hostname label matches `^[+a-z0-9A-Z_-]{0,63}$` (optionally
/// treating non-ASCII bytes as `'x'`).
fn isValidHostnamePart(part: []const u8, allow_non_ascii: bool) -> bool {
    if (part.len > 63) { return false; }
    let i: usize = 0;
    while (i < part.len) {
        const ch = part[i];
        if (!isHostnamePartChar(ch)) {
            if (!(allow_non_ascii && ch > 127)) {
                return false;
            }
        }
        i += 1;
    }
    return true;
}

/// Match `^([+a-z0-9A-Z_-]{0,63})(.*)$`, returning the length of group 1.
fn hostnamePartStartLen(part: []const u8) -> usize {
    let i: usize = 0;
    const limit: usize = if (part.len < 63) { part.len } else { 63 };
    while (i < limit && isHostnamePartChar(part[i])) {
        i += 1;
    }
    return i;
}

/// Parsed URL components matching upstream `mdurl` `Url`.
pub struct Url {
    pub protocol: ([]const u8)? = null,
    pub slashes: bool = false,
    pub auth: ([]const u8)? = null,
    pub port: ([]const u8)? = null,
    pub hostname: ([]const u8)? = null,
    pub hash: ([]const u8)? = null,
    pub search: ([]const u8)? = null,
    pub pathname: ([]const u8)? = null,
    // Internal owned buffers allocated only when hostname label validation splits a part.
    alloc: std.mem.Allocator? = null,
    owned_hostname: ([]u8)? = null,
    owned_rest: ([]u8)? = null,

    /// Construct an empty `Url` with all fields set to `null` / `false`.
    pub static fn init() -> Url {
        return Url {};
    }

    /// Free any internal buffers allocated during `parse()`.
    pub fn deinit(*_) {
        if (_.alloc != null) {
            const a = _.alloc.?;
            if (_.owned_hostname != null) {
                a.free(_.owned_hostname.?);
                _.owned_hostname = null;
            }
            if (_.owned_rest != null) {
                a.free(_.owned_rest.?);
                _.owned_rest = null;
            }
            _.alloc = null;
        }
    }

    /// Split trailing `:[0-9]*$` port from `host` and populate `port` & `hostname`.
    pub fn parseHost(*_, host_in: []const u8) {
        let host = host_in;
        // Match `:[0-9]*$` from the end.
        if (host.len > 0) {
            let i: usize = host.len;
            while (i > 0 && host[i - 1] >= '0' && host[i - 1] <= '9') {
                i -= 1;
            }
            if (i > 0 && host[i - 1] == ':') {
                const port_slice = host[i - 1..host.len];
                if (port_slice.len > 1) {
                    _.port = port_slice[1..port_slice.len];
                }
                host = host[0..i - 1];
            }
        }
        if (host.len > 0) {
            _.hostname = host;
        }
    }
}

/// Fast-path matcher for `^(\/\/?(?!\/)[^\?\s]*)(\?[^\s]*)?$`.
fn tryParseSimplePath(u: *Url, rest: []const u8) -> bool {
    if (rest.len == 0 || rest[0] != '/') {
        return false;
    }
    let idx: usize = 1;
    if (idx < rest.len && rest[idx] == '/') {
        idx += 1;
        // Negative lookahead `(?!\/)`: cannot have 3+ leading slashes.
        if (idx < rest.len && rest[idx] == '/') {
            return false;
        }
    }

    let qm_pos: usize? = null;
    while (idx < rest.len) {
        const ch = rest[idx];
        if (isWhitespace(ch)) {
            return false;
        }
        if (ch == '?' && qm_pos == null) {
            qm_pos = idx;
            break;
        }
        idx += 1;
    }

    if (qm_pos != null) {
        const q = qm_pos.?;
        let s_idx: usize = q + 1;
        while (s_idx < rest.len) {
            if (isWhitespace(rest[s_idx])) {
                return false;
            }
            s_idx += 1;
        }
        u.pathname = rest[0..q];
        u.search = rest[q..rest.len];
    } else {
        u.pathname = rest;
    }
    return true;
}

/// Parse a URL string into a `Url` struct (1:1 port of `mdurl/lib/parse.mjs`).
///
/// Set `slashes_denote_host = true` to treat `//foo/bar` as `{ slashes: true, hostname: "foo", pathname: "/bar" }`.
pub fn parse(allocator: std.mem.Allocator, url_str: []const u8, slashes_denote_host: bool) -> !Url {
    let u = Url.init();
    u.alloc = allocator;

    // Trim leading/trailing whitespace before proceeding.
    let rest = trimAsciiWhitespace(url_str);

    // Fast path for simple paths without `#`.
    if (!slashes_denote_host && indexOfByte(url_str, '#') == null) {
        if (tryParseSimplePath(&u, rest)) {
            return u;
        }
    }

    let proto: ([]const u8)? = null;
    const proto_len = matchProtocol(rest);
    if (proto_len != null) {
        const plen = proto_len.?;
        proto = rest[0..plen];
        u.protocol = proto;
        rest = rest[plen..rest.len];
    }

    let has_slashes: bool = false;
    if (slashes_denote_host || proto != null || matchesDoubleSlashAuth(rest)) {
        has_slashes = rest.len >= 2 && rest[0] == '/' && rest[1] == '/';
        const proto_is_hostless = if (proto != null) { isHostlessProtocol(proto.?) } else { false };
        if (has_slashes && !proto_is_hostless) {
            rest = rest[2..rest.len];
            u.slashes = true;
        }
    }

    const proto_is_hostless2 = if (proto != null) { isHostlessProtocol(proto.?) } else { false };
    const proto_is_slashed = if (proto != null) { isSlashedProtocol(proto.?) } else { false };

    if (!proto_is_hostless2 && (has_slashes || (proto != null && !proto_is_slashed))) {
        // Find the first instance of any hostEndingChars.
        let host_end: usize? = null;
        let hi: usize = 0;
        while (hi < HOST_ENDING_CHARS.len) {
            const hec = indexOfByte(rest, HOST_ENDING_CHARS[hi]);
            if (hec != null) {
                if (host_end == null || hec.? < host_end.?) {
                    host_end = hec.?;
                }
            }
            hi += 1;
        }

        // Locate `@` for auth portion.
        let at_sign: usize? = null;
        if (host_end == null) {
            if (rest.len > 0) {
                at_sign = lastIndexOfByteUpTo(rest, '@', rest.len - 1);
            }
        } else {
            at_sign = lastIndexOfByteUpTo(rest, '@', host_end.?);
        }

        if (at_sign != null) {
            const at_pos = at_sign.?;
            u.auth = rest[0..at_pos];
            rest = rest[at_pos + 1..rest.len];
        }

        // The host is everything to the left of the first non-host char.
        host_end = null;
        let ni: usize = 0;
        while (ni < NON_HOST_CHARS.len) {
            const hec = indexOfByte(rest, NON_HOST_CHARS[ni]);
            if (hec != null) {
                if (host_end == null || hec.? < host_end.?) {
                    host_end = hec.?;
                }
            }
            ni += 1;
        }

        let end_idx: usize = if (host_end != null) { host_end.? } else { rest.len };
        if (end_idx > 0 && rest[end_idx - 1] == ':') {
            end_idx -= 1;
        }

        const host = rest[0..end_idx];
        rest = rest[end_idx..rest.len];

        // Pull out port & hostname.
        u.parseHost(host);

        // Even if empty, hostname must be present when host section exists.
        if (u.hostname == null) {
            u.hostname = "";
        }

        const hn = u.hostname.?;
        const ipv6_hostname = hn.len >= 2 && hn[0] == '[' && hn[hn.len - 1] == ']';

        // Validate dot-separated hostname labels.
        if (!ipv6_hostname && hn.len > 0) {
            let label_start: usize = 0;
            while (label_start <= hn.len) {
                let label_end: usize = label_start;
                while (label_end < hn.len && hn[label_end] != '.') {
                    label_end += 1;
                }
                const part = hn[label_start..label_end];
                if (part.len > 0 && !isValidHostnamePart(part, false) && !isValidHostnamePart(part, true)) {
                    const valid_prefix = if (label_start > 0) { hn[0..label_start - 1] } else { "" };
                    const bit_len = hostnamePartStartLen(part);
                    const bit1 = part[0..bit_len];
                    const bit2 = part[bit_len..part.len];
                    const trailing_parts = if (label_end < hn.len) { hn[label_end..hn.len] } else { "" };

                    // Reconstruct `hostname = validParts.join('.')`
                    let hn_buf: std.ArrayListUnmanaged(u8) = .{};
                    errdefer hn_buf.deinit(allocator);
                    if (valid_prefix.len > 0) {
                        try hn_buf.appendSlice(allocator, valid_prefix);
                        try hn_buf.append(allocator, '.');
                    }
                    try hn_buf.appendSlice(allocator, bit1);
                    const owned_hn = try hn_buf.toOwnedSlice(allocator);
                    u.owned_hostname = owned_hn;
                    u.hostname = owned_hn;

                    // Reconstruct `rest = notHost.join('.') + rest`
                    let rest_buf: std.ArrayListUnmanaged(u8) = .{};
                    errdefer rest_buf.deinit(allocator);
                    try rest_buf.appendSlice(allocator, bit2);
                    try rest_buf.appendSlice(allocator, trailing_parts);
                    try rest_buf.appendSlice(allocator, rest);
                    const owned_r = try rest_buf.toOwnedSlice(allocator);
                    u.owned_rest = owned_r;
                    rest = owned_r;
                    break;
                }
                if (label_end >= hn.len) {
                    break;
                }
                label_start = label_end + 1;
            }
        }

        if (u.hostname != null && u.hostname.?.len > HOSTNAME_MAX_LEN) {
            u.hostname = "";
        }

        // Strip `[` and `]` from IPv6 hostname.
        if (ipv6_hostname && u.hostname != null) {
            const h = u.hostname.?;
            if (h.len >= 2) {
                u.hostname = h[1..h.len - 1];
            }
        }
    }

    // Chop off `#hash` and `?search` from the tail first.
    const hash_pos = indexOfByte(rest, '#');
    if (hash_pos != null) {
        const hp = hash_pos.?;
        u.hash = rest[hp..rest.len];
        rest = rest[0..hp];
    }

    const qm_pos = indexOfByte(rest, '?');
    if (qm_pos != null) {
        const qp = qm_pos.?;
        u.search = rest[qp..rest.len];
        rest = rest[0..qp];
    }

    if (rest.len > 0) {
        u.pathname = rest;
    }

    if (proto != null && isSlashedProtocolIgnoreCase(proto.?) && u.hostname != null && u.pathname == null) {
        u.pathname = "";
    }

    return u;
}

/// Convenience wrapper for `parse(allocator, url_str, false)`.
pub fn parseDefault(allocator: std.mem.Allocator, url_str: []const u8) -> !Url {
    return parse(allocator, url_str, false);
}

// ============================================================================
// format (lib/format.mjs)
// ============================================================================

/// Format a parsed `Url` back into a URL string (1:1 port of `mdurl/lib/format.mjs`).
pub fn format(allocator: std.mem.Allocator, url: Url) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    if (url.protocol != null) {
        try out.appendSlice(allocator, url.protocol.?);
    }
    if (url.slashes) {
        try out.appendSlice(allocator, "//");
    }
    if (url.auth != null && url.auth.?.len > 0) {
        try out.appendSlice(allocator, url.auth.?);
        try out.append(allocator, '@');
    }
    if (url.hostname != null) {
        const hn = url.hostname.?;
        if (indexOfByte(hn, ':') != null) {
            // IPv6 address
            try out.append(allocator, '[');
            try out.appendSlice(allocator, hn);
            try out.append(allocator, ']');
        } else {
            try out.appendSlice(allocator, hn);
        }
    }
    if (url.port != null && url.port.?.len > 0) {
        try out.append(allocator, ':');
        try out.appendSlice(allocator, url.port.?);
    }
    if (url.pathname != null) {
        try out.appendSlice(allocator, url.pathname.?);
    }
    if (url.search != null) {
        try out.appendSlice(allocator, url.search.?);
    }
    if (url.hash != null) {
        try out.appendSlice(allocator, url.hash.?);
    }

    return out.toOwnedSlice(allocator);
}
