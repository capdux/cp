// Source: npm/astral-regex@2.0.0 (https://github.com/kevva/astral-regex, MIT) | Upstream LOC: 6 -> CP LOC: 303 (5050.0%)
//
// Regular expression & Unicode matcher for astral symbols (U+10000..U+10FFFF)
// and UTF-16 surrogate pairs (`[\uD800-\uDBFF][\uDC00-\uDFFF]`).

const std = @import("std");

/// Canonical JS regex pattern matching any UTF-16 surrogate pair (astral symbol).
pub const ASTRAL_PATTERN: []const u8 = "[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]";

/// Canonical JS regex pattern matching an exact single astral symbol.
pub const ASTRAL_EXACT_PATTERN: []const u8 = "^[\\uD800-\\uDBFF][\\uDC00-\\uDFFF]$";

/// Minimum Unicode astral plane code point (U+10000).
pub const ASTRAL_MIN_CODEPOINT: u32 = 0x10000;

/// Maximum Unicode astral plane code point (U+10FFFF).
pub const ASTRAL_MAX_CODEPOINT: u32 = 0x10FFFF;

/// UTF-16 high surrogate range bounds (0xD800..0xDBFF).
pub const HIGH_SURROGATE_START: u16 = 0xD800;
pub const HIGH_SURROGATE_END: u16 = 0xDBFF;

/// UTF-16 low surrogate range bounds (0xDC00..0xDFFF).
pub const LOW_SURROGATE_START: u16 = 0xDC00;
pub const LOW_SURROGATE_END: u16 = 0xDFFF;

/// Options for `astralRegex(options)`.
///
/// - `exact`: Only match an exact string containing a single astral symbol.
///   Default: `false` (matches any astral symbols in a string).
pub struct Options {
    pub exact: bool = false,
}

/// A single astral symbol match within a UTF-8 input string.
pub struct AstralMatch {
    pub start: usize = 0,
    pub end: usize = 0,
    pub codepoint: u21 = 0,
    pub slice: []const u8 = "",
}

/// Return true if `cp` is in the Unicode astral plane (`U+10000..U+10FFFF`).
pub fn isAstralCodePoint(cp: u32) -> bool {
    return cp >= ASTRAL_MIN_CODEPOINT && cp <= ASTRAL_MAX_CODEPOINT;
}

/// Return true if `unit` is a UTF-16 high (leading) surrogate (`0xD800..0xDBFF`).
pub fn isHighSurrogate(unit: u16) -> bool {
    return unit >= HIGH_SURROGATE_START && unit <= HIGH_SURROGATE_END;
}

/// Return true if `unit` is a UTF-16 low (trailing) surrogate (`0xDC00..0xDFFF`).
pub fn isLowSurrogate(unit: u16) -> bool {
    return unit >= LOW_SURROGATE_START && unit <= LOW_SURROGATE_END;
}

/// Return true if `(high, low)` forms a valid UTF-16 surrogate pair.
pub fn isSurrogatePair(high: u16, low: u16) -> bool {
    return isHighSurrogate(high) && isLowSurrogate(low);
}

/// Decode a valid UTF-16 surrogate pair `(high, low)` into its Unicode astral code point.
/// Returns `null` if `(high, low)` is not a valid surrogate pair.
pub fn decodeSurrogatePair(high: u16, low: u16) -> u21? {
    if (!isSurrogatePair(high, low)) {
        return null;
    }
    const hi: u32 = @as(u32, high - HIGH_SURROGATE_START);
    const lo: u32 = @as(u32, low - LOW_SURROGATE_START);
    const cp: u32 = ASTRAL_MIN_CODEPOINT + ((hi << 10) | lo);
    return @as(u21, @intCast(cp));
}

/// Encode a Unicode astral code point (`U+10000..U+10FFFF`) into a UTF-16 surrogate pair `[high, low]`.
/// Returns `null` if `cp` is not in the astral plane.
pub fn encodeSurrogatePair(cp: u21) -> ([2]u16)? {
    if (!isAstralCodePoint(@as(u32, cp))) {
        return null;
    }
    const offset: u32 = @as(u32, cp) - ASTRAL_MIN_CODEPOINT;
    const high: u16 = @as(u16, @intCast(HIGH_SURROGATE_START + (offset >> 10)));
    const low: u16 = @as(u16, @intCast(LOW_SURROGATE_START + (offset & 0x3FF)));
    return [high, low];
}

/// Decode a single 4-byte UTF-8 sequence at `input[pos..]` if it represents a valid astral code point.
fn decodeAstralUtf8At(input: []const u8, pos: usize) -> u21? {
    if (pos + 4 > input.len) {
        return null;
    }
    const b0: u8 = input[pos];
    if (b0 < 0xF0 || b0 > 0xF4) {
        return null;
    }
    const b1: u8 = input[pos + 1];
    const b2: u8 = input[pos + 2];
    const b3: u8 = input[pos + 3];
    if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
        return null;
    }
    // Reject overlong sequences (b0 == 0xF0 requires b1 >= 0x90)
    if (b0 == 0xF0 && b1 < 0x90) {
        return null;
    }
    // Reject code points above U+10FFFF (b0 == 0xF4 requires b1 <= 0x8F)
    if (b0 == 0xF4 && b1 > 0x8F) {
        return null;
    }
    const cp: u32 = ((@as(u32, b0 & 0x07)) << 18) |
        ((@as(u32, b1 & 0x3F)) << 12) |
        ((@as(u32, b2 & 0x3F)) << 6) |
        (@as(u32, b3 & 0x3F));
    if (!isAstralCodePoint(cp)) {
        return null;
    }
    return @as(u21, @intCast(cp));
}

/// Compiled matcher returned by `astralRegex(options)`.
pub struct AstralRegex {
    pub exact: bool = false,

    /// Construct a new `AstralRegex` matcher from `Options`.
    pub static fn init(options: Options) -> AstralRegex {
        return AstralRegex { exact: options.exact };
    }

    /// Return the underlying regular expression pattern string.
    pub fn pattern() -> []const u8 {
        if (_.exact) {
            return ASTRAL_EXACT_PATTERN;
        }
        return ASTRAL_PATTERN;
    }

    /// Return the JS regex flags (`""` when `exact`, `"g"` otherwise).
    pub fn flags() -> []const u8 {
        if (_.exact) {
            return "";
        }
        return "g";
    }

    /// Test whether a UTF-8 string matches this astral regex.
    /// When `exact == true`, returns `true` iff `input` is a single 4-byte astral symbol.
    /// When `exact == false`, returns `true` iff `input` contains at least one astral symbol.
    pub fn testStr(input: []const u8) -> bool {
        if (_.exact) {
            return input.len == 4 && decodeAstralUtf8At(input, 0) != null;
        }
        let i: usize = 0;
        while (i < input.len) {
            if (decodeAstralUtf8At(input, i) != null) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Test whether a UTF-16 code unit slice matches this astral regex.
    pub fn testUtf16(units: []const u16) -> bool {
        if (_.exact) {
            return units.len == 2 && isSurrogatePair(units[0], units[1]);
        }
        let i: usize = 0;
        while (i + 1 < units.len) {
            if (isSurrogatePair(units[i], units[i + 1])) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Extract all astral symbol matches from a UTF-8 string.
    /// When `exact == true`, returns at most 1 match (only if the entire string is one astral symbol).
    pub fn matchAll(allocator: std.mem.Allocator, input: []const u8) -> ![]AstralMatch {
        let list = std.ArrayList(AstralMatch).empty;
        errdefer list.deinit(allocator);

        if (_.exact) {
            if (input.len == 4) {
                const cp_opt = decodeAstralUtf8At(input, 0);
                if (cp_opt != null) {
                    try list.append(allocator, AstralMatch {
                        start: 0,
                        end: 4,
                        codepoint: cp_opt.?,
                        slice: input[0..4],
                    });
                }
            }
            return try list.toOwnedSlice(allocator);
        }

        let i: usize = 0;
        while (i < input.len) {
            const cp_opt = decodeAstralUtf8At(input, i);
            if (cp_opt != null) {
                try list.append(allocator, AstralMatch {
                    start: i,
                    end: i + 4,
                    codepoint: cp_opt.?,
                    slice: input[i..(i + 4)],
                });
                i += 4;
            } else {
                i += 1;
            }
        }
        return try list.toOwnedSlice(allocator);
    }

    /// Extract starting indices of all UTF-16 surrogate pairs in `units`.
    pub fn matchUtf16(allocator: std.mem.Allocator, units: []const u16) -> ![]usize {
        let list = std.ArrayList(usize).empty;
        errdefer list.deinit(allocator);

        if (_.exact) {
            if (units.len == 2 && isSurrogatePair(units[0], units[1])) {
                try list.append(allocator, 0);
            }
            return try list.toOwnedSlice(allocator);
        }

        let i: usize = 0;
        while (i + 1 < units.len) {
            if (isSurrogatePair(units[i], units[i + 1])) {
                try list.append(allocator, i);
                i += 2;
            } else {
                i += 1;
            }
        }
        return try list.toOwnedSlice(allocator);
    }

    /// Count the number of astral symbols matched in `input`.
    pub fn count(input: []const u8) -> usize {
        if (_.exact) {
            if (input.len == 4 && decodeAstralUtf8At(input, 0) != null) {
                return 1;
            }
            return 0;
        }
        let n: usize = 0;
        let i: usize = 0;
        while (i < input.len) {
            if (decodeAstralUtf8At(input, i) != null) {
                n += 1;
                i += 4;
            } else {
                i += 1;
            }
        }
        return n;
    }

    /// Replace all matched astral symbols in `input` with `replacement`.
    pub fn replaceAll(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8) -> ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);

        if (_.exact) {
            if (input.len == 4 && decodeAstralUtf8At(input, 0) != null) {
                try out.appendSlice(allocator, replacement);
            } else {
                try out.appendSlice(allocator, input);
            }
            return try out.toOwnedSlice(allocator);
        }

        let i: usize = 0;
        while (i < input.len) {
            if (decodeAstralUtf8At(input, i) != null) {
                try out.appendSlice(allocator, replacement);
                i += 4;
            } else {
                try out.append(allocator, input[i]);
                i += 1;
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Create an `AstralRegex` matcher for astral symbols (`astralRegex(options)`).
pub fn astralRegex(options: Options) -> AstralRegex {
    return AstralRegex.init(options);
}

/// Convenience helper: return `true` if `input` contains at least one astral symbol.
pub fn hasAstral(input: []const u8) -> bool {
    return astralRegex(Options { exact: false }).testStr(input);
}

/// Convenience helper: return `true` if `input` is an exact single astral symbol.
pub fn isExactAstral(input: []const u8) -> bool {
    return astralRegex(Options { exact: true }).testStr(input);
}
