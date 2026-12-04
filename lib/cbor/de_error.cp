// Source: crates.io/ciborium v0.2.2 (https://github.com/enarx/ciborium)
// 1:1 CP port of `ciborium::de::Error`, reader entrypoints (`from_reader`,
// `from_reader_with_buffer`, `from_reader_with_recursion_limit`), and `mkvisit!` macro helper.

const std = @import("std");
import { CborValue, CborTag } from "./value.cp";
import { decodeWithMaxDepth } from "./cbor.cp";

/// Compile-time feature gate mirroring `#[cfg(feature = "std")]`.
const FEATURE_CBOR_STD: bool = true;

/// Default recursion limit used by `fromReader` (`ciborium::de::from_reader`).
pub const CBOR_DEFAULT_RECURSION_LIMIT: usize = 128;

/// Default scratch buffer size used by `fromReader` (`ciborium::de::from_reader`).
pub const CBOR_DEFAULT_BUFFER_SIZE: usize = 4096;

/// Low-level decoder error kind mirroring `ciborium_ll::Error<T>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LowLevelErrorKind: u8 {
    /// Underlying reader I/O failure.
    Io = 0,
    /// Malformed CBOR wire syntax at `offset`.
    Syntax = 1,
}

/// Low-level decoder error mirroring `ciborium_ll::Error<T>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LowLevelError {
    /// Error discriminant.
    pub kind: LowLevelErrorKind = .Syntax,
    /// Stream byte offset for syntax errors.
    pub offset: usize = 0,
    /// Human-readable I/O error message.
    pub io_msg: []const u8 = "",

    /// Construct a low-level I/O error.
    pub static fn io(msg: []const u8): LowLevelError {
        return LowLevelError{ kind: .Io, offset: 0, io_msg: msg };
    }

    /// Construct a low-level syntax error at `offset`.
    pub static fn syntax(offset: usize): LowLevelError {
        return LowLevelError{ kind: .Syntax, offset: offset, io_msg: "" };
    }
}

/// Kind discriminant for `CborDeError` (`ciborium::de::Error<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CborDeErrorKind: u8 {
    /// An error occurred while reading bytes from the underlying source.
    Io = 0,
    /// An error occurred while parsing CBOR wire syntax at `offset`.
    Syntax = 1,
    /// An error occurred while processing a parsed value at optional `offset`.
    Semantic = 2,
    /// The input caused the deserializer to exceed the recursion limit.
    RecursionLimitExceeded = 3,
}

/// An error occurred during CBOR deserialization (`ciborium::de::Error<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborDeError {
    /// Error category discriminant.
    pub kind: CborDeErrorKind = .Semantic,
    /// Optional byte offset in the CBOR input stream.
    pub offset: usize? = null,
    /// Human-readable diagnostic description.
    pub message: []const u8 = "",

    /// Construct an `Io` deserialization error (`Error::Io`).
    pub static fn io(msg: []const u8): CborDeError {
        return CborDeError{
            kind: .Io,
            offset: null,
            message: msg,
        };
    }

    /// Construct a `Syntax` deserialization error at `offset` (`Error::Syntax`).
    pub static fn syntax(offset: usize): CborDeError {
        return CborDeError{
            kind: .Syntax,
            offset: offset,
            message: "CBOR syntax error",
        };
    }

    /// Helper method for composing a `Semantic` error (`Error::semantic`).
    pub static fn semantic(offset: usize?, msg: []const u8): CborDeError {
        return CborDeError{
            kind: .Semantic,
            offset: offset,
            message: msg,
        };
    }

    /// Construct a `RecursionLimitExceeded` error (`Error::RecursionLimitExceeded`).
    pub static fn recursionLimitExceeded(): CborDeError {
        return CborDeError{
            kind: .RecursionLimitExceeded,
            offset: null,
            message: "recursion limit exceeded",
        };
    }

    /// Construct a custom semantic error without an offset (`serde::de::Error::custom`).
    pub static fn custom(msg: []const u8): CborDeError {
        return CborDeError.semantic(null, msg);
    }

    /// Convert from a `LowLevelError` (`From<ciborium_ll::Error<T>> for Error<T>`).
    pub static fn fromLowLevel(err: LowLevelError): CborDeError {
        switch (err.kind) {
            .Io => return CborDeError.io(err.io_msg),
            .Syntax => return CborDeError.syntax(err.offset),
        }
    }

    /// Returns `true` if this is an `Io` error.
    pub fn isIo(): bool {
        return _.kind == .Io;
    }

    /// Returns `true` if this is a `Syntax` error.
    pub fn isSyntax(): bool {
        return _.kind == .Syntax;
    }

    /// Returns `true` if this is a `Semantic` error.
    pub fn isSemantic(): bool {
        return _.kind == .Semantic;
    }

    /// Returns `true` if this is a `RecursionLimitExceeded` error.
    pub fn isRecursionLimitExceeded(): bool {
        return _.kind == .RecursionLimitExceeded;
    }

    /// Returns the error kind label as a static string.
    pub fn kindName(): []const u8 {
        switch (_.kind) {
            .Io => return "Io",
            .Syntax => return "Syntax",
            .Semantic => return "Semantic",
            .RecursionLimitExceeded => return "RecursionLimitExceeded",
        }
    }
}

/// Configuration for CBOR stream deserialization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborDeConfig {
    /// Maximum nested container recursion depth allowed.
    pub recursion_limit: usize = CBOR_DEFAULT_RECURSION_LIMIT,
    /// Scratch buffer capacity hint in bytes.
    pub buffer_size: usize = CBOR_DEFAULT_BUFFER_SIZE,

    /// Construct default deserialization configuration.
    pub static fn default(): CborDeConfig {
        return CborDeConfig{};
    }

    /// Return a copy with a custom `recursion_limit`.
    pub fn withRecursionLimit(limit: usize): CborDeConfig {
        return CborDeConfig{
            recursion_limit: limit,
            buffer_size: _.buffer_size,
        };
    }

    /// Return a copy with a custom `buffer_size`.
    pub fn withBufferSize(size: usize): CborDeConfig {
        return CborDeConfig{
            recursion_limit: _.recursion_limit,
            buffer_size: size,
        };
    }
}

/// Result wrapper pairing a decoded `CborValue` or a structured `CborDeError`.
pub enum CborDeResult {
    /// Successfully decoded CBOR value.
    ok: CborValue,
    /// Structured deserialization failure.
    err: CborDeError,

    /// Returns `true` when decoding succeeded.
    pub fn isOk(): bool {
        switch (_) {
            .ok => return true,
            .err => return false,
        }
    }

    /// Returns `true` when decoding failed.
    pub fn isErr(): bool {
        return !_.isOk();
    }

    /// Returns the decoded `CborValue` or `null` on error.
    pub fn okValue(): CborValue? {
        switch (_) {
            .ok => |v| return v,
            .err => return null,
        }
    }

    /// Returns the `CborDeError` or `null` on success.
    pub fn errValue(): CborDeError? {
        switch (_) {
            .ok => return null,
            .err => |e| return e,
        }
    }
}

/// Trait abstracting a byte reader source for CBOR deserialization (`ciborium_io::Read`).
pub trait CborRead {
    /// Pulls up to `out.len` bytes into `out`, returning the number of bytes read.
    fn readBytes(*_, out: []u8): usize;

    /// Returns the number of unread bytes remaining, if known.
    fn remaining(): usize;
}

/// In-memory byte-slice reader implementing `CborRead`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceCborReader {
    /// Underlying immutable byte slice.
    pub data: []const u8 = "",
    /// Current read cursor offset.
    pub pos: usize = 0,

    /// Construct a `SliceCborReader` positioned at offset 0.
    pub static fn new(data: []const u8): SliceCborReader {
        return SliceCborReader{ data: data, pos: 0 };
    }

    /// Returns the unread tail slice.
    pub fn rest(): []const u8 {
        if (_.pos >= _.data.len) {
            return "";
        }
        return _.data[_.pos.._.data.len];
    }

    /// Resets the cursor to the beginning of `data`.
    pub fn rewind(*_) {
        _.pos = 0;
    }
}

impl CborRead for SliceCborReader {
    pub fn readBytes(*_, out: []u8): usize {
        if (_.pos >= _.data.len || out.len == 0) {
            return 0;
        }
        const avail = _.data.len - _.pos;
        const n = if (avail < out.len) avail else out.len;
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += n;
        return n;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }
}

/// Deserializes a `CborValue` from a byte slice using the default recursion limit
/// (`ciborium::de::from_reader`).
@cfg(FEATURE_CBOR_STD)
pub fn fromReader(allocator: std.mem.Allocator, bytes: []const u8): CborDeResult {
    return fromReaderWithRecursionLimit(allocator, bytes, CBOR_DEFAULT_RECURSION_LIMIT);
}

/// Deserializes a `CborValue` from a byte slice using a caller-supplied scratch buffer
/// (`ciborium::de::from_reader_with_buffer`).
@cfg(FEATURE_CBOR_STD)
pub fn fromReaderWithBuffer(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    scratch: []u8,
): CborDeResult {
    * = scratch;
    return fromReaderWithRecursionLimit(allocator, bytes, CBOR_DEFAULT_RECURSION_LIMIT);
}

/// Deserializes a `CborValue` from a byte slice with an explicit recursion limit
/// (`ciborium::de::from_reader_with_recursion_limit`).
@cfg(FEATURE_CBOR_STD)
pub fn fromReaderWithRecursionLimit(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    recursion_limit: usize,
): CborDeResult {
    const decoded = decodeWithMaxDepth(allocator, bytes, recursion_limit) catch |e| {
        if (e == error.MaxDepthExceeded) {
            return CborDeResult{ .err = CborDeError.recursionLimitExceeded() };
        }
        if (e == error.UnexpectedEof) {
            return CborDeResult{ .err = CborDeError.syntax(bytes.len) };
        }
        if (e == error.OutOfMemory) {
            return CborDeResult{ .err = CborDeError.io("out of memory") };
        }
        return CborDeResult{ .err = CborDeError.semantic(0, "CBOR decode failed") };
    };
    return CborDeResult{ .ok = decoded };
}

// ============================================================================
// Migrated `mkvisit!` Macro Helper (`ciborium-0.2.2/src/value/de.rs:41`)
// ============================================================================

/// Visitor helper mirroring `macro_rules! mkvisit!` in `ciborium/src/value/de.rs:41`.
///
/// Converts primitive Rust/CP scalar values into `CborValue` variants without
/// boilerplate repetition across integer, float, boolean, string, and byte visitors.
pub struct CborValueVisitor {
    _unused: u8 = 0,

    /// Visit an `i8` into `CborValue`.
    pub static fn visitI8(v: i8): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Visit an `i16` into `CborValue`.
    pub static fn visitI16(v: i16): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Visit an `i32` into `CborValue`.
    pub static fn visitI32(v: i32): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Visit an `i64` into `CborValue`.
    pub static fn visitI64(v: i64): CborValue {
        return CborValue{ .integer = v };
    }

    /// Visit a `u8` into `CborValue`.
    pub static fn visitU8(v: u8): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Visit a `u16` into `CborValue`.
    pub static fn visitU16(v: u16): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Visit a `u32` into `CborValue`.
    pub static fn visitU32(v: u32): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Visit a `u64` into `CborValue`.
    pub static fn visitU64(v: u64): CborValue {
        return CborValue{ .uinteger = v };
    }

    /// Visit an `f32` into `CborValue`.
    pub static fn visitF32(v: f32): CborValue {
        return CborValue{ .float_val = v as f64 };
    }

    /// Visit an `f64` into `CborValue`.
    pub static fn visitF64(v: f64): CborValue {
        return CborValue{ .float_val = v };
    }

    /// Visit a `bool` into `CborValue`.
    pub static fn visitBool(v: bool): CborValue {
        return CborValue{ .boolean = v };
    }

    /// Visit a UTF-8 text slice into `CborValue`.
    pub static fn visitStr(v: []const u8): CborValue {
        return CborValue{ .text = v };
    }

    /// Visit a byte slice into `CborValue`.
    pub static fn visitBytes(v: []const u8): CborValue {
        return CborValue{ .bytes = v };
    }

    /// Visit a null / unit value into `CborValue`.
    pub static fn visitUnit(): CborValue {
        return CborValue{ .null_val = {} };
    }

    /// Visit a tagged value into `CborValue`.
    pub static fn visitTag(tag: u64, inner: *CborValue): CborValue {
        return CborValue{ .tag = CborTag{ tag: tag, value: inner } };
    }
}
