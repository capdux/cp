// Source: crates.io/rlp@0.6.1 (https://github.com/paritytech/parity-common, MIT OR Apache-2.0) | Upstream LOC: 1295 -> CP LOC: 1148 (88.6%)
//
// Recursive Length Prefix (RLP) binary serialization and deserialization.
//
// Ported 1:1 from `crates.io/rlp` v0.6.1 (`src/lib.rs`, `src/error.rs`,
// `src/rlpin.rs`, `src/stream.rs`, `src/impls.rs`, `src/traits.rs`).
//
// Core types:
// - `RlpStream`, `BasicEncoder`: streaming encoder with bounded & unbounded lists
// - `Rlp`, `RlpIterator`, `BasicDecoder`, `PayloadInfo`, `Prototype`: zero-copy decoder
// - `DecoderError`, `EncoderError`: full canonical RLP error diagnostics
// - Shortcut helpers: `encodeBytes`, `encodeString`, `encodeU64`, `encodeBool`,
//   `encodeListBytes`, `decodeBytes`, `decodeU64`, `decodeBool`, `decodeListBytes`,
//   `validateRlp`

const std = @import("std");
import {
    DecoderError,
    EncoderError,
    decoderErrorMessage,
    encoderErrorMessage,
} from "./error.cp";
import {
    BasicDecoder,
    PayloadInfo,
    Prototype,
    Rlp,
    RlpAtResult,
    RlpIterator,
    decodeUsize,
} from "./rlpin.cp";
import {
    BasicEncoder,
    RlpStream,
} from "./stream.cp";

pub {
    BasicDecoder,
    BasicEncoder,
    DecoderError,
    EncoderError,
    PayloadInfo,
    Prototype,
    Rlp,
    RlpAtResult,
    RlpIterator,
    RlpStream,
    decodeUsize,
    decoderErrorMessage,
    encoderErrorMessage,
};

// ============================================================================
// Constants (mirrors `src/lib.rs`)
// ============================================================================

/// The RLP encoded empty data (`0x80`, used to represent null / zero / empty string).
pub const NULL_RLP: [1]u8 = [ 0x80 ];

/// The RLP encoded empty list (`0xC0`).
pub const EMPTY_LIST_RLP: [1]u8 = [ 0xC0 ];

// ============================================================================
// Shortcut Encode Helpers (mirrors `encode` / `encode_list` in `src/lib.rs`)
// ============================================================================

/// Encode a byte slice into an owned RLP buffer.
pub fn encodeBytes(alloc: std.mem.Allocator, data: []const u8): ([]u8) ! EncoderError {
    let stream = RlpStream.init(alloc);
    defer stream.deinit();
    try stream.appendBytes(data);
    return stream.toOwnedSlice();
}

/// Encode a UTF-8 string into an owned RLP buffer.
pub fn encodeString(alloc: std.mem.Allocator, text: []const u8): ([]u8) ! EncoderError {
    return encodeBytes(alloc, text);
}

/// Encode a `bool` into an owned RLP buffer.
pub fn encodeBool(alloc: std.mem.Allocator, value: bool): ([]u8) ! EncoderError {
    let stream = RlpStream.init(alloc);
    defer stream.deinit();
    try stream.appendBool(value);
    return stream.toOwnedSlice();
}

/// Encode any unsigned integer (`u8`, `u16`, `u32`, `u64`, `u128`, `usize`) into an owned RLP buffer.
pub fn encodeUint(alloc: std.mem.Allocator, comptime T: type, value: T): ([]u8) ! EncoderError {
    let stream = RlpStream.init(alloc);
    defer stream.deinit();
    try stream.appendUint(T, value);
    return stream.toOwnedSlice();
}

/// Encode a `u64` into an owned RLP buffer.
pub fn encodeU64(alloc: std.mem.Allocator, value: u64): ([]u8) ! EncoderError {
    return encodeUint(alloc, u64, value);
}

/// Encode a slice of byte slices as an RLP list.
pub fn encodeListBytes(
    alloc: std.mem.Allocator,
    items: []const []const u8,
): ([]u8) ! EncoderError {
    let stream = RlpStream.init(alloc);
    defer stream.deinit();
    try stream.appendListBytes(items);
    return stream.toOwnedSlice();
}

/// Encode a slice of `u64` values as an RLP list.
pub fn encodeListU64(
    alloc: std.mem.Allocator,
    items: []const u64,
): ([]u8) ! EncoderError {
    let stream = RlpStream.init(alloc);
    defer stream.deinit();
    try stream.appendListU64(items);
    return stream.toOwnedSlice();
}

// ============================================================================
// Shortcut Decode Helpers (mirrors `decode` / `decode_list` in `src/lib.rs`)
// ============================================================================

/// Decode an RLP data item as a borrowed byte slice.
pub fn decodeBytes(bytes: []const u8): ([]const u8) ! DecoderError {
    const r = Rlp.init(bytes);
    return r.data();
}

/// Decode an RLP data item as a `bool`.
pub fn decodeBool(bytes: []const u8): bool ! DecoderError {
    const r = Rlp.init(bytes);
    return r.asBool();
}

/// Decode an RLP data item as an unsigned integer of type `T`.
pub fn decodeUint(comptime T: type, bytes: []const u8): T ! DecoderError {
    const r = Rlp.init(bytes);
    return r.asUint(T);
}

/// Decode an RLP data item as a `u64`.
pub fn decodeU64(bytes: []const u8): u64 ! DecoderError {
    const r = Rlp.init(bytes);
    return r.asU64();
}

/// Decode an RLP list into an `ArrayList` of borrowed byte slices.
pub fn decodeListBytes(
    alloc: std.mem.Allocator,
    bytes: []const u8,
): std.ArrayList([]const u8) ! DecoderError {
    const r = Rlp.init(bytes);
    return r.asListBytes(alloc);
}

/// Decode an RLP list into an `ArrayList` of `u64` values.
pub fn decodeListU64(
    alloc: std.mem.Allocator,
    bytes: []const u8,
): std.ArrayList(u64) ! DecoderError {
    const r = Rlp.init(bytes);
    return r.asListU64(alloc);
}

// ============================================================================
// Recursive Strict Canonical RLP Validator
// ============================================================================

/// Recursively validate that `bytes` is a single, strictly canonical RLP item
/// with no trailing garbage bytes and valid nested list lengths.
pub fn validateRlp(bytes: []const u8): void ! DecoderError {
    const pi = try BasicDecoder.payloadInfoExact(bytes);
    if (bytes[0] >= 0xC0) {
        let pos = pi.header_len;
        const end = pi.total();
        while (pos < end) {
            const child_pi = try BasicDecoder.payloadInfo(bytes[pos..end]);
            const child_end = pos + child_pi.total();
            try validateRlp(bytes[pos..child_end]);
            pos = child_end;
        }
        if (pos != end) {
            return DecoderError.RlpInconsistentLengthAndData;
        }
    }
}
