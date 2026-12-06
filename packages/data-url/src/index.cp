// Source: crates.io/data-url@0.3.2 (https://github.com/servo/rust-url, MIT OR Apache-2.0) | Upstream LOC: 772 -> CP LOC: 986 (127.7%)
//
// Processing of `data:` URLs according to the WHATWG Fetch Standard
// (https://fetch.spec.whatwg.org/#data-urls), including WHATWG MIME Sniffing
// Standard parsing/serialization and WHATWG forgiving-base64 decoding.
//
// 1:1 port of Rust `data-url` v0.3.2 (`lib.rs`, `forgiving_base64.rs`, `mime.rs`).

const std = @import("std");

// ============================================================================
// String / Byte Utilities
// ============================================================================

/// Returns `true` if two byte slices are equal.
pub fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Converts an ASCII uppercase byte to lowercase; leaves other bytes unchanged.
pub fn toAsciiLowerByte(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

/// Case-insensitive ASCII byte equality.
pub fn eqIgnoreAsciiCaseByte(a: u8, b: u8): bool {
    return toAsciiLowerByte(a) == toAsciiLowerByte(b);
}

/// Allocates a lowercased ASCII copy of `s`.
pub fn toAsciiLowerAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) {
        out[i] = toAsciiLowerByte(s[i]);
        i += 1;
    }
    return out;
}

/// Decodes a single ASCII hex digit (`0-9`, `a-f`, `A-F`), or returns `null`.
pub fn hexDigitValue(b: u8): u8? {
    if (b >= '0' && b <= '9') {
        return b - '0';
    }
    if (b >= 'a' && b <= 'f') {
        return b - 'a' + 10;
    }
    if (b >= 'A' && b <= 'F') {
        return b - 'A' + 10;
    }
    return null;
}

/// Uppercase hexadecimal digits for percent-encoding.
const HEX_UPPER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// Appends `%XX` uppercase percent-encoding of `byte` to `out`.
pub fn percentEncodeByte(allocator: std.mem.Allocator, byte: u8, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.append(allocator, '%');
    const hi: usize = @as(usize, byte >> 4);
    const lo: usize = @as(usize, byte & 0x0F);
    try out.append(allocator, HEX_UPPER[hi]);
    try out.append(allocator, HEX_UPPER[lo]);
}

// ============================================================================
// Forgiving Base64 (`forgiving_base64.rs`)
// https://infra.spec.whatwg.org/#forgiving-base64-decode
// ============================================================================

/// Error kind for invalid forgiving-base64 input (`InvalidBase64Details`).
pub enum InvalidBase64Kind {
    UnexpectedSymbol,
    AlphabetSymbolAfterPadding,
    LoneAlphabetSymbol,
    Padding,
}

/// Detailed base64 decoding error mirroring `forgiving_base64::InvalidBase64`.
pub struct InvalidBase64 {
    pub kind: InvalidBase64Kind,
    pub code_point: u8,

    /// Creates an `UnexpectedSymbol` error for the given byte.
    pub static fn unexpectedSymbol(cp: u8): InvalidBase64 {
        return InvalidBase64 { kind: .UnexpectedSymbol, code_point: cp };
    }

    /// Creates an `AlphabetSymbolAfterPadding` error.
    pub static fn alphabetSymbolAfterPadding(): InvalidBase64 {
        return InvalidBase64 { kind: .AlphabetSymbolAfterPadding, code_point: 0 };
    }

    /// Creates a `LoneAlphabetSymbol` error.
    pub static fn loneAlphabetSymbol(): InvalidBase64 {
        return InvalidBase64 { kind: .LoneAlphabetSymbol, code_point: 0 };
    }

    /// Creates a `Padding` error.
    pub static fn padding(): InvalidBase64 {
        return InvalidBase64 { kind: .Padding, code_point: 0 };
    }

    /// Formats a human-readable description matching upstream `Display`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .UnexpectedSymbol => try std.fmt.allocPrint(allocator, "symbol with codepoint {d} not expected", .{_.code_point}),
            .AlphabetSymbolAfterPadding => try allocator.dupe(u8, "alphabet symbol present after padding"),
            .LoneAlphabetSymbol => try allocator.dupe(u8, "lone alphabet symbol present"),
            .Padding => try allocator.dupe(u8, "incorrect padding"),
        };
    }
}

/// Error set for forgiving base64 decoding.
pub const Base64Error = error{
    UnexpectedSymbol,
    AlphabetSymbolAfterPadding,
    LoneAlphabetSymbol,
    Padding,
    OutOfMemory,
};

/// RFC 4648 Table 1 base64 decode lookup table (-1 for non-alphabet bytes).
pub const BASE64_DECODE_TABLE: [256]i8 = [
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, -1, -1, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -1, -1, -1,
    -1,  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1,
    -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
];

/// Streaming WHATWG forgiving-base64 decoder (`forgiving_base64::Decoder`).
pub struct Base64Decoder {
    allocator: std.mem.Allocator,
    out: std.ArrayListUnmanaged(u8),
    bit_buffer: u32,
    buffer_bit_length: u8,
    padding_symbols: u8,
    last_err: InvalidBase64?,

    /// Creates a new streaming `Base64Decoder`.
    pub static fn new(allocator: std.mem.Allocator): Base64Decoder {
        return Base64Decoder {
            allocator: allocator,
            out: std.ArrayListUnmanaged(u8).empty,
            bit_buffer: 0,
            buffer_bit_length: 0,
            padding_symbols: 0,
            last_err: null,
        };
    }

    /// Releases the internal output buffer.
    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    /// Returns the detailed `InvalidBase64` error if decoding failed.
    pub fn lastError(): InvalidBase64? {
        return _.last_err;
    }

    /// Feeds a chunk of ASCII-compatible bytes into the forgiving base64 decoder.
    pub fn feed(*_, input: []const u8): Base64Error!void {
        let i: usize = 0;
        while (i < input.len) {
            const byte = input[i];
            const value = BASE64_DECODE_TABLE[@as(usize, byte)];
            if (value < 0) {
                // Remove ASCII whitespace: space, tab, LF, CR, FF
                if (byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == 0x0C) {
                    i += 1;
                    continue;
                }
                if (byte == '=') {
                    if (_.padding_symbols < 255) {
                        _.padding_symbols += 1;
                    }
                    i += 1;
                    continue;
                }
                _.last_err = InvalidBase64.unexpectedSymbol(byte);
                return error.UnexpectedSymbol;
            }
            if (_.padding_symbols > 0) {
                _.last_err = InvalidBase64.alphabetSymbolAfterPadding();
                return error.AlphabetSymbolAfterPadding;
            }
            _.bit_buffer = (_.bit_buffer << 6) | @as(u32, @intCast(value));
            if (_.buffer_bit_length < 18) {
                _.buffer_bit_length += 6;
            } else {
                const b0: u8 = @as(u8, @truncate(_.bit_buffer >> 16));
                const b1: u8 = @as(u8, @truncate(_.bit_buffer >> 8));
                const b2: u8 = @as(u8, @truncate(_.bit_buffer));
                try _.out.append(_.allocator, b0);
                try _.out.append(_.allocator, b1);
                try _.out.append(_.allocator, b2);
                _.buffer_bit_length = 0;
            }
            i += 1;
        }
    }

    /// Finalizes the base64 stream, validating trailing bits and padding.
    pub fn finish(*_): Base64Error!void {
        if (_.buffer_bit_length == 0 && _.padding_symbols == 0) {
            return;
        }
        if (_.buffer_bit_length == 12 && (_.padding_symbols == 2 || _.padding_symbols == 0)) {
            const b0: u8 = @as(u8, @truncate(_.bit_buffer >> 4));
            try _.out.append(_.allocator, b0);
            return;
        }
        if (_.buffer_bit_length == 18 && (_.padding_symbols == 1 || _.padding_symbols == 0)) {
            const b0: u8 = @as(u8, @truncate(_.bit_buffer >> 10));
            const b1: u8 = @as(u8, @truncate(_.bit_buffer >> 2));
            try _.out.append(_.allocator, b0);
            try _.out.append(_.allocator, b1);
            return;
        }
        if (_.buffer_bit_length == 6) {
            _.last_err = InvalidBase64.loneAlphabetSymbol();
            return error.LoneAlphabetSymbol;
        }
        _.last_err = InvalidBase64.padding();
        return error.Padding;
    }

    /// Takes ownership of the decoded byte slice.
    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.out.toOwnedSlice(_.allocator);
    }
}

/// Decodes an ASCII-compatible byte slice using WHATWG forgiving-base64 (`forgiving_base64::decode_to_vec`).
pub fn forgivingBase64DecodeToVec(allocator: std.mem.Allocator, input: []const u8): Base64Error![]u8 {
    let decoder = Base64Decoder.new(allocator);
    errdefer decoder.deinit();
    try decoder.feed(input);
    try decoder.finish();
    return try decoder.toOwnedSlice();
}

// ============================================================================
// MIME Type Parsing & Serialization (`mime.rs`)
// https://mimesniff.spec.whatwg.org/#mime-type-representation
// ============================================================================

/// HTTP token code-point lookup table (RFC 7230 / WHATWG MIME Sniffing Standard).
pub const IS_HTTP_TOKEN: [256]bool = [
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, true,  false, true,  true,  true,  true,  true,  false, false, true,  true,  false, true,  true,  false,
    true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  false, false, false, false, false, false,
    false, true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,
    true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  false, false, false, true,  true,
    true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,
    true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  true,  false, true,  false, true,  false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
    false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
];

/// Returns `true` if `b` is HTTP whitespace (`' '`, `'\t'`, `'\n'`, `'\r'`).
pub fn isHttpWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

/// Returns `true` if every byte in `s` is an HTTP token code point.
pub fn onlyHttpTokenCodePoints(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (!IS_HTTP_TOKEN[@as(usize, s[i])]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if every codepoint in `s` is an HTTP quoted-string token code point
/// (`'\t'`, `0x20..=0x7E`, or `0x80..=0xFF`).
pub fn validMimeValue(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch return false;
        if (i + seq_len > s.len) {
            return false;
        }
        const cp = std.unicode.utf8Decode(s[i..i + seq_len]) catch return false;
        const ok = (cp == '\t') || (cp >= 0x20 && cp <= 0x7E) || (cp >= 0x80 && cp <= 0xFF);
        if (!ok) {
            return false;
        }
        i += seq_len;
    }
    return true;
}

/// Trims leading HTTP whitespace bytes.
fn trimStartHttpWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isHttpWhitespace(s[start])) {
        start += 1;
    }
    return s[start..];
}

/// Trims trailing HTTP whitespace bytes.
fn trimEndHttpWhitespace(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && isHttpWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[0..end];
}

/// Trims leading and trailing HTTP whitespace bytes.
fn trimHttpWhitespace(s: []const u8): []const u8 {
    return trimEndHttpWhitespace(trimStartHttpWhitespace(s));
}

/// Splits `s` at the first occurrence of `sep`.
struct Split2Result {
    first: []const u8,
    rest: ([]const u8)?,
}

fn split2(s: []const u8, sep: u8): Split2Result {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == sep) {
            return Split2Result {
                first: s[0..i],
                rest: s[i + 1..],
            };
        }
        i += 1;
    }
    return Split2Result {
        first: s,
        rest: null,
    };
}

/// A `(name, value)` MIME parameter pair.
pub struct MimeParam {
    pub name: []u8,
    pub value: []u8,
}

/// Error set for MIME parsing (`MimeParsingError`).
pub const MimeParsingError = error{
    InvalidMimeType,
    OutOfMemory,
};

/// WHATWG MIME type representation (`mime::Mime`).
pub struct Mime {
    allocator: std.mem.Allocator,
    pub type_: []u8,
    pub subtype: []u8,
    pub parameters: std.ArrayListUnmanaged(MimeParam),

    /// Constructs a new `Mime` with `type_name`, `sub_name`, and an empty parameter list.
    pub static fn new(allocator: std.mem.Allocator, type_name: []const u8, sub_name: []const u8): !Mime {
        const t = try allocator.dupe(u8, type_name);
        errdefer allocator.free(t);
        const st = try allocator.dupe(u8, sub_name);
        return Mime {
            allocator: allocator,
            type_: t,
            subtype: st,
            parameters: std.ArrayListUnmanaged(MimeParam).empty,
        };
    }

    /// Parses a MIME type string according to https://mimesniff.spec.whatwg.org/#parsing-a-mime-type.
    pub static fn fromStr(allocator: std.mem.Allocator, s: []const u8): MimeParsingError!Mime {
        const trimmed = trimHttpWhitespace(s);
        const s1 = split2(trimmed, '/');
        if (!onlyHttpTokenCodePoints(s1.first) || s1.first.len == 0) {
            return error.InvalidMimeType;
        }
        const after_slash = s1.rest orelse return error.InvalidMimeType;
        const s2 = split2(after_slash, ';');
        const sub_trimmed = trimEndHttpWhitespace(s2.first);
        if (!onlyHttpTokenCodePoints(sub_trimmed) || sub_trimmed.len == 0) {
            return error.InvalidMimeType;
        }

        const type_lower = try toAsciiLowerAlloc(allocator, s1.first);
        errdefer allocator.free(type_lower);
        const sub_lower = try toAsciiLowerAlloc(allocator, sub_trimmed);
        errdefer allocator.free(sub_lower);

        let params = std.ArrayListUnmanaged(MimeParam).empty;
        errdefer {
            let k: usize = 0;
            while (k < params.items.len) {
                allocator.free(params.items[k].name);
                allocator.free(params.items[k].value);
                k += 1;
            }
            params.deinit(allocator);
        }

        if (rest := s2.rest) {
            try parseMimeParameters(allocator, rest, &params);
        }

        return Mime {
            allocator: allocator,
            type_: type_lower,
            subtype: sub_lower,
            parameters: params,
        };
    }

    /// Releases all owned strings and parameter entries.
    pub fn deinit(*_) {
        _.allocator.free(_.type_);
        _.allocator.free(_.subtype);
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            _.allocator.free(_.parameters.items[i].name);
            _.allocator.free(_.parameters.items[i].value);
            i += 1;
        }
        _.parameters.deinit(_.allocator);
    }

    /// Deep-clones this `Mime` instance.
    pub fn clone(allocator: std.mem.Allocator): !Mime {
        let out = try Mime.new(allocator, _.type_, _.subtype);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            const n = try allocator.dupe(u8, _.parameters.items[i].name);
            errdefer allocator.free(n);
            const v = try allocator.dupe(u8, _.parameters.items[i].value);
            try out.parameters.append(allocator, MimeParam { name: n, value: v });
            i += 1;
        }
        return out;
    }

    /// Returns `true` if this `Mime` matches `type_name` and `sub_name` regardless of parameters.
    pub fn matches(type_name: []const u8, sub_name: []const u8): bool {
        return sliceEq(_.type_, type_name) && sliceEq(_.subtype, sub_name);
    }

    /// Returns the value of parameter `param_name`, or `null` if absent.
    pub fn getParameter(param_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            if (sliceEq(_.parameters.items[i].name, param_name)) {
                return _.parameters.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Checks structural equality with another `Mime`.
    pub fn eq(other: Mime): bool {
        if (!sliceEq(_.type_, other.type_) || !sliceEq(_.subtype, other.subtype)) {
            return false;
        }
        if (_.parameters.items.len != other.parameters.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            if (!sliceEq(_.parameters.items[i].name, other.parameters.items[i].name)) {
                return false;
            }
            if (!sliceEq(_.parameters.items[i].value, other.parameters.items[i].value)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Serializes this `Mime` according to https://mimesniff.spec.whatwg.org/#serializing-a-mime-type.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.type_);
        try out.append(allocator, '/');
        try out.appendSlice(allocator, _.subtype);
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            const param = _.parameters.items[i];
            try out.append(allocator, ';');
            try out.appendSlice(allocator, param.name);
            try out.append(allocator, '=');
            if (onlyHttpTokenCodePoints(param.value) && param.value.len > 0) {
                try out.appendSlice(allocator, param.value);
            } else {
                try out.append(allocator, '"');
                let j: usize = 0;
                while (j < param.value.len) {
                    const b = param.value[j];
                    if (b == '"' || b == '\\') {
                        try out.append(allocator, '\\');
                    }
                    try out.append(allocator, b);
                    j += 1;
                }
                try out.append(allocator, '"');
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn containsParam(params: []const MimeParam, name_lower: []const u8): bool {
    let i: usize = 0;
    while (i < params.len) {
        if (sliceEq(params[i].name, name_lower)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Parses semicolon-separated MIME parameters (supporting quoted strings with escapes).
fn parseMimeParameters(
    allocator: std.mem.Allocator,
    input: []const u8,
    params: *std.ArrayListUnmanaged(MimeParam),
): !void {
    let pos: usize = 0;
    while (pos <= input.len) {
        // Advance past leading HTTP whitespace
        while (pos < input.len && isHttpWhitespace(input[pos])) {
            pos += 1;
        }
        if (pos >= input.len) {
            break;
        }

        // Scan parameter name up to ';' or '='
        const name_start = pos;
        while (pos < input.len && input[pos] != ';' && input[pos] != '=') {
            pos += 1;
        }
        const raw_name = input[name_start..pos];

        if (pos >= input.len) {
            break;
        }
        if (input[pos] == ';') {
            pos += 1;
            continue;
        }

        // Consume '='
        pos += 1;
        const name_lower = try toAsciiLowerAlloc(allocator, raw_name);
        let name_kept = false;
        defer {
            if (!name_kept) {
                allocator.free(name_lower);
            }
        }

        const name_valid = raw_name.len > 0 && onlyHttpTokenCodePoints(raw_name) && !containsParam(params.items, name_lower);

        if (pos < input.len && input[pos] == '"') {
            // Quoted-string parameter value
            pos += 1;
            let unescaped = std.ArrayListUnmanaged(u8).empty;
            errdefer unescaped.deinit(allocator);
            while (pos < input.len) {
                const b = input[pos];
                if (b == '"') {
                    pos += 1;
                    break;
                }
                if (b == '\\') {
                    pos += 1;
                    if (pos < input.len) {
                        try unescaped.append(allocator, input[pos]);
                        pos += 1;
                    } else {
                        try unescaped.append(allocator, '\\');
                    }
                } else {
                    try unescaped.append(allocator, b);
                    pos += 1;
                }
            }
            // Skip any trailing garbage until next ';'
            while (pos < input.len && input[pos] != ';') {
                pos += 1;
            }
            if (pos < input.len && input[pos] == ';') {
                pos += 1;
            }
            if (!name_valid || !validMimeValue(unescaped.items)) {
                unescaped.deinit(allocator);
                continue;
            }
            const val_owned = try unescaped.toOwnedSlice(allocator);
            name_kept = true;
            try params.append(allocator, MimeParam { name: name_lower, value: val_owned });
        } else {
            // Unquoted parameter value up to next ';'
            const val_start = pos;
            while (pos < input.len && input[pos] != ';') {
                pos += 1;
            }
            const raw_val = trimEndHttpWhitespace(input[val_start..pos]);
            if (pos < input.len && input[pos] == ';') {
                pos += 1;
            }
            if (raw_val.len == 0 || !name_valid || !validMimeValue(raw_val)) {
                continue;
            }
            const val_owned = try allocator.dupe(u8, raw_val);
            name_kept = true;
            try params.append(allocator, MimeParam { name: name_lower, value: val_owned });
        }
    }
}

// ============================================================================
// DataUrl & FragmentIdentifier (`lib.rs`)
// https://fetch.spec.whatwg.org/#data-urls
// ============================================================================

/// Error kind returned when parsing a `data:` URL fails (`DataUrlError`).
pub enum DataUrlErrorKind {
    NotADataUrl,
    NoComma,
}

/// Returns the upstream `Display` message for `DataUrlErrorKind`.
pub fn dataUrlErrorMessage(kind: DataUrlErrorKind): []const u8 {
    return switch (kind) {
        .NotADataUrl => "not a valid data url",
        .NoComma => "data url is missing comma delimiting attributes and body",
    };
}

/// Error set for `DataUrl.process`.
pub const DataUrlError = error{
    NotADataUrl,
    NoComma,
    OutOfMemory,
};

/// The URL's fragment identifier (after `#`), mirroring `data_url::FragmentIdentifier`.
pub struct FragmentIdentifier {
    raw: []const u8,

    /// Constructs a `FragmentIdentifier` wrapping `raw_fragment`.
    pub static fn new(raw_fragment: []const u8): FragmentIdentifier {
        return FragmentIdentifier { raw: raw_fragment };
    }

    /// Returns the raw (unencoded) fragment slice.
    pub fn asRaw(): []const u8 {
        return _.raw;
    }

    /// Returns the percent-encoded fragment identifier, matching a parsed WHATWG URL.
    pub fn toPercentEncoded(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.raw.len) {
            const byte = _.raw[i];
            if (byte == '\t' || byte == '\n' || byte == '\r') {
                i += 1;
                continue;
            }
            if (byte <= ' ' || byte == '"' || byte == '<' || byte == '>' || byte == '`' || byte >= 0x7F) {
                try percentEncodeByte(allocator, byte, &out);
            } else {
                try out.append(allocator, byte);
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Decoded `DataUrl` result containing the owned body bytes and optional `FragmentIdentifier`.
pub struct DecodedDataUrl {
    pub body: []u8,
    pub fragment: FragmentIdentifier?,

    /// Frees the owned `body` slice.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.body);
    }
}

/// Parsed `data:` URL ready for body decoding (`data_url::DataUrl`).
pub struct DataUrl {
    mime_type: Mime,
    base64: bool,
    encoded_body_plus_fragment: []const u8,

    /// Processes a `data:` URL string according to https://fetch.spec.whatwg.org/#data-url-processor.
    pub static fn process(allocator: std.mem.Allocator, input: []const u8): DataUrlError!DataUrl {
        const after_colon = pretendParseDataUrl(input) orelse return error.NotADataUrl;
        const comma = findCommaBeforeFragment(after_colon) orelse return error.NoComma;
        const header = try parseHeader(allocator, comma.first);
        return DataUrl {
            mime_type: header.mime_type,
            base64: header.base64,
            encoded_body_plus_fragment: comma.second,
        };
    }

    /// Releases the internal `Mime` resources.
    pub fn deinit(*_) {
        _.mime_type.deinit();
    }

    /// Returns a pointer to the parsed `Mime` type.
    pub fn mimeType(*_): *const Mime {
        return &_.mime_type;
    }

    /// Returns `true` if the `data:` URL has a `;base64` header suffix.
    pub fn isBase64(): bool {
        return _.base64;
    }

    /// Decodes the body into an owned byte slice and returns any `FragmentIdentifier`.
    pub fn decodeToVec(allocator: std.mem.Allocator): Base64Error!DecodedDataUrl {
        if (_.base64) {
            return try decodeWithBase64(allocator, _.encoded_body_plus_fragment);
        }
        return try decodeWithoutBase64(allocator, _.encoded_body_plus_fragment);
    }
}

/// Trims C0 controls/spaces and strips case-insensitive `data:` (ignoring ASCII tabs/newlines).
fn pretendParseDataUrl(input: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start < input.len && input[start] <= ' ') {
        start += 1;
    }
    let end = input.len;
    while (end > start && input[end - 1] <= ' ') {
        end -= 1;
    }
    const trimmed = input[start..end];

    let idx: usize = 0;
    const expected = "data:";
    let matched: usize = 0;
    while (matched < 5) {
        while (idx < trimmed.len && (trimmed[idx] == '\t' || trimmed[idx] == '\n' || trimmed[idx] == '\r')) {
            idx += 1;
        }
        if (idx >= trimmed.len) {
            return null;
        }
        if (matched < 4) {
            if (!eqIgnoreAsciiCaseByte(trimmed[idx], expected[matched])) {
                return null;
            }
        } else {
            if (trimmed[idx] != ':') {
                return null;
            }
        }
        idx += 1;
        matched += 1;
    }
    return trimmed[idx..];
}

struct SlicePair {
    first: []const u8,
    second: []const u8,
}

fn findCommaBeforeFragment(after_colon: []const u8): SlicePair? {
    let i: usize = 0;
    while (i < after_colon.len) {
        if (after_colon[i] == ',') {
            return SlicePair {
                first: after_colon[0..i],
                second: after_colon[i + 1..],
            };
        }
        if (after_colon[i] == '#') {
            break;
        }
        i += 1;
    }
    return null;
}

/// Removes a trailing `;base64` suffix (case-insensitive, ignoring ASCII tabs/newlines and spaces before `base64`).
fn removeBase64Suffix(s: []const u8): ([]const u8)? {
    let idx = s.len;
    const target = "46esab"; // "base64" reversed
    let m: usize = 0;
    while (m < 6) {
        while (idx > 0 && (s[idx - 1] == '\t' || s[idx - 1] == '\n' || s[idx - 1] == '\r')) {
            idx -= 1;
        }
        if (idx == 0) {
            return null;
        }
        idx -= 1;
        if (m < 2) {
            if (s[idx] != target[m]) {
                return null;
            }
        } else {
            if (!eqIgnoreAsciiCaseByte(s[idx], target[m])) {
                return null;
            }
        }
        m += 1;
    }
    // Skip spaces, tabs, and newlines before ';'
    while (idx > 0 && (s[idx - 1] == ' ' || s[idx - 1] == '\t' || s[idx - 1] == '\n' || s[idx - 1] == '\r')) {
        idx -= 1;
    }
    if (idx == 0 || s[idx - 1] != ';') {
        return null;
    }
    idx -= 1;
    return s[0..idx];
}

struct ParsedHeader {
    mime_type: Mime,
    base64: bool,
}

fn parseHeader(allocator: std.mem.Allocator, from_colon_to_comma: []const u8): !ParsedHeader {
    const trimmed = trimHttpWhitespace(from_colon_to_comma);
    let base64 = false;
    let mime_raw = trimmed;
    if (without_b64 := removeBase64Suffix(trimmed)) {
        base64 = true;
        mime_raw = without_b64;
    }

    let encoded = std.ArrayListUnmanaged(u8).empty;
    defer encoded.deinit(allocator);
    if (mime_raw.len > 0 && mime_raw[0] == ';') {
        try encoded.appendSlice(allocator, "text/plain");
    }
    let in_query = false;
    let i: usize = 0;
    while (i < mime_raw.len) {
        const byte = mime_raw[i];
        if (byte == '\t' || byte == '\n' || byte == '\r') {
            i += 1;
            continue;
        }
        if (byte <= 0x1F || byte >= 0x7F) {
            try percentEncodeByte(allocator, byte, &encoded);
        } else if (in_query && (byte == ' ' || byte == '"' || byte == '<' || byte == '>')) {
            try percentEncodeByte(allocator, byte, &encoded);
        } else if (byte == '?') {
            in_query = true;
            try encoded.append(allocator, '?');
        } else {
            try encoded.append(allocator, byte);
        }
        i += 1;
    }

    const parsed_mime = Mime.fromStr(allocator, encoded.items) catch {
        let fallback = try Mime.new(allocator, "text", "plain");
        errdefer fallback.deinit();
        const k = try allocator.dupe(u8, "charset");
        errdefer allocator.free(k);
        const v = try allocator.dupe(u8, "US-ASCII");
        try fallback.parameters.append(allocator, MimeParam { name: k, value: v });
        return ParsedHeader { mime_type: fallback, base64: base64 };
    };
    return ParsedHeader { mime_type: parsed_mime, base64: base64 };
}

/// Percent-decodes the body up to `#`, ignoring ASCII tabs/newlines.
fn decodeWithoutBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: []const u8): !DecodedDataUrl {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let slice_start: usize = 0;
    let i: usize = 0;
    while (i < encoded_body_plus_fragment.len) {
        const byte = encoded_body_plus_fragment[i];
        if (byte == '%' || byte == '#' || byte == '\t' || byte == '\n' || byte == '\r') {
            if (i > slice_start) {
                try out.appendSlice(allocator, encoded_body_plus_fragment[slice_start..i]);
                slice_start = i;
            }
            if (byte == '%') {
                if (i + 2 < encoded_body_plus_fragment.len) {
                    const hi_opt = hexDigitValue(encoded_body_plus_fragment[i + 1]);
                    const lo_opt = hexDigitValue(encoded_body_plus_fragment[i + 2]);
                    if (hi := hi_opt) {
                        if (lo := lo_opt) {
                            const decoded_byte: u8 = (hi * 16) + lo;
                            try out.append(allocator, decoded_byte);
                            slice_start = i + 3;
                            i += 3;
                            continue;
                        }
                    }
                }
            } else if (byte == '#') {
                const owned = try out.toOwnedSlice(allocator);
                return DecodedDataUrl {
                    body: owned,
                    fragment: FragmentIdentifier.new(encoded_body_plus_fragment[i + 1..]),
                };
            } else {
                slice_start = i + 1;
            }
        }
        i += 1;
    }
    if (slice_start < encoded_body_plus_fragment.len) {
        try out.appendSlice(allocator, encoded_body_plus_fragment[slice_start..]);
    }
    const owned = try out.toOwnedSlice(allocator);
    return DecodedDataUrl {
        body: owned,
        fragment: null,
    };
}

/// Composes `decodeWithoutBase64` with `forgivingBase64DecodeToVec`.
fn decodeWithBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: []const u8): Base64Error!DecodedDataUrl {
    const raw = try decodeWithoutBase64(allocator, encoded_body_plus_fragment);
    defer allocator.free(raw.body);
    const decoded = try forgivingBase64DecodeToVec(allocator, raw.body);
    return DecodedDataUrl {
        body: decoded,
        fragment: raw.fragment,
    };
}
