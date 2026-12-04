// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Serde helpers for serializing and deserializing fixed-size arrays larger than 32 elements.
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/serde/big_array.rs`).

import { FEATURE_SERDE } from "./shared.cp";

/// Error type returned by big-array serialization/deserialization helpers.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub err SerdeBigArrayError {
    InvalidLength,
    BufferTooSmall,
    SerializeFailed,
    DeserializeFailed,
}

/// Sequential element writer mirroring `serde::ser::SerializeTuple`.
@cfg(FEATURE_SERDE)
pub trait BigArraySerializer {
    /// Write a single `u8` element into the tuple stream.
    fn write_u8(*_, val: u8): void!SerdeBigArrayError;
    /// Write a single `u16` element into the tuple stream.
    fn write_u16(*_, val: u16): void!SerdeBigArrayError;
    /// Write a single `i16` element into the tuple stream.
    fn write_i16(*_, val: i16): void!SerdeBigArrayError;
    /// Finish the tuple sequence.
    fn end(*_): void!SerdeBigArrayError;
}

/// Sequential element reader mirroring `serde::de::SeqAccess`.
@cfg(FEATURE_SERDE)
pub trait BigArrayDeserializer {
    /// Read the next `u8` element from the sequence, or `null` at end of sequence.
    fn next_u8(*_): u8?;
    /// Read the next `u16` element from the sequence, or `null` at end of sequence.
    fn next_u16(*_): u16?;
    /// Read the next `i16` element from the sequence, or `null` at end of sequence.
    fn next_i16(*_): i16?;
}

/// Trait for serializing and deserializing fixed-size arrays larger than 32 elements
/// (mirrors `miniz_oxide::serde::big_array::BigArray`).
///
/// Used by `HuffmanTable` (`[u8; 288]`, `[i16; 512]`, `[i16; 576]`, `[i16; 1024]`) and
/// `DecompressorOxide` code length arrays when the `serde` feature is enabled.
@cfg(FEATURE_SERDE)
pub trait BigArray {
    /// Expected number of elements in the array.
    static fn array_len(): usize;

    /// Human-readable expectation string matching Rust's `Visitor::expecting`.
    static fn expecting(): string;

    /// Serialize the fixed-size array into a byte slice buffer.
    fn serialize_bytes(out: []u8): usize!SerdeBigArrayError;

    /// Deserialize the fixed-size array from a byte slice buffer.
    static fn deserialize_bytes(input: []const u8): Self!SerdeBigArrayError;
}

/// Migrated from Rust `macro_rules! big_array!`:
/// Generates `BigArray` implementations for fixed-size arrays of arbitrary length `N`
/// (`288`, `512`, `576`, `1024`) with compile-time bounds and zero heap allocation.
@cfg(FEATURE_SERDE)
macro BigArrayU8Impl(target) {
    pub fn serialize_to_slice(out: []u8): usize!SerdeBigArrayError {
        const n = _.data.len;
        if (out.len < n) {
            return SerdeBigArrayError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[i];
            i += 1;
        }
        return n;
    }
}

/// Fixed-size `[288]u8` wrapper implementing `BigArray` (corresponds to `big_array! { 288 }`).
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BigArrayU8_288 {
    pub data: [288]u8 = [0; 288];

    pub static fn default(): BigArrayU8_288 {
        return BigArrayU8_288{ data: [0; 288] };
    }
}

@cfg(FEATURE_SERDE)
impl BigArray for BigArrayU8_288 {
    static fn array_len(): usize {
        return 288;
    }

    static fn expecting(): string {
        return "an array of length 288";
    }

    fn serialize_bytes(out: []u8): usize!SerdeBigArrayError {
        if (out.len < 288) {
            return SerdeBigArrayError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < 288) {
            out[i] = _.data[i];
            i += 1;
        }
        return 288;
    }

    static fn deserialize_bytes(input: []const u8): BigArrayU8_288!SerdeBigArrayError {
        if (input.len < 288) {
            return SerdeBigArrayError.InvalidLength;
        }
        let res = BigArrayU8_288.default();
        let i: usize = 0;
        while (i < 288) {
            res.data[i] = input[i];
            i += 1;
        }
        return res;
    }
}

/// Fixed-size `[512]u8` wrapper implementing `BigArray` (corresponds to `big_array! { 512 }`).
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BigArrayU8_512 {
    pub data: [512]u8 = [0; 512];

    pub static fn default(): BigArrayU8_512 {
        return BigArrayU8_512{ data: [0; 512] };
    }
}

@cfg(FEATURE_SERDE)
impl BigArray for BigArrayU8_512 {
    static fn array_len(): usize {
        return 512;
    }

    static fn expecting(): string {
        return "an array of length 512";
    }

    fn serialize_bytes(out: []u8): usize!SerdeBigArrayError {
        if (out.len < 512) {
            return SerdeBigArrayError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < 512) {
            out[i] = _.data[i];
            i += 1;
        }
        return 512;
    }

    static fn deserialize_bytes(input: []const u8): BigArrayU8_512!SerdeBigArrayError {
        if (input.len < 512) {
            return SerdeBigArrayError.InvalidLength;
        }
        let res = BigArrayU8_512.default();
        let i: usize = 0;
        while (i < 512) {
            res.data[i] = input[i];
            i += 1;
        }
        return res;
    }
}

/// Fixed-size `[576]i16` wrapper implementing `BigArray` (corresponds to `big_array! { 576 }`).
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BigArrayI16_576 {
    pub data: [576]i16 = [0; 576];

    pub static fn default(): BigArrayI16_576 {
        return BigArrayI16_576{ data: [0; 576] };
    }
}

@cfg(FEATURE_SERDE)
impl BigArray for BigArrayI16_576 {
    static fn array_len(): usize {
        return 576;
    }

    static fn expecting(): string {
        return "an array of length 576";
    }

    fn serialize_bytes(out: []u8): usize!SerdeBigArrayError {
        if (out.len < 576 * 2) {
            return SerdeBigArrayError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < 576) {
            const v = _.data[i] as u16;
            out[i * 2] = (v & 0xFF) as u8;
            out[i * 2 + 1] = ((v >> 8) & 0xFF) as u8;
            i += 1;
        }
        return 576 * 2;
    }

    static fn deserialize_bytes(input: []const u8): BigArrayI16_576!SerdeBigArrayError {
        if (input.len < 576 * 2) {
            return SerdeBigArrayError.InvalidLength;
        }
        let res = BigArrayI16_576.default();
        let i: usize = 0;
        while (i < 576) {
            const lo = input[i * 2] as u16;
            const hi = input[i * 2 + 1] as u16;
            res.data[i] = (lo | (hi << 8)) as i16;
            i += 1;
        }
        return res;
    }
}

/// Fixed-size `[1024]i16` wrapper implementing `BigArray` (corresponds to `big_array! { 1024 }`).
@cfg(FEATURE_SERDE)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BigArrayI16_1024 {
    pub data: [1024]i16 = [0; 1024];

    pub static fn default(): BigArrayI16_1024 {
        return BigArrayI16_1024{ data: [0; 1024] };
    }
}

@cfg(FEATURE_SERDE)
impl BigArray for BigArrayI16_1024 {
    static fn array_len(): usize {
        return 1024;
    }

    static fn expecting(): string {
        return "an array of length 1024";
    }

    fn serialize_bytes(out: []u8): usize!SerdeBigArrayError {
        if (out.len < 1024 * 2) {
            return SerdeBigArrayError.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < 1024) {
            const v = _.data[i] as u16;
            out[i * 2] = (v & 0xFF) as u8;
            out[i * 2 + 1] = ((v >> 8) & 0xFF) as u8;
            i += 1;
        }
        return 1024 * 2;
    }

    static fn deserialize_bytes(input: []const u8): BigArrayI16_1024!SerdeBigArrayError {
        if (input.len < 1024 * 2) {
            return SerdeBigArrayError.InvalidLength;
        }
        let res = BigArrayI16_1024.default();
        let i: usize = 0;
        while (i < 1024) {
            const lo = input[i * 2] as u16;
            const hi = input[i * 2 + 1] as u16;
            res.data[i] = (lo | (hi << 8)) as i16;
            i += 1;
        }
        return res;
    }
}

/// Generic helper mirroring `big_array!` for serializing any `u8` slice of expected length `expected_len`.
@cfg(FEATURE_SERDE)
pub fn serialize_big_array_u8(data: []const u8, out: []u8): usize!SerdeBigArrayError {
    if (out.len < data.len) {
        return SerdeBigArrayError.BufferTooSmall;
    }
    let i: usize = 0;
    while (i < data.len) {
        out[i] = data[i];
        i += 1;
    }
    return data.len;
}

/// Generic helper mirroring `big_array!` for deserializing into any `u8` slice.
@cfg(FEATURE_SERDE)
pub fn deserialize_big_array_u8(input: []const u8, dst: []u8): void!SerdeBigArrayError {
    if (input.len < dst.len) {
        return SerdeBigArrayError.InvalidLength;
    }
    let i: usize = 0;
    while (i < dst.len) {
        dst[i] = input[i];
        i += 1;
    }
}

/// Generic helper mirroring `big_array!` for serializing any `i16` slice as little-endian bytes.
@cfg(FEATURE_SERDE)
pub fn serialize_big_array_i16(data: []const i16, out: []u8): usize!SerdeBigArrayError {
    const needed = data.len * 2;
    if (out.len < needed) {
        return SerdeBigArrayError.BufferTooSmall;
    }
    let i: usize = 0;
    while (i < data.len) {
        const v = data[i] as u16;
        out[i * 2] = (v & 0xFF) as u8;
        out[i * 2 + 1] = ((v >> 8) & 0xFF) as u8;
        i += 1;
    }
    return needed;
}

/// Generic helper mirroring `big_array!` for deserializing little-endian bytes into any `i16` slice.
@cfg(FEATURE_SERDE)
pub fn deserialize_big_array_i16(input: []const u8, dst: []i16): void!SerdeBigArrayError {
    const needed = dst.len * 2;
    if (input.len < needed) {
        return SerdeBigArrayError.InvalidLength;
    }
    let i: usize = 0;
    while (i < dst.len) {
        const lo = input[i * 2] as u16;
        const hi = input[i * 2 + 1] as u16;
        dst[i] = (lo | (hi << 8)) as i16;
        i += 1;
    }
}
