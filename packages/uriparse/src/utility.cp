// RFC 3986 character classification tables, percent-encoding normalization, equality, and hashing.
// Mirrors uriparse/src/utility.rs.
const std = @import("std");

pub error UtilityError {
    InvalidPercentEncoding,
    OutOfMemory,
}

/// RFC 3986 Section 2.3: unreserved = ALPHA / DIGIT / "-" / "." / "_" / "~"
pub fn isUnreserved(b: u8): bool {
    return (b >= 'A' && b <= 'Z') ||
        (b >= 'a' && b <= 'z') ||
        (b >= '0' && b <= '9') ||
        b == '-' || b == '.' || b == '_' || b == '~';
}

/// RFC 3986 Section 2.2: sub-delims = "!" / "$" / "&" / "'" / "(" / ")" / "*" / "+" / "," / ";" / "="
pub fn isSubDelim(b: u8): bool {
    return b == '!' || b == '$' || b == '&' || b == '\'' ||
        b == '(' || b == ')' || b == '*' || b == '+' ||
        b == ',' || b == ';' || b == '=';
}

/// RFC 3986 Section 2.2: gen-delims = ":" / "/" / "?" / "#" / "[" / "]" / "@"
pub fn isGenDelim(b: u8): bool {
    return b == ':' || b == '/' || b == '?' || b == '#' ||
        b == '[' || b == ']' || b == '@';
}

/// RFC 3986 Section 2.2: reserved = gen-delims / sub-delims
pub fn isReserved(b: u8): bool {
    return isGenDelim(b) || isSubDelim(b);
}

/// RFC 3986 Section 3.3: pchar (excluding pct-encoded) = unreserved / sub-delims / ":" / "@"
pub fn isPcharUnencoded(b: u8): bool {
    return isUnreserved(b) || isSubDelim(b) || b == ':' || b == '@';
}

/// RFC 3986 Section 3.4 / 3.5: query & fragment char (excluding pct-encoded) = pchar / "/" / "?"
pub fn isQueryOrFragmentChar(b: u8): bool {
    return isPcharUnencoded(b) || b == '/' || b == '?';
}

/// RFC 3986 Section 3.2.1: userinfo char (excluding pct-encoded) = unreserved / sub-delims / ":"
pub fn isUserinfoChar(b: u8): bool {
    return isUnreserved(b) || isSubDelim(b) || b == ':';
}

/// RFC 3986 Section 3.2.2: reg-name char (excluding pct-encoded) = unreserved / sub-delims
pub fn isRegNameChar(b: u8): bool {
    return isUnreserved(b) || isSubDelim(b);
}

/// RFC 3986 Section 3.1: scheme char (after first ALPHA) = ALPHA / DIGIT / "+" / "-" / "."
pub fn isSchemeChar(b: u8): bool {
    return (b >= 'A' && b <= 'Z') ||
        (b >= 'a' && b <= 'z') ||
        (b >= '0' && b <= '9') ||
        b == '+' || b == '-' || b == '.';
}

/// Returns true if `b` is an ASCII hexadecimal digit.
pub fn isHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

/// Converts a hex digit byte to its 0..15 numeric value, or `null` if invalid.
pub fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

/// Uppercase hex digit table for RFC 3986 Section 6.2.2.1 percent-encoding normalization.
pub const HEX_UPPER: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
];

/// Decoded percent-encoding result: the decoded byte value and whether its hex digits were uppercase.
pub struct PercentDecoded {
    pub value: u8,
    pub is_uppercase: bool,
}

/// Parses a `%XX` sequence given the two hex bytes following `%`.
pub fn getPercentEncodedValue(first: u8, second: u8): PercentDecoded? {
    const hi = hexVal(first) orelse return null;
    const lo = hexVal(second) orelse return null;
    const upper = !(first >= 'a' && first <= 'f') && !(second >= 'a' && second <= 'f');
    return PercentDecoded {
        value: (hi << 4) | lo,
        is_uppercase: upper,
    };
}

/// Returns the next logical byte from `slice` at `pos.*`, decoding `%XX` ONLY when the decoded byte
/// is an RFC 3986 unreserved character (for RFC 3986 Section 6.2.2.2 equivalence comparison).
struct LogicalByte {
    byte: u8,
    was_encoded_reserved: bool,
}

fn nextComparableByte(slice: []const u8, pos: *usize, case_sensitive: bool): LogicalByte? {
    if (pos.* >= slice.len) return null;
    const b = slice[pos.*];
    if (b == '%' && pos.* + 2 < slice.len) {
        if (p := getPercentEncodedValue(slice[pos.* + 1], slice[pos.* + 2])) {
            pos.* += 3;
            if (isUnreserved(p.value)) {
                const v = if (case_sensitive) p.value else std.ascii.toLower(p.value);
                return LogicalByte { byte: v, was_encoded_reserved: false };
            }
            return LogicalByte { byte: p.value, was_encoded_reserved: true };
        }
    }
    pos.* += 1;
    const v = if (case_sensitive) b else std.ascii.toLower(b);
    return LogicalByte { byte: v, was_encoded_reserved: false };
}

/// RFC 3986 Section 6.2.2 percent-encoded equivalence comparison.
/// Two strings are equal iff they decode to the same sequence of unreserved characters
/// (with optional case folding) and identical percent-encoded reserved bytes (case-insensitive hex).
pub fn percentEncodedEquality(left: []const u8, right: []const u8, case_sensitive: bool): bool {
    let li: usize = 0;
    let ri: usize = 0;
    while (true) {
        const lb_opt = nextComparableByte(left, &li, case_sensitive);
        const rb_opt = nextComparableByte(right, &ri, case_sensitive);
        if (lb_opt == null && rb_opt == null) return true;
        if (lb_opt == null || rb_opt == null) return false;
        const lb = lb_opt.?;
        const rb = rb_opt.?;
        if (lb.byte != rb.byte || lb.was_encoded_reserved != rb.was_encoded_reserved) {
            return false;
        }
    }
}

/// Computes a normalization-invariant 64-bit hash over a percent-encoded RFC 3986 component.
pub fn percentEncodedHash(value: []const u8, case_sensitive: bool): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (lb := nextComparableByte(value, &i, case_sensitive)) {
        const tag: u64 = if (lb.was_encoded_reserved) 1 else 0;
        h = (h ^ tag) *% 1099511628211;
        h = (h ^ @as(u64, lb.byte)) *% 1099511628211;
    }
    return h;
}

/// Checks whether a percent-encoded RFC 3986 string is already in normalized form:
/// - No unreserved character is percent-encoded
/// - All percent-encoding hex digits are uppercase
/// - If `!case_sensitive`, no ASCII uppercase letters exist outside `%XX`.
pub fn isPercentEncodedNormalized(value: []const u8, case_sensitive: bool): bool {
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (b == '%') {
            if (i + 2 >= value.len) return false;
            const p = getPercentEncodedValue(value[i + 1], value[i + 2]) orelse return false;
            if (!p.is_uppercase) return false;
            if (isUnreserved(p.value)) return false;
            i += 3;
        } else {
            if (!case_sensitive && b >= 'A' && b <= 'Z') return false;
            i += 1;
        }
    }
    return true;
}

/// Normalizes a percent-encoded RFC 3986 string into `alloc`:
/// - Decodes percent-encoded unreserved characters
/// - Uppercases hex digits in remaining `%XX` escapes
/// - Lowercases ASCII letters if `!case_sensitive`.
pub fn normalizePercentEncoded(alloc: std.mem.Allocator, value: []const u8, case_sensitive: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, value.len);

    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (b == '%' && i + 2 < value.len) {
            if (p := getPercentEncodedValue(value[i + 1], value[i + 2])) {
                if (isUnreserved(p.value)) {
                    const c = if (case_sensitive) p.value else std.ascii.toLower(p.value);
                    try out.append(alloc, c);
                } else {
                    try out.append(alloc, '%');
                    try out.append(alloc, HEX_UPPER[@as(usize, p.value >> 4)]);
                    try out.append(alloc, HEX_UPPER[@as(usize, p.value & 0x0F)]);
                }
                i += 3;
                continue;
            }
        }
        const c = if (case_sensitive) b else std.ascii.toLower(b);
        try out.append(alloc, c);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Percent-encodes `input` into `alloc`, keeping RFC 3986 unreserved characters unencoded.
pub fn percentEncodeUnreserved(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..input.len) {
        const b = input[i];
        if (isUnreserved(b)) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
            try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Percent-decodes all `%XX` sequences in `input` into `alloc`.
pub fn percentDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) return UtilityError.InvalidPercentEncoding;
            const p = getPercentEncodedValue(input[i + 1], input[i + 2]) orelse return UtilityError.InvalidPercentEncoding;
            try out.append(alloc, p.value);
            i += 3;
        } else {
            try out.append(alloc, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Validates that `slice` contains only characters permitted by `allow_fn` or valid `%XX` escapes.
/// Returns `true` if valid, and sets `normalized_out.*` to whether the slice is already normalized.
pub fn validatePercentEncodedSlice(
    slice: []const u8,
    case_sensitive: bool,
    allow_colon: bool,
    allow_at: bool,
    allow_slash: bool,
    allow_question: bool,
    normalized_out: *bool,
): bool {
    let norm = true;
    let i: usize = 0;
    while (i < slice.len) {
        const b = slice[i];
        if (b == '%') {
            if (i + 2 >= slice.len) return false;
            const p = getPercentEncodedValue(slice[i + 1], slice[i + 2]) orelse return false;
            if (!p.is_uppercase || isUnreserved(p.value)) {
                norm = false;
            }
            i += 3;
        } else {
            const ok = isUnreserved(b) || isSubDelim(b) ||
                (allow_colon && b == ':') ||
                (allow_at && b == '@') ||
                (allow_slash && b == '/') ||
                (allow_question && b == '?');
            if (!ok) return false;
            if (!case_sensitive && b >= 'A' && b <= 'Z') {
                norm = false;
            }
            i += 1;
        }
    }
    normalized_out.* = norm;
    return true;
}
