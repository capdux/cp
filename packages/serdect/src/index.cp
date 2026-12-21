// Source: crates.io/serdect@0.4.3 (https://github.com/RustCrypto/formats, Apache-2.0 OR MIT) | Upstream LOC: 593 -> CP LOC: 574 (96.8%)
//
// Constant-time serialization and deserialization helpers for fixed-size byte
// arrays and dynamic byte slices. Uses constant-time hexadecimal encoding
// (`base16ct`) for human-readable formats and raw bytes for binary formats.
//
// Ported 1:1 from `serdect` v0.4.3:
// - `src/lib.rs` (re-exports & module layout)
// - `src/common.rs` (serialize_hex, LengthCheck, visitors)
// - `src/array.rs` (ExactLength, array::serialize_*, array::deserialize_*, HexOrBin<N, UPPERCASE>)
// - `src/slice.rs` (UpperBound, slice::serialize_*, slice::deserialize_*, HexOrBin<UPPERCASE>)

const std = @import("std");
import {
    encodedLen,
    encodeLower,
    encodeUpper,
    decodeMixed,
} from "base16ct";

// ============================================================================
// Errors & Ordering
// ============================================================================

/// Errors returned during constant-time hex/binary serialization or deserialization.
pub const SerdeCtError = error{
    InvalidLength,
    InvalidEncoding,
    BufferTooSmall,
    UnexpectedType,
    OutOfMemory,
};

/// Ordering comparison result mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Securely wipe sensitive bytes from memory (`zeroize::Zeroize`).
pub fn zeroizeBytes(buf: []u8) {
    std.crypto.secureZero(u8, buf);
}

fn cmpByteSlices(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    for (i of 0..min_len) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}

fn hashByteSlice(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (i of 0..bytes.len) {
        h = (h ^ (bytes[i] as u64)) *% 1099511628211;
    }
    return h;
}

// ============================================================================
// Serializer & Deserializer Adapters (Human-Readable Hex vs Binary)
// ============================================================================

/// Built-in allocating serializer supporting both human-readable (hex) and
/// binary (raw bytes) modes. Any custom serializer exposing `isHumanReadable()`,
/// `serializeStr([]const u8)`, and `serializeBytes([]const u8)` is also accepted.
pub struct BufferSerializer {
    alloc: std.mem.Allocator,
    human_readable: bool,
    output: []u8,
    has_output: bool,

    pub static fn init(alloc: std.mem.Allocator, human_readable: bool): BufferSerializer {
        return BufferSerializer {
            alloc: alloc,
            human_readable: human_readable,
            output: &.{},
            has_output: false,
        };
    }

    pub fn isHumanReadable(): bool {
        return _.human_readable;
    }

    pub fn serializeStr(*_, s: []const u8): !void {
        if (_.has_output) {
            unsafe { _.alloc.free(_.output); }
            _.has_output = false;
        }
        const buf = try unsafe { _.alloc.alloc(u8, s.len) };
        @memcpy(buf, s);
        _.output = buf;
        _.has_output = true;
    }

    pub fn serializeBytes(*_, bytes: []const u8): !void {
        if (_.has_output) {
            unsafe { _.alloc.free(_.output); }
            _.has_output = false;
        }
        const buf = try unsafe { _.alloc.alloc(u8, bytes.len) };
        @memcpy(buf, bytes);
        _.output = buf;
        _.has_output = true;
    }

    /// Borrow the serialized output bytes.
    pub fn asSlice(): []const u8 {
        if (!_.has_output) {
            return &.{};
        }
        return _.output;
    }

    /// Take ownership of the serialized buffer; caller must free with `alloc.free`.
    pub fn toOwnedSlice(*_): []u8 {
        if (!_.has_output) {
            return &.{};
        }
        const out = _.output;
        _.output = &.{};
        _.has_output = false;
        return out;
    }

    pub fn deinit(*_) {
        if (_.has_output) {
            unsafe { _.alloc.free(_.output); }
            _.output = &.{};
            _.has_output = false;
        }
    }
}

/// Built-in slice deserializer supporting both human-readable (hex string) and
/// binary (raw bytes) modes. Any custom deserializer exposing `isHumanReadable()`,
/// `deserializeStr()`, and `deserializeBytes()` is also accepted.
pub struct SliceDeserializer {
    input: []const u8,
    human_readable: bool,

    pub static fn init(input: []const u8, human_readable: bool): SliceDeserializer {
        return SliceDeserializer {
            input: input,
            human_readable: human_readable,
        };
    }

    pub fn isHumanReadable(): bool {
        return _.human_readable;
    }

    pub fn deserializeStr(): ![]const u8 {
        if (!_.human_readable) {
            return SerdeCtError.UnexpectedType;
        }
        return _.input;
    }

    pub fn deserializeBytes(): ![]const u8 {
        if (_.human_readable) {
            return SerdeCtError.UnexpectedType;
        }
        return _.input;
    }
}

// ============================================================================
// Common Primitives (mirrors `src/common.rs`)
// ============================================================================

/// Encode `value` into `out` as constant-time lowercase or uppercase hex using `base16ct`.
pub fn encodeHexBuf(comptime UPPERCASE: bool, value: []const u8, out: []u8): ![]const u8 {
    const need = encodedLen(value.len);
    if (out.len < need) {
        return SerdeCtError.BufferTooSmall;
    }
    if (need == 0) {
        return out[0..0];
    }
    const src_mut: []u8 = unsafe { @constCast(value) };
    const written = if (UPPERCASE) encodeUpper(src_mut, out) else encodeLower(src_mut, out);
    if (written != need) {
        return SerdeCtError.InvalidEncoding;
    }
    return out[0..written];
}

/// Serialize `value` as constant-time hex into `serializer` (mirrors `common::serialize_hex`).
/// Uses stack buffer for small payloads (<= 128 bytes) and allocator fallback for larger payloads.
pub fn serializeHex(comptime UPPERCASE: bool, value: []const u8, serializer: anytype): !void {
    const need = encodedLen(value.len);
    if (need <= 256) {
        let stack_buf: [256]u8 = undefined;
        const hex = try encodeHexBuf(UPPERCASE, value, stack_buf[0..need]);
        try serializer.serializeStr(hex);
        zeroizeBytes(stack_buf[0..need]);
        return;
    }
    let dyn_buf = try unsafe { std.heap.page_allocator.alloc(u8, need) };
    defer {
        zeroizeBytes(dyn_buf);
        unsafe { std.heap.page_allocator.free(dyn_buf); }
    }
    const hex = try encodeHexBuf(UPPERCASE, value, dyn_buf);
    try serializer.serializeStr(hex);
}

/// Serialize `value` as lowercase hex if `serializer.isHumanReadable()`, or raw binary otherwise.
pub fn commonSerializeHexLowerOrBin(value: []const u8, serializer: anytype): !void {
    if (serializer.isHumanReadable()) {
        try serializeHex(false, value, serializer);
    } else {
        try serializer.serializeBytes(value);
    }
}

/// Serialize `value` as uppercase hex if `serializer.isHumanReadable()`, or raw binary otherwise.
pub fn commonSerializeHexUpperOrBin(value: []const u8, serializer: anytype): !void {
    if (serializer.isHumanReadable()) {
        try serializeHex(true, value, serializer);
    } else {
        try serializer.serializeBytes(value);
    }
}

/// Length policy for fixed-size arrays (`buffer_length == data_length`).
pub struct ExactLength {
    pub static fn lengthCheck(buffer_length: usize, data_length: usize): bool {
        return buffer_length == data_length;
    }

    pub static fn expecting(buf: []u8, data_type: []const u8, data_length: usize): ![]const u8 {
        return try std.fmt.bufPrint(buf, "{s} of length {d}", .{ data_type, data_length });
    }
}

/// Length policy for variable-length slices (`buffer_length >= data_length`).
pub struct UpperBound {
    pub static fn lengthCheck(buffer_length: usize, data_length: usize): bool {
        return buffer_length >= data_length;
    }

    pub static fn expecting(buf: []u8, data_type: []const u8, data_length: usize): ![]const u8 {
        return try std.fmt.bufPrint(buf, "{s} with a maximum length of {d}", .{ data_type, data_length });
    }
}

/// Constant-time mixed-case hex decode into `buffer` enforcing `LengthPolicy`.
/// Mirrors `StrIntoBufVisitor::visit_str`.
pub fn visitStrIntoBuf(comptime LengthPolicy: type, hex_str: []const u8, buffer: []u8): ![]const u8 {
    if ((hex_str.len & 1) != 0) {
        return SerdeCtError.InvalidLength;
    }
    const decoded_len = hex_str.len / 2;
    if (!LengthPolicy.lengthCheck(buffer.len, decoded_len)) {
        return SerdeCtError.InvalidLength;
    }
    if (decoded_len == 0) {
        return buffer[0..0];
    }
    const res = decodeMixed(hex_str, buffer[0..decoded_len]);
    if (!res.ok || res.len != decoded_len) {
        return SerdeCtError.InvalidEncoding;
    }
    return buffer[0..res.len];
}

/// Copy raw binary bytes into `buffer` enforcing `LengthPolicy`.
/// Mirrors `SliceVisitor::visit_bytes`.
pub fn visitBytesIntoBuf(comptime LengthPolicy: type, raw: []const u8, buffer: []u8): ![]const u8 {
    if (!LengthPolicy.lengthCheck(buffer.len, raw.len)) {
        return SerdeCtError.InvalidLength;
    }
    if (raw.len > 0) {
        @memcpy(buffer[0..raw.len], raw);
    }
    return buffer[0..raw.len];
}

/// Constant-time mixed-case hex decode into a freshly allocated buffer.
/// Mirrors `StrIntoVecVisitor::visit_str`.
pub fn visitStrIntoAlloc(alloc: std.mem.Allocator, hex_str: []const u8): ![]u8 {
    if ((hex_str.len & 1) != 0) {
        return SerdeCtError.InvalidLength;
    }
    const decoded_len = hex_str.len / 2;
    const out = try unsafe { alloc.alloc(u8, decoded_len) };
    errdefer { unsafe { alloc.free(out); } }
    if (decoded_len == 0) {
        return out;
    }
    const res = decodeMixed(hex_str, out);
    if (!res.ok || res.len != decoded_len) {
        zeroizeBytes(out);
        return SerdeCtError.InvalidEncoding;
    }
    return out;
}

// ============================================================================
// Array Serialization Primitives (mirrors `src/array.rs`)
// ============================================================================

/// Serialize a fixed-size byte array (or slice) as lowercase hex (human-readable) or binary.
pub fn arraySerializeHexLowerOrBin(value: []const u8, serializer: anytype): !void {
    try commonSerializeHexLowerOrBin(value, serializer);
}

/// Serialize a fixed-size byte array (or slice) as uppercase hex (human-readable) or binary.
pub fn arraySerializeHexUpperOrBin(value: []const u8, serializer: anytype): !void {
    try commonSerializeHexUpperOrBin(value, serializer);
}

/// Deserialize from hex (human-readable) or binary into `buffer`.
/// Fails with `InvalidLength` if decoded length != `buffer.len`.
pub fn arrayDeserializeHexOrBin(buffer: []u8, deserializer: anytype): ![]const u8 {
    if (deserializer.isHumanReadable()) {
        const s = try deserializer.deserializeStr();
        return try visitStrIntoBuf(ExactLength, s, buffer);
    }
    const b = try deserializer.deserializeBytes();
    return try visitBytesIntoBuf(ExactLength, b, buffer);
}

/// Fixed-size array serializer/deserializer newtype (`serdect::array::HexOrBin<N, UPPERCASE>`).
pub fn ArrayHexOrBin(comptime N: usize, comptime UPPERCASE: bool): type {
    return struct {
        const Self = @This();

        pub bytes: [N]u8,

        /// Zero-initialized array (`Default`).
        pub static fn default(): Self {
            return Self { bytes: [0; N] };
        }

        /// Construct from `[N]u8` (`From<[u8; N]>`).
        pub static fn from(data: [N]u8): Self {
            return Self { bytes: data };
        }

        /// Construct from a slice of exact length `N`.
        pub static fn fromSlice(data: []const u8): !Self {
            if (data.len != N) {
                return SerdeCtError.InvalidLength;
            }
            let out: [N]u8 = undefined;
            if (N > 0) {
                @memcpy(out[0..N], data);
            }
            return Self { bytes: out };
        }

        /// Borrow underlying byte slice (`AsRef<[u8]>`).
        pub fn asRef(): []const u8 {
            return _.bytes[0..N];
        }

        /// Consume into `[N]u8` (`Into<[u8; N]>`).
        pub fn intoArray(): [N]u8 {
            return _.bytes;
        }

        pub fn eql(other: Self): bool {
            return std.mem.eql(u8, _.bytes[0..N], other.bytes[0..N]);
        }

        pub fn cmp(other: Self): Ordering {
            return cmpByteSlices(_.bytes[0..N], other.bytes[0..N]);
        }

        pub fn hash(): u64 {
            return hashByteSlice(_.bytes[0..N]);
        }

        /// Securely zeroize the internal byte array (`Zeroize`).
        pub fn zeroize(*_) {
            zeroizeBytes(_.bytes[0..N]);
        }

        /// Serialize as hex (lowercase/uppercase per `UPPERCASE`) or binary (`Serialize`).
        pub fn serialize(serializer: anytype): !void {
            if (UPPERCASE) {
                try arraySerializeHexUpperOrBin(_.bytes[0..N], serializer);
            } else {
                try arraySerializeHexLowerOrBin(_.bytes[0..N], serializer);
            }
        }

        /// Deserialize from hex or binary (`Deserialize`).
        pub static fn deserialize(deserializer: anytype): !Self {
            let buffer: [N]u8 = [0; N];
            * = try arrayDeserializeHexOrBin(buffer[0..N], deserializer);
            return Self { bytes: buffer };
        }
    };
}

/// Array `HexOrBin` using lowercase hex (`serdect::array::HexLowerOrBin<N>`).
pub fn ArrayHexLowerOrBin(comptime N: usize): type {
    return ArrayHexOrBin(N, false);
}

/// Array `HexOrBin` using uppercase hex (`serdect::array::HexUpperOrBin<N>`).
pub fn ArrayHexUpperOrBin(comptime N: usize): type {
    return ArrayHexOrBin(N, true);
}

// ============================================================================
// Slice Serialization Primitives (mirrors `src/slice.rs`)
// ============================================================================

/// Serialize a byte slice as lowercase hex (human-readable) or binary.
pub fn sliceSerializeHexLowerOrBin(value: []const u8, serializer: anytype): !void {
    try commonSerializeHexLowerOrBin(value, serializer);
}

/// Serialize a byte slice as uppercase hex (human-readable) or binary.
pub fn sliceSerializeHexUpperOrBin(value: []const u8, serializer: anytype): !void {
    try commonSerializeHexUpperOrBin(value, serializer);
}

/// Deserialize from hex (human-readable) or binary into `buffer`.
/// Succeeds if decoded length <= `buffer.len`; returns the populated prefix slice.
pub fn sliceDeserializeHexOrBin(buffer: []u8, deserializer: anytype): ![]const u8 {
    if (deserializer.isHumanReadable()) {
        const s = try deserializer.deserializeStr();
        return try visitStrIntoBuf(UpperBound, s, buffer);
    }
    const b = try deserializer.deserializeBytes();
    return try visitBytesIntoBuf(UpperBound, b, buffer);
}

/// Deserialize from hex (human-readable) or binary into a newly allocated byte slice.
/// Mirrors `serdect::slice::deserialize_hex_or_bin_vec`.
pub fn sliceDeserializeHexOrBinVec(alloc: std.mem.Allocator, deserializer: anytype): ![]u8 {
    if (deserializer.isHumanReadable()) {
        const s = try deserializer.deserializeStr();
        return try visitStrIntoAlloc(alloc, s);
    }
    const b = try deserializer.deserializeBytes();
    const out = try unsafe { alloc.alloc(u8, b.len) };
    if (b.len > 0) {
        @memcpy(out, b);
    }
    return out;
}

/// Owned byte-buffer serializer/deserializer newtype (`serdect::slice::HexOrBin<UPPERCASE>`).
pub fn SliceHexOrBin(comptime UPPERCASE: bool): type {
    return struct {
        const Self = @This();

        pub bytes: []u8,
        alloc: std.mem.Allocator,
        owned: bool,

        /// Empty default buffer (`Default`).
        pub static fn default(alloc: std.mem.Allocator): Self {
            return Self { bytes: &.{}, alloc: alloc, owned: false };
        }

        /// Copy from a byte slice (`From<&[u8]>`).
        pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): !Self {
            if (data.len == 0) {
                return Self.default(alloc);
            }
            const buf = try unsafe { alloc.alloc(u8, data.len) };
            @memcpy(buf, data);
            return Self { bytes: buf, alloc: alloc, owned: true };
        }

        /// Wrap an already-allocated owned slice (`From<Vec<u8>>`).
        pub static fn fromOwned(alloc: std.mem.Allocator, data: []u8): Self {
            return Self { bytes: data, alloc: alloc, owned: data.len > 0 };
        }

        /// Borrow as byte slice (`AsRef<[u8]>`).
        pub fn asRef(): []const u8 {
            return _.bytes;
        }

        pub fn len(): usize { return _.bytes.len; }
        pub fn isEmpty(): bool { return _.bytes.len == 0; }

        /// Release ownership of the underlying slice (`Into<Vec<u8>>`).
        pub fn intoOwned(*_): []u8 {
            const out = _.bytes;
            _.bytes = &.{};
            _.owned = false;
            return out;
        }

        pub fn eql(other: Self): bool {
            return std.mem.eql(u8, _.bytes, other.bytes);
        }

        pub fn cmp(other: Self): Ordering {
            return cmpByteSlices(_.bytes, other.bytes);
        }

        pub fn hash(): u64 {
            return hashByteSlice(_.bytes);
        }

        /// Securely zeroize the internal bytes (`Zeroize`).
        pub fn zeroize(*_) {
            zeroizeBytes(_.bytes);
        }

        /// Zeroize and free the internal buffer.
        pub fn deinit(*_) {
            if (_.owned) {
                zeroizeBytes(_.bytes);
                unsafe { _.alloc.free(_.bytes); }
                _.bytes = &.{};
                _.owned = false;
            }
        }

        /// Serialize as hex (lowercase/uppercase per `UPPERCASE`) or binary (`Serialize`).
        pub fn serialize(serializer: anytype): !void {
            if (UPPERCASE) {
                try sliceSerializeHexUpperOrBin(_.bytes, serializer);
            } else {
                try sliceSerializeHexLowerOrBin(_.bytes, serializer);
            }
        }

        /// Deserialize from hex or binary into an owned `SliceHexOrBin` (`Deserialize`).
        pub static fn deserialize(alloc: std.mem.Allocator, deserializer: anytype): !Self {
            const data = try sliceDeserializeHexOrBinVec(alloc, deserializer);
            return Self.fromOwned(alloc, data);
        }
    };
}

/// Slice `HexOrBin` using lowercase hex (`serdect::slice::HexLowerOrBin`).
pub const SliceHexLowerOrBin = SliceHexOrBin(false);

/// Slice `HexOrBin` using uppercase hex (`serdect::slice::HexUpperOrBin`).
pub const SliceHexUpperOrBin = SliceHexOrBin(true);

// ============================================================================
// Module Namespaces (mirrors `serdect::array` & `serdect::slice`)
// ============================================================================

const _ThisMod = @This();

pub const array = struct {
    pub const serializeHexLowerOrBin = _ThisMod.arraySerializeHexLowerOrBin;
    pub const serializeHexUpperOrBin = _ThisMod.arraySerializeHexUpperOrBin;
    pub const deserializeHexOrBin = _ThisMod.arrayDeserializeHexOrBin;
    pub const HexOrBin = _ThisMod.ArrayHexOrBin;
    pub const HexLowerOrBin = _ThisMod.ArrayHexLowerOrBin;
    pub const HexUpperOrBin = _ThisMod.ArrayHexUpperOrBin;
};

pub const slice = struct {
    pub const serializeHexLowerOrBin = _ThisMod.sliceSerializeHexLowerOrBin;
    pub const serializeHexUpperOrBin = _ThisMod.sliceSerializeHexUpperOrBin;
    pub const deserializeHexOrBin = _ThisMod.sliceDeserializeHexOrBin;
    pub const deserializeHexOrBinVec = _ThisMod.sliceDeserializeHexOrBinVec;
    pub const HexOrBin = _ThisMod.SliceHexOrBin;
    pub const HexLowerOrBin = _ThisMod.SliceHexLowerOrBin;
    pub const HexUpperOrBin = _ThisMod.SliceHexUpperOrBin;
};
