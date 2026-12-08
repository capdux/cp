import { Base64 } from "cap:encoding";
const std = @import("std");

pub const DEFAULT_ALPHABET: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";

pub err ThingiesError {
    InvalidEmail,
    InvalidBase64,
    LockTimeout,
    AlreadySettled,
    CapacityExceeded,
}

/// Encodes a byte slice to standard Base64.
pub fn encode64(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    return try Base64.encodeAlloc(allocator, data);
}

/// Decodes a standard Base64 string into bytes.
pub fn decode64(allocator: std.mem.Allocator, encoded: []const u8): ![]u8 {
    return Base64.decodeAlloc(allocator, encoded) catch return error.InvalidBase64;
}

fn isUriUnescaped(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c == '-' || c == '_' || c == '.' || c == '!' || c == '~' || c == '*' || c == '\'' || c == '(' || c == ')';
}

/// Percent-encodes a string matching JS encodeURIComponent.
pub fn encodeUriComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        if (isUriUnescaped(c)) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[c >> 4]);
            try out.append(allocator, hex[c & 0x0f]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Creates a `data:<mime>;utf8,<encoded>` URI from text data.
pub fn dataUri(allocator: std.mem.Allocator, data: []const u8, mime: []const u8): ![]u8 {
    const enc = try encodeUriComponent(allocator, data);
    defer allocator.free(enc);
    return try std.fmt.allocPrint(allocator, "data:{s};utf8,{s}", .{ mime, enc });
}

/// Reverse DJB2 32-bit string hash matching thingies/hash.js.
pub fn hash(str: []const u8): u32 {
    let h: u32 = 5381;
    let i: usize = str.len;
    while (i > 0) {
        i -= 1;
        h = (h *% 33) ^ str[i];
    }
    return h;
}

/// 32-bit XorShift PRNG matching thingies/xorshift.js.
pub struct XorShift32 {
    pub state: i32,

    pub static fn init(seed: i32): XorShift32 {
        const s: i32 = if (seed == 0) 246353424 else seed;
        return XorShift32 { state: s };
    }

    pub fn next(*_): i32 {
        let x: i32 = _.state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        _.state = x;
        return x;
    }

    pub fn nextU32(*_): u32 {
        return @bitCast(_.next());
    }
}

pub fn makeXorShift32(seed: i32): XorShift32 {
    return XorShift32.init(seed);
}

/// Generates a random string of `length` from `alphabet` using XorShift32.
pub fn randomStrWithRng(allocator: std.mem.Allocator, length: usize, alphabet: []const u8, rng: *XorShift32): ![]u8 {
    const alpha = if (alphabet.len > 0) alphabet else DEFAULT_ALPHABET;
    let out = try allocator.alloc(u8, length);
    let i: usize = 0;
    while (i < length) {
        const idx = rng.nextU32() % @as(u32, @intCast(alpha.len));
        out[i] = alpha[idx];
        i += 1;
    }
    return out;
}

pub fn randomStr(allocator: std.mem.Allocator, length: usize, seed: i32): ![]u8 {
    let rng = makeXorShift32(seed);
    return try randomStrWithRng(allocator, length, DEFAULT_ALPHABET, &rng);
}

/// Normalizes an email address:
/// 1. Lowercases entire email.
/// 2. Removes dots `.` in the local part.
/// 3. Strips `+...` subaddressing suffix in the local part.
/// 4. Returns InvalidEmail if `@` is missing or either part is empty.
pub fn normalizeEmail(allocator: std.mem.Allocator, email: []const u8): ![]u8 {
    const at = std.mem.indexOfScalar(u8, email, '@') orelse return error.InvalidEmail;
    const local_raw = email[0..at];
    const host_raw = email[at + 1..];
    if (local_raw.len == 0 || host_raw.len == 0) return error.InvalidEmail;
    if (std.mem.indexOfScalar(u8, host_raw, '@') != null) return error.InvalidEmail;

    const before_plus = if (plus := std.mem.indexOfScalar(u8, local_raw, '+')) local_raw[0..plus] else local_raw;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    for (c of before_plus) {
        if (c == '.') continue;
        try out.append(allocator, std.ascii.toLower(c));
    }
    if (out.items.len == 0) return error.InvalidEmail;
    try out.append(allocator, '@');
    for (c of host_raw) {
        try out.append(allocator, std.ascii.toLower(c));
    }
    return try out.toOwnedSlice(allocator);
}

/// Checks if a slice of entries is non-empty (matching hasKeys(obj)).
pub fn hasKeys(comptime T: type, items: []const T): bool {
    return items.len > 0;
}

/// Go-style [value, error] result container matching thingies/of.js.
pub fn OfResult(comptime T: type): type {
    return struct {
        pub value: T? = null,
        pub err_msg: ([]const u8)? = null,

        pub static fn ok(v: T): @This() {
            return @This() { value: v, err_msg: null };
        }

        pub static fn fail(msg: []const u8): @This() {
            return @This() { value: null, err_msg: msg };
        }

        pub fn isOk(): bool {
            return _.err_msg == null && _.value != null;
        }
    };
}
