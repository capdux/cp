// Variable-length (QUIC RFC 9000 / MLS) byte vectors and slices:
// VLBytes, VLByteVec, VLByteSlice, SecretVLBytes, SecretVLByteVec.
// Ported 1:1 from Rust `tls_codec` 0.5.0 (`src/quic_vec.rs`).
const std = @import("std");
import {
    TlsError,
    UsizeResult,
    BytesResult,
    ByteReader,
    DecodedPair,
    TlsResult,
    TlsBytesResult,
    checkedAllocLen,
    readBytesBounded,
    zeroizeBytes,
    appendHexDebug,
} from "./core_types.cp";
import { ContentLength, vlenReadLength, vlenWriteLength } from "./varint.cp";

/// Compute the serialized byte length of a QUIC variable-length byte slice.
pub fn vlBytesSerializedLen(bytes: []const u8): usize {
    const content_len = bytes.len;
    switch (ContentLength.fromUsize(content_len)) {
        .ok => |cl| return content_len + cl.tlsSerializedLen(),
        .err => |_| return content_len,
    }
}

/// Serialize a byte slice with QUIC varint length prefix to `writer`.
pub fn vlSerializeSliceTo(alloc: std.mem.Allocator, bytes: []const u8, writer: *std.ArrayList(u8)): UsizeResult {
    let len_len: usize = 0;
    switch (vlenWriteLength(alloc, writer, bytes.len)) {
        .ok => |n| len_len = n,
        .err => |e| return UsizeResult { err: e },
    }
    writer.appendSlice(alloc, bytes) catch {
        return UsizeResult { err: TlsError { EncodingError: "out of memory" } };
    };
    return UsizeResult { ok: len_len + bytes.len };
}

/// Serialize a byte slice with QUIC varint length prefix into a newly allocated byte list.
pub fn vlSerializeSliceBytes(alloc: std.mem.Allocator, bytes: []const u8): BytesResult {
    let len_len: usize = 0;
    switch (ContentLength.fromUsize(bytes.len)) {
        .ok => |cl| len_len = cl.tlsSerializedLen(),
        .err => |e| return BytesResult { err: e },
    }
    let total_len: usize = 0;
    switch (checkedAllocLen(bytes.len, len_len)) {
        .ok => |n| total_len = n,
        .err => |e| return BytesResult { err: e },
    }
    let out: std.ArrayList(u8) = .empty;
    out.ensureTotalCapacity(alloc, total_len) catch {
        return BytesResult { err: TlsError { EncodingError: "out of memory" } };
    };
    switch (vlSerializeSliceTo(alloc, bytes, &out)) {
        .ok => |_| return BytesResult { ok: out },
        .err => |e| {
            out.deinit(alloc);
            return BytesResult { err: e };
        },
    }
}

/// Read a QUIC variable-length byte payload from a `ByteReader`.
fn vlDeserializeFromReader(alloc: std.mem.Allocator, reader: *ByteReader): BytesResult {
    let length: usize = 0;
    switch (vlenReadLength(reader)) {
        .ok => |vr| length = vr.length,
        .err => |e| return BytesResult { err: e },
    }
    if (length == 0) {
        return BytesResult { ok: .empty };
    }
    return readBytesBounded(alloc, reader, length);
}

/// Read a QUIC variable-length byte payload from a byte slice, returning payload and remainder.
fn vlDeserializeFromSlice(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(std.ArrayList(u8)) {
    const Res = TlsBytesResult(std.ArrayList(u8));
    const Pair = DecodedPair(std.ArrayList(u8));
    let reader = ByteReader.new(bytes);
    let length: usize = 0;
    switch (vlenReadLength(&reader)) {
        .ok => |vr| length = vr.length,
        .err => |e| return Res { err: e },
    }
    const rem = reader.rest();
    if (length == 0) {
        return Res {
            ok: Pair {
                value: .empty,
                remainder: rem,
            },
        };
    }
    if (rem.len < length) {
        return Res {
            err: TlsError { DecodingError: "fewer bytes available than declared length" },
        };
    }
    let out: std.ArrayList(u8) = .empty;
    out.appendSlice(alloc, rem[0..length]) catch {
        out.deinit(alloc);
        return Res { err: TlsError { DecodingError: "out of memory" } };
    };
    return Res {
        ok: Pair {
            value: out,
            remainder: rem[length..],
        },
    };
}

/// Format a named VL byte container for debug output: `<Name> { 0x... }` or `<Name> { b"" }`.
fn formatVlDebug(alloc: std.mem.Allocator, type_name: []const u8, data: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, type_name);
    try out.appendSlice(alloc, " { ");
    try appendHexDebug(alloc, &out, data);
    try out.appendSlice(alloc, " }");
    return out.toOwnedSlice(alloc);
}

// ============================================================================
// VLBytes
// ============================================================================

/// Variable-length encoded byte vectors (QUIC RFC 9000 varint length prefix).
pub struct VLBytes {
    pub vec: std.ArrayList(u8),

    /// Generate a new variable-length byte vector from an owned byte list.
    pub static fn new(vec: std.ArrayList(u8)): VLBytes {
        return VLBytes { vec: vec };
    }

    /// Create a new `VLBytes` by copying `slice`.
    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const u8): !VLBytes {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, slice);
        return VLBytes { vec: buf };
    }

    /// Release memory held by this `VLBytes`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.vec.deinit(alloc);
    }

    /// Get a read-only slice of the underlying bytes.
    pub fn asSlice(): []const u8 {
        return _.vec.items;
    }

    /// Return the byte length.
    pub fn len(): usize {
        return _.vec.items.len;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.vec.items.len == 0;
    }

    /// Push a single byte onto the vector.
    pub fn push(*_, alloc: std.mem.Allocator, value: u8): !void {
        try _.vec.append(alloc, value);
    }

    /// Pop the last byte, or return `null` if empty.
    pub fn pop(*_): u8? {
        if (_.vec.items.len == 0) {
            return null;
        }
        const val = _.vec.items[_.vec.items.len - 1];
        _.vec.items.len -= 1;
        return val;
    }

    /// Zero out the underlying bytes in place.
    pub fn zeroize(*_) {
        zeroizeBytes(_.vec.items);
    }

    /// Consume and return the underlying byte list.
    pub fn intoVec(*_): std.ArrayList(u8) {
        const res = _.vec;
        _.vec = .empty;
        return res;
    }

    /// Return `true` if byte contents match `other`.
    pub fn eql(other: VLBytes): bool {
        return std.mem.eql(u8, _.vec.items, other.vec.items);
    }

    /// Format debug representation: `VLBytes { 0x... }` or `VLBytes { b"" }`.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return formatVlDebug(alloc, "VLBytes", _.vec.items);
    }

    /// Return total TLS serialized length (varint prefix + content bytes).
    pub fn tlsSerializedLen(): usize {
        return vlBytesSerializedLen(_.vec.items);
    }

    /// Serialize to `writer`.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        return vlSerializeSliceTo(alloc, _.vec.items, writer);
    }

    /// Serialize into a newly allocated byte list.
    pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
        return vlSerializeSliceBytes(alloc, _.vec.items);
    }

    /// Deserialize from a `ByteReader`.
    pub static fn tlsDeserialize(alloc: std.mem.Allocator, reader: *ByteReader): TlsResult(VLBytes) {
        const Res = TlsResult(VLBytes);
        switch (vlDeserializeFromReader(alloc, reader)) {
            .ok => |buf| return Res { ok: VLBytes { vec: buf } },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, returning value and remainder.
    pub static fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(VLBytes) {
        const Res = TlsBytesResult(VLBytes);
        const Pair = DecodedPair(VLBytes);
        switch (vlDeserializeFromSlice(alloc, bytes)) {
            .ok => |pair| return Res {
                ok: Pair {
                    value: VLBytes { vec: pair.value },
                    remainder: pair.remainder,
                },
            },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, requiring all bytes to be consumed.
    pub static fn tlsDeserializeExact(alloc: std.mem.Allocator, bytes: []const u8): TlsResult(VLBytes) {
        const Res = TlsResult(VLBytes);
        switch (VLBytes.tlsDeserializeBytes(alloc, bytes)) {
            .ok => |*pair| {
                if (pair.remainder.len != 0) {
                    pair.value.deinit(alloc);
                    return Res { err: TlsError { TrailingData: {} } };
                }
                return Res { ok: pair.value };
            },
            .err => |e| return Res { err: e },
        }
    }
}

// ============================================================================
// VLByteVec
// ============================================================================

/// Variable-length encoded byte vector (compact serde-compatible replacement for `VLBytes`).
pub struct VLByteVec {
    pub vec: std.ArrayList(u8),

    /// Generate a new variable-length byte vector from an owned byte list.
    pub static fn new(vec: std.ArrayList(u8)): VLByteVec {
        return VLByteVec { vec: vec };
    }

    /// Create a new `VLByteVec` by copying `slice`.
    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const u8): !VLByteVec {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, slice);
        return VLByteVec { vec: buf };
    }

    /// Release memory held by this `VLByteVec`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.vec.deinit(alloc);
    }

    /// Get a read-only slice of the underlying bytes.
    pub fn asSlice(): []const u8 {
        return _.vec.items;
    }

    /// Return the byte length.
    pub fn len(): usize {
        return _.vec.items.len;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.vec.items.len == 0;
    }

    /// Push a single byte onto the vector.
    pub fn push(*_, alloc: std.mem.Allocator, value: u8): !void {
        try _.vec.append(alloc, value);
    }

    /// Pop the last byte, or return `null` if empty.
    pub fn pop(*_): u8? {
        if (_.vec.items.len == 0) {
            return null;
        }
        const val = _.vec.items[_.vec.items.len - 1];
        _.vec.items.len -= 1;
        return val;
    }

    /// Zero out the underlying bytes in place.
    pub fn zeroize(*_) {
        zeroizeBytes(_.vec.items);
    }

    /// Consume and return the underlying byte list.
    pub fn intoVec(*_): std.ArrayList(u8) {
        const res = _.vec;
        _.vec = .empty;
        return res;
    }

    /// Return `true` if byte contents match `other`.
    pub fn eql(other: VLByteVec): bool {
        return std.mem.eql(u8, _.vec.items, other.vec.items);
    }

    /// Format debug representation: `VLByteVec { 0x... }` or `VLByteVec { b"" }`.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return formatVlDebug(alloc, "VLByteVec", _.vec.items);
    }

    /// Return total TLS serialized length.
    pub fn tlsSerializedLen(): usize {
        return vlBytesSerializedLen(_.vec.items);
    }

    /// Serialize to `writer`.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        return vlSerializeSliceTo(alloc, _.vec.items, writer);
    }

    /// Serialize into a newly allocated byte list.
    pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
        return vlSerializeSliceBytes(alloc, _.vec.items);
    }

    /// Deserialize from a `ByteReader`.
    pub static fn tlsDeserialize(alloc: std.mem.Allocator, reader: *ByteReader): TlsResult(VLByteVec) {
        const Res = TlsResult(VLByteVec);
        switch (vlDeserializeFromReader(alloc, reader)) {
            .ok => |buf| return Res { ok: VLByteVec { vec: buf } },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, returning value and remainder.
    pub static fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(VLByteVec) {
        const Res = TlsBytesResult(VLByteVec);
        const Pair = DecodedPair(VLByteVec);
        switch (vlDeserializeFromSlice(alloc, bytes)) {
            .ok => |pair| return Res {
                ok: Pair {
                    value: VLByteVec { vec: pair.value },
                    remainder: pair.remainder,
                },
            },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, requiring all bytes to be consumed.
    pub static fn tlsDeserializeExact(alloc: std.mem.Allocator, bytes: []const u8): TlsResult(VLByteVec) {
        const Res = TlsResult(VLByteVec);
        switch (VLByteVec.tlsDeserializeBytes(alloc, bytes)) {
            .ok => |*pair| {
                if (pair.remainder.len != 0) {
                    pair.value.deinit(alloc);
                    return Res { err: TlsError { TrailingData: {} } };
                }
                return Res { ok: pair.value };
            },
            .err => |e| return Res { err: e },
        }
    }
}

// ============================================================================
// VLByteSlice
// ============================================================================

/// Borrowed variable-length byte slice wrapper for zero-copy QUIC/MLS serialization.
pub struct VLByteSlice {
    pub bytes: []const u8,

    /// Wrap a byte slice as a `VLByteSlice`.
    pub static fn new(slice: []const u8): VLByteSlice {
        return VLByteSlice { bytes: slice };
    }

    /// Get the raw byte slice.
    pub fn asSlice(): []const u8 {
        return _.bytes;
    }

    /// Format debug representation: `VLByteSlice { 0x... }` or `VLByteSlice { b"" }`.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return formatVlDebug(alloc, "VLByteSlice", _.bytes);
    }

    /// Return total TLS serialized length.
    pub fn tlsSerializedLen(): usize {
        return vlBytesSerializedLen(_.bytes);
    }

    /// Serialize to `writer`.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        return vlSerializeSliceTo(alloc, _.bytes, writer);
    }

    /// Serialize into a newly allocated byte list.
    pub fn tlsSerializeBytes(alloc: std.mem.Allocator): BytesResult {
        return vlSerializeSliceBytes(alloc, _.bytes);
    }
}

// ============================================================================
// SecretVLBytes & SecretVLByteVec (ZeroizeOnDrop equivalents)
// ============================================================================

/// A wrapper around `VLBytes` that zeroizes its buffer on `deinit()`.
pub struct SecretVLBytes {
    pub inner: VLBytes,

    /// Create a new `SecretVLBytes` from an owned byte list.
    pub static fn new(vec: std.ArrayList(u8)): SecretVLBytes {
        return SecretVLBytes { inner: VLBytes.new(vec) };
    }

    /// Create a new `SecretVLBytes` by copying `slice`.
    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const u8): !SecretVLBytes {
        const inner = try VLBytes.fromSlice(alloc, slice);
        return SecretVLBytes { inner: inner };
    }

    /// Zeroize the secret bytes and free the backing buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.zeroize();
        _.inner.deinit(alloc);
    }

    /// Zeroize the secret bytes in place.
    pub fn zeroize(*_) {
        _.inner.zeroize();
    }

    /// Get a read-only slice of the underlying secret bytes.
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Push a byte onto the secret vector.
    pub fn push(*_, alloc: std.mem.Allocator, value: u8): !void {
        try _.inner.push(alloc, value);
    }

    /// Pop the last byte from the secret vector.
    pub fn pop(*_): u8? {
        return _.inner.pop();
    }

    /// Format debug representation: `SecretVLBytes { 0x... }`.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return formatVlDebug(alloc, "SecretVLBytes", _.inner.asSlice());
    }

    /// Return total TLS serialized length.
    pub fn tlsSerializedLen(): usize {
        return _.inner.tlsSerializedLen();
    }

    /// Serialize to `writer`.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        return _.inner.tlsSerialize(alloc, writer);
    }

    /// Deserialize from a `ByteReader`.
    pub static fn tlsDeserialize(alloc: std.mem.Allocator, reader: *ByteReader): TlsResult(SecretVLBytes) {
        const Res = TlsResult(SecretVLBytes);
        switch (VLBytes.tlsDeserialize(alloc, reader)) {
            .ok => |v| return Res { ok: SecretVLBytes { inner: v } },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, returning value and remainder.
    pub static fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(SecretVLBytes) {
        const Res = TlsBytesResult(SecretVLBytes);
        const Pair = DecodedPair(SecretVLBytes);
        switch (VLBytes.tlsDeserializeBytes(alloc, bytes)) {
            .ok => |pair| return Res {
                ok: Pair {
                    value: SecretVLBytes { inner: pair.value },
                    remainder: pair.remainder,
                },
            },
            .err => |e| return Res { err: e },
        }
    }
}

/// A wrapper around `VLByteVec` that zeroizes its buffer on `deinit()`.
pub struct SecretVLByteVec {
    pub inner: VLByteVec,

    /// Create a new `SecretVLByteVec` from an owned byte list.
    pub static fn new(vec: std.ArrayList(u8)): SecretVLByteVec {
        return SecretVLByteVec { inner: VLByteVec.new(vec) };
    }

    /// Create a new `SecretVLByteVec` by copying `slice`.
    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const u8): !SecretVLByteVec {
        const inner = try VLByteVec.fromSlice(alloc, slice);
        return SecretVLByteVec { inner: inner };
    }

    /// Zeroize the secret bytes and free the backing buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.zeroize();
        _.inner.deinit(alloc);
    }

    /// Zeroize the secret bytes in place.
    pub fn zeroize(*_) {
        _.inner.zeroize();
    }

    /// Get a read-only slice of the underlying secret bytes.
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Push a byte onto the secret vector.
    pub fn push(*_, alloc: std.mem.Allocator, value: u8): !void {
        try _.inner.push(alloc, value);
    }

    /// Pop the last byte from the secret vector.
    pub fn pop(*_): u8? {
        return _.inner.pop();
    }

    /// Format debug representation: `SecretVLByteVec { 0x... }`.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return formatVlDebug(alloc, "SecretVLByteVec", _.inner.asSlice());
    }

    /// Return total TLS serialized length.
    pub fn tlsSerializedLen(): usize {
        return _.inner.tlsSerializedLen();
    }

    /// Serialize to `writer`.
    pub fn tlsSerialize(alloc: std.mem.Allocator, writer: *std.ArrayList(u8)): UsizeResult {
        return _.inner.tlsSerialize(alloc, writer);
    }

    /// Deserialize from a `ByteReader`.
    pub static fn tlsDeserialize(alloc: std.mem.Allocator, reader: *ByteReader): TlsResult(SecretVLByteVec) {
        const Res = TlsResult(SecretVLByteVec);
        switch (VLByteVec.tlsDeserialize(alloc, reader)) {
            .ok => |v| return Res { ok: SecretVLByteVec { inner: v } },
            .err => |e| return Res { err: e },
        }
    }

    /// Deserialize from a byte slice, returning value and remainder.
    pub static fn tlsDeserializeBytes(alloc: std.mem.Allocator, bytes: []const u8): TlsBytesResult(SecretVLByteVec) {
        const Res = TlsBytesResult(SecretVLByteVec);
        const Pair = DecodedPair(SecretVLByteVec);
        switch (VLByteVec.tlsDeserializeBytes(alloc, bytes)) {
            .ok => |pair| return Res {
                ok: Pair {
                    value: SecretVLByteVec { inner: pair.value },
                    remainder: pair.remainder,
                },
            },
            .err => |e| return Res { err: e },
        }
    }
}
