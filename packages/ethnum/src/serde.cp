// Serialization and deserialization codecs mirroring `crates.io/ethnum@1.5.3/src/serde.rs`:
// - `decimal`: base-10 string serialization/deserialization
// - `prefixed` / `unprefixed`: `0x`-prefixed or raw hex string codecs (Ethereum JSON-RPC compatible)
// - `bytes::be`, `bytes::le`, `bytes::ne`: 32-byte fixed binary codecs
// - `hexBytes`: 64-char padded hex encoding/decoding for Ethereum 32-byte slots/hashes

const std = @import("std");
import { SerdeError, ParseIntError, FormatError } from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";
import {
    formatU256Dec,
    formatU256Hex,
    formatU256HexPrefixed,
    formatU256HexPadded64,
    formatI256Dec,
    formatI256SignedHexPrefixed,
    FormatOptions,
    formatU256WithOptions,
} from "./fmt.cp";
import {
    parseU256Dec,
    parseU256Hex,
    parseU256HexRaw,
    parseU256Prefixed,
    parseI256Dec,
    parseI256Hex,
    parseI256Prefixed,
} from "./parse.cp";

fn mapParseErr(err: ParseIntError): SerdeError {
    return switch (err) {
        ParseIntError.Empty => SerdeError.EmptyInput,
        ParseIntError.InvalidDigit => SerdeError.InvalidHex,
        ParseIntError.PosOverflow => SerdeError.Overflow,
        ParseIntError.NegOverflow => SerdeError.Underflow,
        ParseIntError.Zero => SerdeError.InvalidDecimal,
        ParseIntError.InvalidRadix => SerdeError.InvalidDecimal,
    };
}

fn mapFmtErr(err: FormatError): SerdeError {
    return switch (err) {
        FormatError.BufferTooSmall => SerdeError.BufferTooSmall,
        FormatError.InvalidRadix => SerdeError.InvalidDecimal,
        FormatError.OutOfMemory => SerdeError.OutOfMemory,
    };
}

// ============================================================================
// Decimal string serde (`ethnum::serde::decimal`)
// ============================================================================

/// Serialize a `U256` as a base-10 ASCII string into `dst`.
pub fn serializeU256Decimal(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256Dec(v, dst) catch |e| return mapFmtErr(e);
}

/// Deserialize a `U256` from a base-10 ASCII string.
pub fn deserializeU256Decimal(src: []const u8): SerdeError!U256 {
    return parseU256Dec(src) catch |e| return mapParseErr(e);
}

/// Serialize an `I256` as a signed base-10 ASCII string into `dst`.
pub fn serializeI256Decimal(v: I256, dst: []u8): SerdeError![]const u8 {
    return formatI256Dec(v, dst) catch |e| return mapFmtErr(e);
}

/// Deserialize an `I256` from a signed base-10 ASCII string.
pub fn deserializeI256Decimal(src: []const u8): SerdeError!I256 {
    return parseI256Dec(src) catch |e| return mapParseErr(e);
}

// ============================================================================
// Prefixed hex serde (`ethnum::serde::prefixed` — Ethereum JSON-RPC QUANTITY)
// ============================================================================

/// Serialize a `U256` as a minimal `0x`-prefixed lowercase hex string (e.g., `"0x0"`, `"0xff"`).
pub fn serializeU256Prefixed(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256HexPrefixed(v, dst) catch |e| return mapFmtErr(e);
}

/// Deserialize a `U256` from a `0x`-prefixed hex string.
pub fn deserializeU256Prefixed(src: []const u8): SerdeError!U256 {
    if (src.len < 2 || src[0] != '0' || (src[1] != 'x' && src[1] != 'X')) {
        return SerdeError.InvalidPrefix;
    }
    return parseU256Hex(src) catch |e| return mapParseErr(e);
}

/// Serialize an `I256` as a signed `0x`-prefixed hex string (e.g., `"-0x2a"`, `"0x2a"`).
pub fn serializeI256Prefixed(v: I256, dst: []u8): SerdeError![]const u8 {
    return formatI256SignedHexPrefixed(v, dst) catch |e| return mapFmtErr(e);
}

/// Deserialize an `I256` from a signed `0x`-prefixed hex string.
pub fn deserializeI256Prefixed(src: []const u8): SerdeError!I256 {
    return parseI256Hex(src) catch |e| return mapParseErr(e);
}

// ============================================================================
// Unprefixed hex serde (`ethnum::serde::unprefixed`)
// ============================================================================

/// Serialize a `U256` as an unprefixed lowercase hex string.
pub fn serializeU256Unprefixed(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256Hex(v, dst) catch |e| return mapFmtErr(e);
}

/// Deserialize a `U256` from an unprefixed hex string.
pub fn deserializeU256Unprefixed(src: []const u8): SerdeError!U256 {
    return parseU256HexRaw(src) catch |e| return mapParseErr(e);
}

// ============================================================================
// Flexible serde (`ethnum::serde::flexible` — accepts decimal OR 0x/0o/0b hex)
// ============================================================================

/// Deserialize a `U256` from either decimal or prefixed hex/oct/bin string.
pub fn deserializeU256Flexible(src: []const u8): SerdeError!U256 {
    return parseU256Prefixed(src) catch |e| return mapParseErr(e);
}

/// Deserialize an `I256` from either decimal or prefixed hex/oct/bin string.
pub fn deserializeI256Flexible(src: []const u8): SerdeError!I256 {
    return parseI256Prefixed(src) catch |e| return mapParseErr(e);
}

// ============================================================================
// Fixed 64-char padded hex serde (Ethereum 32-byte word / storage slot format)
// ============================================================================

/// Serialize a `U256` as `0x` followed by exactly 64 lowercase hex characters (66 bytes).
pub fn serializeU256HexWord(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256HexPadded64(v, dst) catch |e| return mapFmtErr(e);
}

/// Serialize a `U256` as exactly 64 unprefixed lowercase hex characters (64 bytes).
pub fn serializeU256HexWordRaw(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256WithOptions(v, FormatOptions{
        .radix = 16,
        .uppercase = false,
        .alternate = false,
        .min_width = 64,
        .zero_pad = true,
    }, dst) catch |e| return mapFmtErr(e);
}

// ============================================================================
// Fixed 32-byte binary codecs (`ethnum::serde::bytes::{be, le, ne}`)
// ============================================================================

/// Serialize `U256` into 32 big-endian bytes in `dst`.
pub fn serializeU256BytesBe(v: U256, dst: []u8): SerdeError![]const u8 {
    if (dst.len < 32) {
        return SerdeError.BufferTooSmall;
    }
    const bytes = v.toBeBytes();
    @memcpy(dst[0..32], &bytes);
    return dst[0..32];
}

/// Deserialize `U256` from exactly 32 big-endian bytes.
pub fn deserializeU256BytesBe(src: []const u8): SerdeError!U256 {
    if (src.len != 32) {
        return SerdeError.InvalidLength;
    }
    let buf: [32]u8 = undefined;
    @memcpy(&buf, src);
    return U256.fromBeBytes(buf);
}

/// Serialize `U256` into 32 little-endian bytes in `dst`.
pub fn serializeU256BytesLe(v: U256, dst: []u8): SerdeError![]const u8 {
    if (dst.len < 32) {
        return SerdeError.BufferTooSmall;
    }
    const bytes = v.toLeBytes();
    @memcpy(dst[0..32], &bytes);
    return dst[0..32];
}

/// Deserialize `U256` from exactly 32 little-endian bytes.
pub fn deserializeU256BytesLe(src: []const u8): SerdeError!U256 {
    if (src.len != 32) {
        return SerdeError.InvalidLength;
    }
    let buf: [32]u8 = undefined;
    @memcpy(&buf, src);
    return U256.fromLeBytes(buf);
}

/// Serialize `I256` into 32 big-endian two's-complement bytes in `dst`.
pub fn serializeI256BytesBe(v: I256, dst: []u8): SerdeError![]const u8 {
    return serializeU256BytesBe(v.asU256(), dst);
}

/// Deserialize `I256` from exactly 32 big-endian two's-complement bytes.
pub fn deserializeI256BytesBe(src: []const u8): SerdeError!I256 {
    const u = try deserializeU256BytesBe(src);
    return I256.fromU256Bits(u);
}

/// Serialize `I256` into 32 little-endian two's-complement bytes in `dst`.
pub fn serializeI256BytesLe(v: I256, dst: []u8): SerdeError![]const u8 {
    return serializeU256BytesLe(v.asU256(), dst);
}

/// Deserialize `I256` from exactly 32 little-endian two's-complement bytes.
pub fn deserializeI256BytesLe(src: []const u8): SerdeError!I256 {
    const u = try deserializeU256BytesLe(src);
    return I256.fromU256Bits(u);
}
