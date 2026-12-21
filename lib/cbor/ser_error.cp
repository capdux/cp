// Source: crates.io/ciborium v0.2.2 (https://github.com/enarx/ciborium)
// 1:1 CP port of `ciborium::ser::Error`, `into_writer`, `end!` macro helper,
// and `mkserialize!` macro helper.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { CborValue } from "./value.cp";
import { encode, encodeCanonical } from "./cbor.cp";

/// Compile-time feature gate mirroring `#[cfg(feature = "std")]`.
const FEATURE_CBOR_STD: bool = true;

/// CBOR break stop code (`0xff`) used to terminate indefinite-length items.
pub const CBOR_BREAK_BYTE: u8 = 0xff;

/// Kind discriminant for `CborSerError` (`ciborium::ser::Error<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CborSerErrorKind: u8 {
    /// An error occurred while writing bytes to the underlying sink.
    Io = 0,
    /// An error indicating a value that cannot be serialized.
    Value = 1,
}

/// An error occurred during CBOR serialization (`ciborium::ser::Error<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborSerError {
    /// Error category discriminant.
    pub kind: CborSerErrorKind = .Value,
    /// Human-readable description of the serialization failure.
    pub message: []const u8 = "",

    /// Construct an `Io` serialization error (`Error::Io`).
    pub static fn io(msg: []const u8): CborSerError {
        return CborSerError{ kind: .Io, message: msg };
    }

    /// Construct a `Value` serialization error (`Error::Value`).
    pub static fn value(msg: []const u8): CborSerError {
        return CborSerError{ kind: .Value, message: msg };
    }

    /// Construct a custom value serialization error (`serde::ser::Error::custom`).
    pub static fn custom(msg: []const u8): CborSerError {
        return CborSerError.value(msg);
    }

    /// Returns `true` if this is an `Io` error.
    pub fn isIo(): bool {
        return _.kind == .Io;
    }

    /// Returns `true` if this is a `Value` error.
    pub fn isValue(): bool {
        return _.kind == .Value;
    }

    /// Returns the error kind label as a static string.
    pub fn kindName(): []const u8 {
        switch (_.kind) {
            .Io => return "Io",
            .Value => return "Value",
        }
    }
}

/// Result wrapper for CBOR serialization operations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CborSerResult {
    /// Serialization succeeded, returning the number of bytes written.
    ok: usize,
    /// Serialization failed with a `CborSerError`.
    err: CborSerError,

    /// Returns `true` when serialization succeeded.
    pub fn isOk(): bool {
        switch (_) {
            .ok => return true,
            .err => return false,
        }
    }

    /// Returns `true` when serialization failed.
    pub fn isErr(): bool {
        return !_.isOk();
    }

    /// Returns the byte count written, or `null` on error.
    pub fn bytesWritten(): usize? {
        switch (_) {
            .ok => |n| return n,
            .err => return null,
        }
    }

    /// Returns the `CborSerError`, or `null` on success.
    pub fn errValue(): CborSerError? {
        switch (_) {
            .ok => return null,
            .err => |e| return e,
        }
    }
}

/// Trait abstracting a byte writer sink for CBOR serialization (`ciborium_io::Write`).
pub trait CborWrite {
    /// Writes all bytes in `data` to the sink, returning `CborSerError` on failure.
    fn writeAll(*_, data: []const u8): CborSerResult;

    /// Flushes any buffered output to the underlying sink.
    fn flush(*_): CborSerResult;
}

/// Growable byte-buffer writer implementing `CborWrite`.
pub struct BufferCborWriter {
    /// Backing byte storage.
    pub buf: OwnedBytes,
    /// Allocator used to grow `buf`.
    pub allocator: std.mem.Allocator,

    /// Construct a new empty `BufferCborWriter`.
    pub static fn init(allocator: std.mem.Allocator): BufferCborWriter {
        return BufferCborWriter{
            buf: OwnedBytes.init(allocator),
            allocator: allocator,
        };
    }

    /// Release all backing memory.
    pub fn deinit(*_) {
        _.buf.deinit();
    }

    /// Return the currently written bytes as a slice.
    pub fn items(): []const u8 {
        return _.buf.asSlice();
    }

    /// Return the current byte length.
    pub fn len(): usize {
        return _.buf.length();
    }

    /// Clear written bytes while retaining capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }
}

impl CborWrite for BufferCborWriter {
    pub fn writeAll(*_, data: []const u8): CborSerResult {
        _.buf.appendSlice(data) catch {
            return CborSerResult{ .err = CborSerError.io("out of memory") };
        };
        return CborSerResult{ .ok = data.len };
    }

    pub fn flush(*_): CborSerResult {
        return CborSerResult{ .ok = 0 };
    }
}

/// Serializes a `CborValue` into a `BufferCborWriter` (`ciborium::ser::into_writer`).
@cfg(FEATURE_CBOR_STD)
pub fn intoWriter(
    allocator: std.mem.Allocator,
    value: CborValue,
    writer: *BufferCborWriter,
): CborSerResult {
    const encoded = encode(allocator, value) catch {
        return CborSerResult{ .err = CborSerError.value("CBOR encode failed") };
    };
    defer unsafe { allocator.free(encoded); }
    return writer.writeAll(encoded);
}

/// Serializes a `CborValue` using RFC 8949 deterministic canonical encoding into
/// a `BufferCborWriter`.
@cfg(FEATURE_CBOR_STD)
pub fn intoWriterCanonical(
    allocator: std.mem.Allocator,
    value: CborValue,
    writer: *BufferCborWriter,
): CborSerResult {
    const encoded = encodeCanonical(allocator, value) catch {
        return CborSerResult{ .err = CborSerError.value("CBOR canonical encode failed") };
    };
    defer unsafe { allocator.free(encoded); }
    return writer.writeAll(encoded);
}

// ============================================================================
// Migrated `end!` Macro Helper (`ciborium-0.2.2/src/ser/mod.rs:325`)
// ============================================================================

/// Compound serializer state mirroring `macro_rules! end!` in `ciborium/src/ser/mod.rs:325`.
///
/// Tracks whether a compound CBOR container (sequence, tuple, map, struct) was
/// opened with a known definite length or indefinite length; calling `end` emits
/// the `0xff` break byte only for indefinite-length containers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborCompoundState {
    /// Whether this compound container has a definite length header.
    pub definite: bool = true,
    /// Number of items already emitted into this container.
    pub emitted: usize = 0,
    /// Expected number of items when `definite == true`.
    pub expected: usize? = null,
    /// Whether `end()` has already finalized this container.
    pub finished: bool = false,

    /// Begin a definite-length compound container.
    pub static fn beginDefinite(len: usize): CborCompoundState {
        return CborCompoundState{
            definite: true,
            emitted: 0,
            expected: len,
            finished: false,
        };
    }

    /// Begin an indefinite-length compound container (terminated by `0xff`).
    pub static fn beginIndefinite(): CborCompoundState {
        return CborCompoundState{
            definite: false,
            emitted: 0,
            expected: null,
            finished: false,
        };
    }

    /// Record one emitted item in the compound container.
    pub fn recordItem(*_) {
        _.emitted += 1;
    }

    /// Finalize the compound container (`end!` macro expansion).
    ///
    /// If `definite` is `false`, appends the CBOR break stop code (`0xff`) to
    /// `writer`. If `definite` is `true`, validates that `emitted == expected`.
    pub fn end(*_, writer: *BufferCborWriter): CborSerResult {
        if (_.finished) {
            return CborSerResult{ .err = CborSerError.value("compound already ended") };
        }
        _.finished = true;
        if (!_.definite) {
            const brk: [1]u8 = .{CBOR_BREAK_BYTE};
            return writer.writeAll(&brk);
        }
        if (exp := _.expected) {
            if (_.emitted != exp) {
                return CborSerResult{
                    .err = CborSerError.value("definite container item count mismatch"),
                };
            }
        }
        return CborSerResult{ .ok = 0 };
    }
}

// ============================================================================
// Migrated `mkserialize!` Macro Helper (`ciborium-0.2.2/src/value/ser.rs:83`)
// ============================================================================

/// Value serializer helper mirroring `macro_rules! mkserialize!` in `ciborium/src/value/ser.rs:83`.
///
/// Converts primitive scalar types directly into `CborValue` instances.
pub struct CborValueSerializer {
    _unused: u8 = 0,

    /// Serialize `bool` into `CborValue`.
    pub static fn serializeBool(v: bool): CborValue {
        return CborValue{ .boolean = v };
    }

    /// Serialize `i8` into `CborValue`.
    pub static fn serializeI8(v: i8): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Serialize `i16` into `CborValue`.
    pub static fn serializeI16(v: i16): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Serialize `i32` into `CborValue`.
    pub static fn serializeI32(v: i32): CborValue {
        return CborValue{ .integer = v as i64 };
    }

    /// Serialize `i64` into `CborValue`.
    pub static fn serializeI64(v: i64): CborValue {
        return CborValue{ .integer = v };
    }

    /// Serialize `u8` into `CborValue`.
    pub static fn serializeU8(v: u8): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Serialize `u16` into `CborValue`.
    pub static fn serializeU16(v: u16): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Serialize `u32` into `CborValue`.
    pub static fn serializeU32(v: u32): CborValue {
        return CborValue{ .uinteger = v as u64 };
    }

    /// Serialize `u64` into `CborValue`.
    pub static fn serializeU64(v: u64): CborValue {
        return CborValue{ .uinteger = v };
    }

    /// Serialize `f32` into `CborValue`.
    pub static fn serializeF32(v: f32): CborValue {
        return CborValue{ .float_val = v as f64 };
    }

    /// Serialize `f64` into `CborValue`.
    pub static fn serializeF64(v: f64): CborValue {
        return CborValue{ .float_val = v };
    }

    /// Serialize UTF-8 text into `CborValue`.
    pub static fn serializeStr(v: []const u8): CborValue {
        return CborValue{ .text = v };
    }

    /// Serialize raw bytes into `CborValue`.
    pub static fn serializeBytes(v: []const u8): CborValue {
        return CborValue{ .bytes = v };
    }

    /// Serialize unit / none into `CborValue.null_val`.
    pub static fn serializeNone(): CborValue {
        return CborValue{ .null_val = {} };
    }
}
