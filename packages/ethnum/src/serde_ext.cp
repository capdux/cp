// Extended `ethnum::serde` codecs: JSON quoted/unquoted decimal and hex serialization,
// configurable `U256Codec` / `I256Codec`, native-endian 32-byte codecs, and Ethereum ABI word packing.
// Mirrors `crates.io/ethnum@1.5.3/src/serde.rs` (`serialized`, `decimal`, `prefixed`, `unprefixed`, `bytes`).

const std = @import("std");
import { SerdeError } from "./error.cp";
import { U256 } from "./u256.cp";
import { I256 } from "./i256.cp";
import {
    serializeU256Decimal,
    deserializeU256Decimal,
    serializeI256Decimal,
    deserializeI256Decimal,
    serializeU256Prefixed,
    deserializeU256Prefixed,
    serializeI256Prefixed,
    deserializeI256Prefixed,
    serializeU256Unprefixed,
    deserializeU256Unprefixed,
    deserializeU256Flexible,
    deserializeI256Flexible,
    serializeU256HexWord,
    serializeU256HexWordRaw,
    serializeU256BytesBe,
    deserializeU256BytesBe,
    serializeU256BytesLe,
    deserializeU256BytesLe,
    serializeI256BytesBe,
    deserializeI256BytesBe,
    serializeI256BytesLe,
    deserializeI256BytesLe,
} from "./serde.cp";
import { toMinimalBeBytes, fromMinimalBeBytes } from "./evm_ops.cp";
import { formatI256Hex, formatI256UpperHex, formatU256UpperHex, formatU256UpperHexPrefixed } from "./fmt.cp";
import { parseI256Radix } from "./parse.cp";

/// Wire representation format for `U256Codec` / `I256Codec`.
pub enum SerdeFormat {
    /// Decimal ASCII digits (`"123456"`).
    Decimal,
    /// `0x`-prefixed minimal lowercase hex (`"0x1e240"`).
    PrefixedHex,
    /// Unprefixed minimal lowercase hex (`"1e240"`).
    UnprefixedHex,
    /// `0x`-prefixed 64-character zero-padded lowercase hex (`"0x000...1e240"`).
    PaddedHexWord,
    /// 32-byte big-endian raw binary.
    BytesBe,
    /// 32-byte little-endian raw binary.
    BytesLe,
    /// 32-byte native-endian raw binary.
    BytesNe,
    /// Minimal big-endian bytes with no leading zero bytes (RLP style).
    CompactBe,
}

/// Configurable codec for `U256` serialization and deserialization.
pub struct U256Codec {
    format: SerdeFormat,

    pub static fn init(format: SerdeFormat): U256Codec {
        return U256Codec{ .format = format };
    }

    /// Encode `v` into `dst` using the configured `SerdeFormat`.
    pub fn encode(v: U256, dst: []u8): SerdeError![]const u8 {
        return switch (_.format) {
            .Decimal => serializeU256Decimal(v, dst),
            .PrefixedHex => serializeU256Prefixed(v, dst),
            .UnprefixedHex => serializeU256Unprefixed(v, dst),
            .PaddedHexWord => serializeU256HexWord(v, dst),
            .BytesBe => serializeU256BytesBe(v, dst),
            .BytesLe => serializeU256BytesLe(v, dst),
            .BytesNe => serializeU256BytesNe(v, dst),
            .CompactBe => toMinimalBeBytes(v, dst),
        };
    }

    /// Decode a `U256` from `src` using the configured `SerdeFormat`.
    pub fn decode(src: []const u8): SerdeError!U256 {
        return switch (_.format) {
            .Decimal => deserializeU256Decimal(src),
            .PrefixedHex => deserializeU256Prefixed(src),
            .UnprefixedHex => deserializeU256Unprefixed(src),
            .PaddedHexWord => deserializeU256FixedHex(src),
            .BytesBe => deserializeU256BytesBe(src),
            .BytesLe => deserializeU256BytesLe(src),
            .BytesNe => deserializeU256BytesNe(src),
            .CompactBe => fromMinimalBeBytes(src),
        };
    }
}

/// Configurable codec for `I256` serialization and deserialization.
pub struct I256Codec {
    format: SerdeFormat,

    pub static fn init(format: SerdeFormat): I256Codec {
        return I256Codec{ .format = format };
    }

    /// Encode `v` into `dst` using the configured `SerdeFormat`.
    pub fn encode(v: I256, dst: []u8): SerdeError![]const u8 {
        return switch (_.format) {
            .Decimal => serializeI256Decimal(v, dst),
            .PrefixedHex => serializeI256Prefixed(v, dst),
            .UnprefixedHex => serializeI256Unprefixed(v, dst),
            .PaddedHexWord => serializeU256HexWord(v.asU256(), dst),
            .BytesBe => serializeI256BytesBe(v, dst),
            .BytesLe => serializeI256BytesLe(v, dst),
            .BytesNe => serializeI256BytesNe(v, dst),
            .CompactBe => serializeI256BytesBe(v, dst),
        };
    }

    /// Decode an `I256` from `src` using the configured `SerdeFormat`.
    pub fn decode(src: []const u8): SerdeError!I256 {
        return switch (_.format) {
            .Decimal => deserializeI256Decimal(src),
            .PrefixedHex => deserializeI256Prefixed(src),
            .UnprefixedHex => deserializeI256Unprefixed(src),
            .PaddedHexWord => {
                const u = try deserializeU256FixedHex(src);
                return I256.fromU256Bits(u);
            },
            .BytesBe => deserializeI256BytesBe(src),
            .BytesLe => deserializeI256BytesLe(src),
            .BytesNe => deserializeI256BytesNe(src),
            .CompactBe => deserializeI256BytesBe(src),
        };
    }
}

// ============================================================================
// Native-endian 32-byte codecs (`ethnum::serde::bytes::ne`)
// ============================================================================

/// Serialize `U256` into 32 native-endian bytes.
pub fn serializeU256BytesNe(v: U256, dst: []u8): SerdeError![]const u8 {
    return serializeU256BytesLe(v, dst);
}

/// Deserialize `U256` from 32 native-endian bytes.
pub fn deserializeU256BytesNe(src: []const u8): SerdeError!U256 {
    return deserializeU256BytesLe(src);
}

/// Serialize `I256` into 32 native-endian bytes.
pub fn serializeI256BytesNe(v: I256, dst: []u8): SerdeError![]const u8 {
    return serializeI256BytesLe(v, dst);
}

/// Deserialize `I256` from 32 native-endian bytes.
pub fn deserializeI256BytesNe(src: []const u8): SerdeError!I256 {
    return deserializeI256BytesLe(src);
}

// ============================================================================
// Fixed 64-char hex word & signed unprefixed hex codecs
// ============================================================================

/// Deserialize a `U256` from a fixed 66-byte `"0x" + 64 hex chars` or 64-byte raw hex word.
pub fn deserializeU256FixedHex(src: []const u8): SerdeError!U256 {
    if (src.len == 66) {
        if (src[0] != '0' || (src[1] != 'x' && src[1] != 'X')) {
            return SerdeError.InvalidPrefix;
        }
        return deserializeU256Unprefixed(src[2..66]);
    }
    if (src.len == 64) {
        return deserializeU256Unprefixed(src);
    }
    return SerdeError.InvalidLength;
}

/// Serialize an `I256` as an unprefixed two's-complement lowercase hex string.
pub fn serializeI256Unprefixed(v: I256, dst: []u8): SerdeError![]const u8 {
    return formatI256Hex(v, dst) catch return SerdeError.BufferTooSmall;
}

/// Deserialize an `I256` from an unprefixed signed hex string (e.g. `"-ff"` or `"ff"`).
pub fn deserializeI256Unprefixed(src: []const u8): SerdeError!I256 {
    return parseI256Radix(src, 16) catch return SerdeError.InvalidHex;
}

/// Serialize a `U256` as an uppercase `0X`-prefixed hex string.
pub fn serializeU256UpperPrefixed(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256UpperHexPrefixed(v, dst) catch return SerdeError.BufferTooSmall;
}

/// Serialize a `U256` as an uppercase unprefixed hex string.
pub fn serializeU256UpperUnprefixed(v: U256, dst: []u8): SerdeError![]const u8 {
    return formatU256UpperHex(v, dst) catch return SerdeError.BufferTooSmall;
}

/// Serialize an `I256` as an uppercase two's-complement hex string.
pub fn serializeI256UpperHex(v: I256, dst: []u8): SerdeError![]const u8 {
    return formatI256UpperHex(v, dst) catch return SerdeError.BufferTooSmall;
}

// ============================================================================
// JSON quoted/unquoted string helpers (`ethnum::serde::serialized`)
// ============================================================================

/// Serialize a `U256` as a JSON quoted `0x`-prefixed hex string (e.g. `"\"0x2a\""`).
pub fn serializeU256JsonHex(v: U256, dst: []u8): SerdeError![]const u8 {
    if (dst.len < 4) {
        return SerdeError.BufferTooSmall;
    }
    dst[0] = '"';
    const inner = try serializeU256Prefixed(v, dst[1 .. dst.len - 1]);
    dst[1 + inner.len] = '"';
    return dst[0 .. inner.len + 2];
}

/// Serialize a `U256` as a JSON quoted decimal string (e.g. `"\"42\""`).
pub fn serializeU256JsonDecimal(v: U256, dst: []u8): SerdeError![]const u8 {
    if (dst.len < 3) {
        return SerdeError.BufferTooSmall;
    }
    dst[0] = '"';
    const inner = try serializeU256Decimal(v, dst[1 .. dst.len - 1]);
    dst[1 + inner.len] = '"';
    return dst[0 .. inner.len + 2];
}

/// Serialize an `I256` as a JSON quoted decimal string (e.g. `"\"-42\""`).
pub fn serializeI256JsonDecimal(v: I256, dst: []u8): SerdeError![]const u8 {
    if (dst.len < 3) {
        return SerdeError.BufferTooSmall;
    }
    dst[0] = '"';
    const inner = try serializeI256Decimal(v, dst[1 .. dst.len - 1]);
    dst[1 + inner.len] = '"';
    return dst[0 .. inner.len + 2];
}

/// Deserialize a `U256` from a JSON token (accepts quoted `"0x..."`, quoted `"123"`, or bare `123`).
pub fn deserializeU256Json(src: []const u8): SerdeError!U256 {
    let s = trimAsciiWhitespace(src);
    if (s.len == 0) {
        return SerdeError.EmptyInput;
    }
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return deserializeU256Flexible(s);
}

/// Deserialize an `I256` from a JSON token (accepts quoted `"-0x..."`, quoted `"-123"`, or bare `-123`).
pub fn deserializeI256Json(src: []const u8): SerdeError!I256 {
    let s = trimAsciiWhitespace(src);
    if (s.len == 0) {
        return SerdeError.EmptyInput;
    }
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return deserializeI256Flexible(s);
}

fn trimAsciiWhitespace(src: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = src.len;
    while (start < end && isAsciiSpace(src[start])) {
        start += 1;
    }
    while (end > start && isAsciiSpace(src[end - 1])) {
        end -= 1;
    }
    return src[start..end];
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// ============================================================================
// Ethereum ABI 32-byte word batch encoding & decoding
// ============================================================================

/// Encode a slice of `U256` values into contiguous 32-byte big-endian Ethereum ABI words.
pub fn encodeAbiU256Slice(values: []const U256, dst: []u8): SerdeError![]const u8 {
    const need = values.len * 32;
    if (need > dst.len) {
        return SerdeError.BufferTooSmall;
    }
    for (i of 0..values.len) {
        const bytes = values[i].toBeBytes();
        const off = i * 32;
        @memcpy(dst[off .. off + 32], &bytes);
    }
    return dst[0..need];
}

/// Decode contiguous 32-byte big-endian Ethereum ABI words into `out`.
pub fn decodeAbiU256Slice(src: []const u8, out: []U256): SerdeError!usize {
    if ((src.len % 32) != 0) {
        return SerdeError.InvalidLength;
    }
    const count = src.len / 32;
    if (count > out.len) {
        return SerdeError.BufferTooSmall;
    }
    for (i of 0..count) {
        const off = i * 32;
        out[i] = try deserializeU256BytesBe(src[off .. off + 32]);
    }
    return count;
}

/// Encode a slice of `I256` values into contiguous 32-byte big-endian two's-complement ABI words.
pub fn encodeAbiI256Slice(values: []const I256, dst: []u8): SerdeError![]const u8 {
    const need = values.len * 32;
    if (need > dst.len) {
        return SerdeError.BufferTooSmall;
    }
    for (i of 0..values.len) {
        const bytes = values[i].toBeBytes();
        const off = i * 32;
        @memcpy(dst[off .. off + 32], &bytes);
    }
    return dst[0..need];
}

/// Decode contiguous 32-byte big-endian two's-complement ABI words into `out`.
pub fn decodeAbiI256Slice(src: []const u8, out: []I256): SerdeError!usize {
    if ((src.len % 32) != 0) {
        return SerdeError.InvalidLength;
    }
    const count = src.len / 32;
    if (count > out.len) {
        return SerdeError.BufferTooSmall;
    }
    for (i of 0..count) {
        const off = i * 32;
        out[i] = try deserializeI256BytesBe(src[off .. off + 32]);
    }
    return count;
}
