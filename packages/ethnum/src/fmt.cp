// Formatting routines for `U256` and `I256` in decimal, hex (lower/upper), octal, binary,
// and arbitrary radix 2..=36, plus configurable `FormatOptions` (prefix `#`, width, zero-padding, sign).
// Mirrors `crates.io/ethnum@1.5.3/src/fmt.rs`, `uint/fmt.rs`, and `int/fmt.rs`.

const std = @import("std");
import { FormatError } from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";

/// Maximum decimal digits of `U256::MAX` (78) + optional sign (1) = 79 bytes.
pub const MAX_DEC_LEN: usize = 79;

/// Maximum hex digits of `U256::MAX` (64) + optional `0x` (2) + optional sign (1) = 67 bytes.
pub const MAX_HEX_LEN: usize = 67;

/// Maximum binary digits of `U256::MAX` (256) + optional `0b` (2) + optional sign (1) = 259 bytes.
pub const MAX_BIN_LEN: usize = 259;

/// Radix formatting options mirroring Rust `core::fmt::Formatter` flags.
pub struct FormatOptions {
    /// Base `2..=36` (default 10).
    radix: u32 = 10,
    /// Use uppercase A-Z digits for radix > 10.
    uppercase: bool = false,
    /// Emit alternate prefix (`0x`/`0X`/`0o`/`0b`) when `true` (`{:#x}`).
    alternate: bool = false,
    /// Always emit `+` for non-negative numbers when `true` (`{:+}`).
    sign_plus: bool = false,
    /// Minimum field width (0 = no padding).
    min_width: usize = 0,
    /// Pad with `'0'` instead of `' '` when `min_width > len`.
    zero_pad: bool = false,

    pub static fn decimal(): FormatOptions {
        return FormatOptions{ .radix = 10 };
    }

    pub static fn lowerHex(): FormatOptions {
        return FormatOptions{ .radix = 16, .uppercase = false };
    }

    pub static fn upperHex(): FormatOptions {
        return FormatOptions{ .radix = 16, .uppercase = true };
    }

    pub static fn prefixedLowerHex(): FormatOptions {
        return FormatOptions{ .radix = 16, .uppercase = false, .alternate = true };
    }

    pub static fn prefixedUpperHex(): FormatOptions {
        return FormatOptions{ .radix = 16, .uppercase = true, .alternate = true };
    }

    pub static fn octal(): FormatOptions {
        return FormatOptions{ .radix = 8 };
    }

    pub static fn binary(): FormatOptions {
        return FormatOptions{ .radix = 2 };
    }
}

/// Convert a digit value `0..35` to its ASCII character.
fn digitToAscii(d: u32, uppercase: bool): u8 {
    if (d < 10) {
        return @intCast('0' + d);
    }
    const base: u32 = if (uppercase) 'A' else 'a';
    return @intCast(base + (d - 10));
}

/// Write digits of a `U256` in `radix` (2..=36) in reverse into `scratch` (size >= 256)
/// and return the starting index of the forward-ordered digits inside `scratch`.
fn writeU256Digits(v: U256, radix: u32, uppercase: bool, scratch: *[256]u8): usize {
    if (v.isZero()) {
        scratch[255] = '0';
        return 255;
    }
    let idx: usize = 256;
    let cur = v;
    if (radix == 16) {
        while (!cur.isZero()) {
            const nib: u32 = @intCast(cur.asU8() & 0x0F);
            idx -= 1;
            scratch[idx] = digitToAscii(nib, uppercase);
            cur = cur.wrappingShr(4);
        }
        return idx;
    }
    if (radix == 8) {
        while (!cur.isZero()) {
            const oct: u32 = @intCast(cur.asU8() & 0x07);
            idx -= 1;
            scratch[idx] = digitToAscii(oct, uppercase);
            cur = cur.wrappingShr(3);
        }
        return idx;
    }
    if (radix == 2) {
        while (!cur.isZero()) {
            const bit: u32 = @intCast(cur.asU8() & 0x01);
            idx -= 1;
            scratch[idx] = if (bit == 1) '1' else '0';
            cur = cur.wrappingShr(1);
        }
        return idx;
    }
    if (radix == 10) {
        // Fast base-10^19 chunking (19 digits per 256-bit division!)
        const chunk_div = U256.new(10_000_000_000_000_000_000);
        while (cur.ge(chunk_div)) {
            const dm = cur.wrappingDivRem(chunk_div);
            let rem64: u64 = dm.rem.asU64();
            for (k of 0..19) {
                * = k;
                idx -= 1;
                scratch[idx] = @intCast('0' + (rem64 % 10));
                rem64 /= 10;
            }
            cur = dm.quot;
        }
        let tail: u64 = cur.asU64();
        while (tail > 0) {
            idx -= 1;
            scratch[idx] = @intCast('0' + (tail % 10));
            tail /= 10;
        }
        return idx;
    }
    // General radix 2..=36
    const base_u256 = U256.new(radix as u128);
    while (!cur.isZero()) {
        const dm = cur.wrappingDivRem(base_u256);
        const rem_d: u32 = dm.rem.asU32();
        idx -= 1;
        scratch[idx] = digitToAscii(rem_d, uppercase);
        cur = dm.quot;
    }
    return idx;
}

/// Assemble sign + prefix + padding + digits into `dst`.
fn assembleFormatted(
    is_neg: bool,
    digits: []const u8,
    opts: FormatOptions,
    dst: []u8,
): FormatError![]const u8 {
    let prefix: []const u8 = "";
    if (opts.alternate) {
        if (opts.radix == 16) {
            prefix = if (opts.uppercase) "0X" else "0x";
        } else if (opts.radix == 8) {
            prefix = "0o";
        } else if (opts.radix == 2) {
            prefix = "0b";
        }
    }
    const sign_len: usize = if (is_neg || opts.sign_plus) 1 else 0;
    const raw_len = sign_len + prefix.len + digits.len;
    const total_len = if (opts.min_width > raw_len) opts.min_width else raw_len;
    if (total_len > dst.len) {
        return FormatError.BufferTooSmall;
    }

    let pos: usize = 0;
    const pad_len = total_len - raw_len;

    if (!opts.zero_pad && pad_len > 0) {
        for (k of 0..pad_len) {
            * = k;
            dst[pos] = ' ';
            pos += 1;
        }
    }
    if (is_neg) {
        dst[pos] = '-';
        pos += 1;
    } else if (opts.sign_plus) {
        dst[pos] = '+';
        pos += 1;
    }
    if (prefix.len > 0) {
        @memcpy(dst[pos .. pos + prefix.len], prefix);
        pos += prefix.len;
    }
    if (opts.zero_pad && pad_len > 0) {
        for (k of 0..pad_len) {
            * = k;
            dst[pos] = '0';
            pos += 1;
        }
    }
    @memcpy(dst[pos .. pos + digits.len], digits);
    pos += digits.len;
    return dst[0..pos];
}

// ============================================================================
// Public `U256` formatting API
// ============================================================================

/// Format a `U256` into `dst` according to `opts`.
pub fn formatU256WithOptions(v: U256, opts: FormatOptions, dst: []u8): FormatError![]const u8 {
    if (opts.radix < 2 || opts.radix > 36) {
        return FormatError.InvalidRadix;
    }
    let scratch: [256]u8 = undefined;
    const start = writeU256Digits(v, opts.radix, opts.uppercase, &scratch);
    return assembleFormatted(false, scratch[start..256], opts, dst);
}

/// Format a `U256` in base-10 into `dst`.
pub fn formatU256Dec(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.decimal(), dst);
}

/// Format a `U256` in lowercase hexadecimal (no `0x` prefix) into `dst`.
pub fn formatU256Hex(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.lowerHex(), dst);
}

/// Format a `U256` in uppercase hexadecimal (no `0X` prefix) into `dst`.
pub fn formatU256UpperHex(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.upperHex(), dst);
}

/// Format a `U256` in `0x`-prefixed lowercase hexadecimal into `dst`.
pub fn formatU256HexPrefixed(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.prefixedLowerHex(), dst);
}

/// Format a `U256` in `0X`-prefixed uppercase hexadecimal into `dst`.
pub fn formatU256UpperHexPrefixed(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.prefixedUpperHex(), dst);
}

/// Format a `U256` in fixed-width 64-char zero-padded lowercase hex (`0x` + 64 chars = 66 bytes).
pub fn formatU256HexPadded64(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions{
        .radix = 16,
        .uppercase = false,
        .alternate = true,
        .min_width = 66,
        .zero_pad = true,
    }, dst);
}

/// Format a `U256` in octal into `dst`.
pub fn formatU256Oct(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.octal(), dst);
}

/// Format a `U256` in binary into `dst`.
pub fn formatU256Bin(v: U256, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions.binary(), dst);
}

/// Format a `U256` in an arbitrary radix `2..=36` into `dst`.
pub fn formatU256Radix(v: U256, radix: u32, uppercase: bool, dst: []u8): FormatError![]const u8 {
    return formatU256WithOptions(v, FormatOptions{ .radix = radix, .uppercase = uppercase }, dst);
}

/// Format a `U256` in base-10 into a newly allocated string (caller frees).
pub fn formatU256DecAlloc(alloc: std.mem.Allocator, v: U256): FormatError![]u8 {
    let tmp: [MAX_DEC_LEN]u8 = undefined;
    const s = try formatU256Dec(v, &tmp);
    return unsafe { alloc.dupe(u8, s) } catch return FormatError.OutOfMemory;
}

/// Format a `U256` in `0x`-prefixed lowercase hex into a newly allocated string (caller frees).
pub fn formatU256HexPrefixedAlloc(alloc: std.mem.Allocator, v: U256): FormatError![]u8 {
    let tmp: [MAX_HEX_LEN]u8 = undefined;
    const s = try formatU256HexPrefixed(v, &tmp);
    return unsafe { alloc.dupe(u8, s) } catch return FormatError.OutOfMemory;
}

// ============================================================================
// Public `I256` formatting API
// ============================================================================

/// Format an `I256` into `dst` according to `opts`.
/// For base 10, uses signed `-` prefix with magnitude; for base 2/8/16, mirrors Rust's
/// two's-complement formatting unless `signed_magnitude` is explicitly requested.
pub fn formatI256WithOptions(v: I256, opts: FormatOptions, dst: []u8): FormatError![]const u8 {
    if (opts.radix < 2 || opts.radix > 36) {
        return FormatError.InvalidRadix;
    }
    let scratch: [256]u8 = undefined;
    if (opts.radix == 10) {
        const is_neg = v.isNegative();
        const mag = v.unsignedAbs();
        const start = writeU256Digits(mag, 10, opts.uppercase, &scratch);
        return assembleFormatted(is_neg, scratch[start..256], opts, dst);
    }
    // Non-decimal radices format two's-complement bit pattern (matching Rust fmt::LowerHex/Octal/Binary)
    const start = writeU256Digits(v.asU256(), opts.radix, opts.uppercase, &scratch);
    return assembleFormatted(false, scratch[start..256], opts, dst);
}

/// Format an `I256` in signed magnitude hex (`-0x...` for negative, `0x...` for non-negative).
pub fn formatI256SignedHexPrefixed(v: I256, dst: []u8): FormatError![]const u8 {
    let scratch: [256]u8 = undefined;
    const is_neg = v.isNegative();
    const mag = v.unsignedAbs();
    const start = writeU256Digits(mag, 16, false, &scratch);
    return assembleFormatted(is_neg, scratch[start..256], FormatOptions.prefixedLowerHex(), dst);
}

/// Format an `I256` in base-10 into `dst`.
pub fn formatI256Dec(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.decimal(), dst);
}

/// Format an `I256` in two's-complement lowercase hex into `dst`.
pub fn formatI256Hex(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.lowerHex(), dst);
}

/// Format an `I256` in two's-complement uppercase hex into `dst`.
pub fn formatI256UpperHex(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.upperHex(), dst);
}

/// Format an `I256` in two's-complement `0x`-prefixed lowercase hex into `dst`.
pub fn formatI256HexPrefixed(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.prefixedLowerHex(), dst);
}

/// Format an `I256` in two's-complement octal into `dst`.
pub fn formatI256Oct(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.octal(), dst);
}

/// Format an `I256` in two's-complement binary into `dst`.
pub fn formatI256Bin(v: I256, dst: []u8): FormatError![]const u8 {
    return formatI256WithOptions(v, FormatOptions.binary(), dst);
}

/// Format an `I256` in base-10 into a newly allocated string (caller frees).
pub fn formatI256DecAlloc(alloc: std.mem.Allocator, v: I256): FormatError![]u8 {
    let tmp: [MAX_DEC_LEN]u8 = undefined;
    const s = try formatI256Dec(v, &tmp);
    return unsafe { alloc.dupe(u8, s) } catch return FormatError.OutOfMemory;
}
