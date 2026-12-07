// Parsing routines for `U256` and `I256` from decimal, hex, octal, binary,
// arbitrary radix 2..=36, and prefixed (`0x`, `0o`, `0b`) strings.
// Mirrors `crates.io/ethnum@1.5.3/src/parse.rs`, `uint/parse.rs`, and `int/parse.rs`.

import { ParseIntError } from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";

/// Decode a single ASCII character into a digit value in `0..radix`, or `null` if invalid.
pub fn parseDigit(ch: u8, radix: u32): u32? {
    let val: u32 = 36;
    if (ch >= '0' && ch <= '9') {
        val = (ch - '0') as u32;
    } else if (ch >= 'a' && ch <= 'z') {
        val = (ch - 'a') as u32 + 10;
    } else if (ch >= 'A' && ch <= 'Z') {
        val = (ch - 'A') as u32 + 10;
    } else {
        return null;
    }
    if (val >= radix) {
        return null;
    }
    return val;
}

/// Parse an unsigned `U256` from `src` in `radix` (2..=36), optionally allowing `_` separators.
fn parseU256Core(src: []const u8, radix: u32, allow_underscores: bool): ParseIntError!U256 {
    if (radix < 2 || radix > 36) {
        return ParseIntError.InvalidRadix;
    }
    if (src.len == 0) {
        return ParseIntError.Empty;
    }

    let start: usize = 0;
    if (src[0] == '+') {
        start = 1;
        if (start >= src.len) {
            return ParseIntError.Empty;
        }
    }

    const base = U256.new(radix as u128);
    let acc = U256.ZERO;
    let saw_digit = false;

    for (i of start..src.len) {
        const ch = src[i];
        if (allow_underscores && ch == '_') {
            continue;
        }
        const d = parseDigit(ch, radix) ?? return ParseIntError.InvalidDigit;
        saw_digit = true;
        const mul_res = acc.overflowingMul(base);
        if (mul_res.overflow) {
            return ParseIntError.PosOverflow;
        }
        const add_res = mul_res.value.overflowingAdd(U256.new(d as u128));
        if (add_res.overflow) {
            return ParseIntError.PosOverflow;
        }
        acc = add_res.value;
    }

    if (!saw_digit) {
        return ParseIntError.Empty;
    }
    return acc;
}

/// Parse a `U256` from a string in the given `radix` (`2..=36`) (`U256::from_str_radix`).
pub fn parseU256Radix(src: []const u8, radix: u32): ParseIntError!U256 {
    return parseU256Core(src, radix, false);
}

/// Parse a `U256` from a base-10 string (`U256::from_str`).
pub fn parseU256Dec(src: []const u8): ParseIntError!U256 {
    return parseU256Core(src, 10, false);
}

/// Parse a `U256` from a `0x`-prefixed hexadecimal string (`U256::from_str_hex`).
/// Requires an explicit `0x` or `0X` prefix (matching upstream `ethnum::U256::from_str_hex`).
pub fn parseU256Hex(src: []const u8): ParseIntError!U256 {
    let s = src;
    if (s.len == 0) {
        return ParseIntError.Empty;
    }
    if (s[0] == '+') {
        s = s[1..s.len];
    }
    if (s.len < 2 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        return ParseIntError.InvalidDigit;
    }
    const body = s[2..s.len];
    if (body.len == 0 || body[0] == '+') {
        return ParseIntError.InvalidDigit;
    }
    return parseU256Core(body, 16, false);
}

/// Parse a `U256` from an unprefixed hexadecimal string.
pub fn parseU256HexRaw(src: []const u8): ParseIntError!U256 {
    return parseU256Core(src, 16, false);
}

/// Parse a `U256` with optional radix prefix (`0x`/`0X`, `0o`/`0O`, `0b`/`0B`, or decimal)
/// and optional `_` visual separators (`U256::from_str_prefixed`).
pub fn parseU256Prefixed(src: []const u8): ParseIntError!U256 {
    let s = src;
    if (s.len == 0) {
        return ParseIntError.Empty;
    }
    if (s[0] == '+') {
        s = s[1..s.len];
        if (s.len == 0) {
            return ParseIntError.Empty;
        }
    }
    if (s.len >= 2 && s[0] == '0') {
        if (s[1] == 'x' || s[1] == 'X') {
            return parseU256Core(s[2..s.len], 16, true);
        }
        if (s[1] == 'o' || s[1] == 'O') {
            return parseU256Core(s[2..s.len], 8, true);
        }
        if (s[1] == 'b' || s[1] == 'B') {
            return parseU256Core(s[2..s.len], 2, true);
        }
    }
    return parseU256Core(s, 10, true);
}

// ============================================================================
// Signed `I256` parsing
// ============================================================================

/// Parse a signed `I256` from `src` in `radix` (2..=36), optionally allowing `_` separators.
fn parseI256Core(src: []const u8, radix: u32, allow_underscores: bool): ParseIntError!I256 {
    if (radix < 2 || radix > 36) {
        return ParseIntError.InvalidRadix;
    }
    if (src.len == 0) {
        return ParseIntError.Empty;
    }

    let is_neg = false;
    let start: usize = 0;
    if (src[0] == '-') {
        is_neg = true;
        start = 1;
    } else if (src[0] == '+') {
        start = 1;
    }
    if (start >= src.len) {
        return ParseIntError.Empty;
    }

    const base = U256.new(radix as u128);
    // Max positive magnitude = 2^255 - 1; max negative magnitude = 2^255
    const max_pos_mag = I256.MAX.asU256();
    const max_neg_mag = I256.MIN.asU256();
    const limit = if (is_neg) max_neg_mag else max_pos_mag;

    let acc = U256.ZERO;
    let saw_digit = false;

    for (i of start..src.len) {
        const ch = src[i];
        if (allow_underscores && ch == '_') {
            continue;
        }
        const d = parseDigit(ch, radix) ?? return ParseIntError.InvalidDigit;
        saw_digit = true;

        const mul_res = acc.overflowingMul(base);
        if (mul_res.overflow) {
            return if (is_neg) ParseIntError.NegOverflow else ParseIntError.PosOverflow;
        }
        const add_res = mul_res.value.overflowingAdd(U256.new(d as u128));
        if (add_res.overflow || add_res.value.gt(limit)) {
            return if (is_neg) ParseIntError.NegOverflow else ParseIntError.PosOverflow;
        }
        acc = add_res.value;
    }

    if (!saw_digit) {
        return ParseIntError.Empty;
    }
    if (is_neg) {
        if (acc.eql(max_neg_mag)) {
            return I256.MIN;
        }
        return I256.fromU256Bits(acc).wrappingNeg();
    }
    return I256.fromU256Bits(acc);
}

/// Parse an `I256` from a string in the given `radix` (`2..=36`) (`I256::from_str_radix`).
pub fn parseI256Radix(src: []const u8, radix: u32): ParseIntError!I256 {
    return parseI256Core(src, radix, false);
}

/// Parse an `I256` from a base-10 string (`I256::from_str`).
pub fn parseI256Dec(src: []const u8): ParseIntError!I256 {
    return parseI256Core(src, 10, false);
}

/// Parse an `I256` from a `0x`-prefixed hexadecimal string (`I256::from_str_hex`).
/// Accepts optional leading `+` or `-` before `0x`/`0X`.
pub fn parseI256Hex(src: []const u8): ParseIntError!I256 {
    if (src.len == 0) {
        return ParseIntError.Empty;
    }
    let is_neg = false;
    let s = src;
    if (s[0] == '-') {
        is_neg = true;
        s = s[1..s.len];
    } else if (s[0] == '+') {
        s = s[1..s.len];
    }
    if (s.len < 2 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        return ParseIntError.InvalidDigit;
    }
    const body = s[2..s.len];
    if (body.len == 0 || body[0] == '+' || body[0] == '-') {
        return ParseIntError.InvalidDigit;
    }
    return parseSignedBody(body, is_neg, 16, false);
}

/// Parse an `I256` with optional sign, optional radix prefix (`0x`/`0o`/`0b`), and `_` separators
/// (`I256::from_str_prefixed`).
pub fn parseI256Prefixed(src: []const u8): ParseIntError!I256 {
    if (src.len == 0) {
        return ParseIntError.Empty;
    }
    let is_neg = false;
    let s = src;
    if (s[0] == '-') {
        is_neg = true;
        s = s[1..s.len];
    } else if (s[0] == '+') {
        s = s[1..s.len];
    }
    if (s.len == 0) {
        return ParseIntError.Empty;
    }
    if (s.len >= 2 && s[0] == '0') {
        if (s[1] == 'x' || s[1] == 'X') {
            return parseSignedBody(s[2..s.len], is_neg, 16, true);
        }
        if (s[1] == 'o' || s[1] == 'O') {
            return parseSignedBody(s[2..s.len], is_neg, 8, true);
        }
        if (s[1] == 'b' || s[1] == 'B') {
            return parseSignedBody(s[2..s.len], is_neg, 2, true);
        }
    }
    return parseSignedBody(s, is_neg, 10, true);
}

fn parseSignedBody(body: []const u8, is_neg: bool, radix: u32, allow_underscores: bool): ParseIntError!I256 {
    if (body.len == 0) {
        return ParseIntError.Empty;
    }
    const base = U256.new(radix as u128);
    const max_pos_mag = I256.MAX.asU256();
    const max_neg_mag = I256.MIN.asU256();
    const limit = if (is_neg) max_neg_mag else max_pos_mag;

    let acc = U256.ZERO;
    let saw_digit = false;
    for (i of 0..body.len) {
        const ch = body[i];
        if (allow_underscores && ch == '_') {
            continue;
        }
        const d = parseDigit(ch, radix) ?? return ParseIntError.InvalidDigit;
        saw_digit = true;
        const mul_res = acc.overflowingMul(base);
        if (mul_res.overflow) {
            return if (is_neg) ParseIntError.NegOverflow else ParseIntError.PosOverflow;
        }
        const add_res = mul_res.value.overflowingAdd(U256.new(d as u128));
        if (add_res.overflow || add_res.value.gt(limit)) {
            return if (is_neg) ParseIntError.NegOverflow else ParseIntError.PosOverflow;
        }
        acc = add_res.value;
    }
    if (!saw_digit) {
        return ParseIntError.Empty;
    }
    if (is_neg) {
        if (acc.eql(max_neg_mag)) {
            return I256.MIN;
        }
        return I256.fromU256Bits(acc).wrappingNeg();
    }
    return I256.fromU256Bits(acc);
}
