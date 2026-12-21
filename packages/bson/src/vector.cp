// MongoDB BSON Binary Vector (subtype 9) high-level API and vector similarity math.
// Mirrors the Vector extensions in upstream `bson@7.3.4/src/binary.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import {
    BSON_BINARY_SUBTYPE_VECTOR,
    BSON_VECTOR_TYPE_INT8,
    BSON_VECTOR_TYPE_FLOAT32,
    BSON_VECTOR_TYPE_PACKED_BIT,
} from "./constants.cp";
import { Binary } from "./binary.cp";

pub const VectorDType = enum(u8) {
    int8 = BSON_VECTOR_TYPE_INT8,
    float32 = BSON_VECTOR_TYPE_FLOAT32,
    packed_bit = BSON_VECTOR_TYPE_PACKED_BIT,

    pub static fn fromByte(b: u8): VectorDType? {
        return switch (b) {
            BSON_VECTOR_TYPE_INT8 => .int8,
            BSON_VECTOR_TYPE_FLOAT32 => .float32,
            BSON_VECTOR_TYPE_PACKED_BIT => .packed_bit,
            else => null,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .int8 => "int8",
            .float32 => "float32",
            .packed_bit => "packed_bit",
        };
    }
};

/// Metadata header of a BSON Binary Vector (subtype 9).
pub struct VectorHeader {
    pub dtype: VectorDType,
    pub padding: u8,
    pub element_count: usize,
}

/// Inspect and validate a BSON Binary Vector header without decoding its elements.
pub fn inspectVectorBinary(bin: Binary): !VectorHeader {
    if (bin.sub_type != BSON_BINARY_SUBTYPE_VECTOR) return BSONError.InvalidVector;
    const data = bin.value();
    if (data.len < 2) return BSONError.InvalidVector;
    const dtype = VectorDType.fromByte(data[0]) orelse return BSONError.InvalidVector;
    const padding = data[1];
    const body_len = data.len - 2;

    switch (dtype) {
        .float32 => {
            if (padding != 0 or body_len % 4 != 0) return BSONError.InvalidVector;
            return VectorHeader { dtype: dtype, padding: 0, element_count: body_len / 4 };
        },
        .int8 => {
            if (padding != 0) return BSONError.InvalidVector;
            return VectorHeader { dtype: dtype, padding: 0, element_count: body_len };
        },
        .packed_bit => {
            if (padding > 7) return BSONError.InvalidVector;
            if (body_len == 0 and padding != 0) return BSONError.InvalidVector;
            if (body_len > 0 and padding > 0) {
                const mask: u8 = (@as(u8, 1) << @as(u3, @intCast(padding))) - 1;
                if ((data[data.len - 1] & mask) != 0) return BSONError.InvalidVector;
            }
            const bit_count = body_len * 8 - @as(usize, padding);
            return VectorHeader { dtype: dtype, padding: padding, element_count: bit_count };
        },
    }
}

/// Compute dot product of two float32 vectors (returns error if lengths differ).
pub fn float32DotProduct(a: []const f32, b: []const f32): !f64 {
    if (a.len != b.len) return BSONError.InvalidVector;
    let sum: f64 = 0.0;
    for (i of 0..a.len) {
        sum += @as(f64, a[i]) * @as(f64, b[i]);
    }
    return sum;
}

/// Compute squared Euclidean (L2^2) distance between two float32 vectors.
pub fn float32L2Squared(a: []const f32, b: []const f32): !f64 {
    if (a.len != b.len) return BSONError.InvalidVector;
    let sum: f64 = 0.0;
    for (i of 0..a.len) {
        const diff = @as(f64, a[i]) - @as(f64, b[i]);
        sum += diff * diff;
    }
    return sum;
}

/// Compute cosine similarity between two float32 vectors (`[-1.0, 1.0]`).
pub fn float32CosineSimilarity(a: []const f32, b: []const f32): !f64 {
    if (a.len != b.len) return BSONError.InvalidVector;
    let dot: f64 = 0.0;
    let norm_a: f64 = 0.0;
    let norm_b: f64 = 0.0;
    for (i of 0..a.len) {
        const va = @as(f64, a[i]);
        const vb = @as(f64, b[i]);
        dot += va * vb;
        norm_a += va * va;
        norm_b += vb * vb;
    }
    const denom = @sqrt(norm_a) * @sqrt(norm_b);
    if (denom == 0.0) return 0.0;
    return dot / denom;
}

/// L2-normalize a float32 vector into a newly allocated unit vector.
pub fn float32Normalize(alloc: std.mem.Allocator, v: []const f32): ![]f32 {
    let norm_sq: f64 = 0.0;
    for (x of v) norm_sq += @as(f64, x) * @as(f64, x);
    const norm = @sqrt(norm_sq);
    let out = try unsafe { alloc.alloc(f32, v.len) };
    if (norm == 0.0) {
        @memset(out, 0.0);
        return out;
    }
    for (i of 0..v.len) {
        out[i] = @floatCast(@as(f64, v[i]) / norm);
    }
    return out;
}

/// Compute dot product of two int8 quantized vectors.
pub fn int8DotProduct(a: []const i8, b: []const i8): !i64 {
    if (a.len != b.len) return BSONError.InvalidVector;
    let sum: i64 = 0;
    for (i of 0..a.len) {
        sum += @as(i64, a[i]) * @as(i64, b[i]);
    }
    return sum;
}

/// Compute squared Euclidean distance between two int8 quantized vectors.
pub fn int8L2Squared(a: []const i8, b: []const i8): !i64 {
    if (a.len != b.len) return BSONError.InvalidVector;
    let sum: i64 = 0;
    for (i of 0..a.len) {
        const diff = @as(i64, a[i]) - @as(i64, b[i]);
        sum += diff * diff;
    }
    return sum;
}

/// Decode a BSON PackedBit vector (subtype 9, type 0x10) into a slice of booleans (MSB-first per byte).
pub fn decodePackedBitVector(alloc: std.mem.Allocator, bin: Binary): ![]bool {
    const hdr = try inspectVectorBinary(bin);
    if (hdr.dtype != .packed_bit) return BSONError.InvalidVector;
    const data = bin.value()[2..];
    let bits = try unsafe { alloc.alloc(bool, hdr.element_count) };
    for (i of 0..hdr.element_count) {
        const byte_idx = i / 8;
        const bit_shift: u3 = @intCast(7 - (i % 8));
        bits[i] = ((data[byte_idx] >> bit_shift) & 1) == 1;
    }
    return bits;
}

/// Encode a boolean slice into a BSON PackedBit vector (MSB-first, zero-padded trailing bits).
pub fn encodePackedBitVector(alloc: std.mem.Allocator, bits: []const bool): !Binary {
    if (bits.len == 0) {
        return try Binary.fromPackedBits(alloc, &.{}, 0);
    }
    const byte_len = (bits.len + 7) / 8;
    const padding: u8 = @intCast((byte_len * 8) - bits.len);
    let packed_buf = try unsafe { alloc.alloc(u8, byte_len) };
    defer { unsafe { alloc.free(packed_buf); } }
    @memset(packed_buf, 0);
    for (i of 0..bits.len) {
        if (bits[i]) {
            const byte_idx = i / 8;
            const bit_shift: u3 = @intCast(7 - (i % 8));
            packed_buf[byte_idx] |= (@as(u8, 1) << bit_shift);
        }
    }
    return try Binary.fromPackedBits(alloc, packed_buf, padding);
}

/// Compute Hamming distance between two BSON PackedBit vectors of equal bit length.
pub fn packedBitHammingDistance(a: Binary, b: Binary): !usize {
    const ha = try inspectVectorBinary(a);
    const hb = try inspectVectorBinary(b);
    if (ha.dtype != .packed_bit or hb.dtype != .packed_bit) return BSONError.InvalidVector;
    if (ha.element_count != hb.element_count) return BSONError.InvalidVector;
    const da = a.value()[2..];
    const db = b.value()[2..];
    let dist: usize = 0;
    for (i of 0..da.len) {
        dist += @popCount(da[i] ^ db[i]);
    }
    return dist;
}
