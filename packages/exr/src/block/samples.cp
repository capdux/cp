// OpenEXR Sample types, conversions, and typed sample slice helpers.
// Ported from crates.io/exr@1.74.3 `src/block/samples.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { F16, f16BitsToF32, f32ToF16Bits } from "../math.cp";
import { SliceReader, BufferWriter } from "../io.cp";
import { SampleType } from "../meta/attribute.cp";

/// A single dynamically-typed OpenEXR pixel sample (`F16`, `F32`, or `U32`).
pub union(enum) Sample {
    f16_val: F16,
    f32_val: f32,
    u32_val: u32,

    /// Construct a `Sample` from an `F16`.
    pub static fn fromF16(v: F16): Sample {
        return Sample { f16_val: v };
    }

    /// Construct a `Sample` from an `f32`.
    pub static fn fromF32(v: f32): Sample {
        return Sample { f32_val: v };
    }

    /// Construct a `Sample` from a `u32`.
    pub static fn fromU32(v: u32): Sample {
        return Sample { u32_val: v };
    }

    /// Construct a zero sample of the specified `SampleType`.
    pub static fn zero(sample_type: SampleType): Sample {
        return switch (sample_type) {
            .f16 => Sample { f16_val: F16.ZERO },
            .f32 => Sample { f32_val: 0.0 },
            .u32 => Sample { u32_val: 0 },
        };
    }

    /// Construct a one (`1.0` / `1`) sample of the specified `SampleType`.
    pub static fn one(sample_type: SampleType): Sample {
        return switch (sample_type) {
            .f16 => Sample { f16_val: F16.ONE },
            .f32 => Sample { f32_val: 1.0 },
            .u32 => Sample { u32_val: 1 },
        };
    }

    /// Return the `SampleType` tag of this sample.
    pub fn sampleType(): SampleType {
        return switch (_) {
            .f16_val => .f16,
            .f32_val => .f32,
            .u32_val => .u32,
        };
    }

    /// Convert this sample to `F16` (clamping `u32` / rounding `f32`).
    pub fn toF16(): F16 {
        return switch (_) {
            .f16_val => |v| v,
            .f32_val => |v| F16.fromF32(v),
            .u32_val => |v| F16.fromF32(v as f32),
        };
    }

    /// Convert this sample to `f32`.
    pub fn toF32(): f32 {
        return switch (_) {
            .f16_val => |v| v.toF32(),
            .f32_val => |v| v,
            .u32_val => |v| v as f32,
        };
    }

    /// Convert this sample to `u32` (clamping negative floats to `0`).
    pub fn toU32(): u32 {
        return switch (_) {
            .f16_val => |v| f32ToU32Clamped(v.toF32()),
            .f32_val => |v| f32ToU32Clamped(v),
            .u32_val => |v| v,
        };
    }

    /// Convert this sample to the requested `target_type`.
    pub fn convertTo(target_type: SampleType): Sample {
        return switch (target_type) {
            .f16 => Sample.fromF16(_.toF16()),
            .f32 => Sample.fromF32(_.toF32()),
            .u32 => Sample.fromU32(_.toU32()),
        };
    }

    /// Returns `true` if this sample is zero (`0`, `+0.0`, or `-0.0`).
    pub fn isZero(): bool {
        return switch (_) {
            .f16_val => |v| (v.bits & 0x7FFF) == 0,
            .f32_val => |v| v == 0.0,
            .u32_val => |v| v == 0,
        };
    }

    /// Returns `true` if this sample is NaN.
    pub fn isNan(): bool {
        return switch (_) {
            .f16_val => |v| v.isNan(),
            .f32_val => |v| std.math.isNan(v),
            .u32_val => false,
        };
    }

    /// Bitwise equality comparison.
    pub fn eql(other: Sample): bool {
        return switch (_) {
            .f16_val => |a| switch (other) {
                .f16_val => |b| a.bitsEql(b),
                else => false,
            },
            .f32_val => |a| switch (other) {
                .f32_val => |b| @as(u32, @bitCast(a)) == @as(u32, @bitCast(b)),
                else => false,
            },
            .u32_val => |a| switch (other) {
                .u32_val => |b| a == b,
                else => false,
            },
        };
    }

    /// Read a single little-endian sample of `sample_type` from `reader`.
    pub static fn readLe(reader: *SliceReader, sample_type: SampleType): Sample ! ExrError {
        return switch (sample_type) {
            .f16 => Sample.fromF16(reader.readF16Le() catch |e| return e),
            .f32 => Sample.fromF32(reader.readF32Le() catch |e| return e),
            .u32 => Sample.fromU32(reader.readU32Le() catch |e| return e),
        };
    }

    /// Write this sample in little-endian format to `writer`.
    pub fn writeLe(writer: *BufferWriter): void ! ExrError {
        return switch (_) {
            .f16_val => |v| writer.writeF16Le(v),
            .f32_val => |v| writer.writeF32Le(v),
            .u32_val => |v| writer.writeU32Le(v),
        };
    }
}

fn f32ToU32Clamped(v: f32): u32 {
    if (!std.math.isFinite(v) || v <= 0.0) return 0;
    if (v >= 4294967040.0) return std.math.maxInt(u32);
    return v as u32;
}

/// Read `count` little-endian samples of `src_type` from `src_bytes` and store them as `f32` in `dst`.
pub fn readSamplesIntoF32(
    src_bytes: []const u8,
    src_type: SampleType,
    dst: []f32,
): void ! ExrError {
    const elem_size = src_type.bytesPerSample();
    if (src_bytes.len < dst.len * elem_size) return ExrError.UnexpectedEof;

    let i: usize = 0;
    switch (src_type) {
        .f16 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u16, src_bytes[i * 2 .. i * 2 + 2][0..2], .little);
                dst[i] = f16BitsToF32(bits);
            }
        },
        .f32 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
                dst[i] = @bitCast(bits);
            }
        },
        .u32 => {
            while (i < dst.len) : (i += 1) {
                const val = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
                dst[i] = val as f32;
            }
        },
    }
}

/// Read `count` little-endian samples of `src_type` from `src_bytes` and store them as `F16` in `dst`.
pub fn readSamplesIntoF16(
    src_bytes: []const u8,
    src_type: SampleType,
    dst: []F16,
): void ! ExrError {
    const elem_size = src_type.bytesPerSample();
    if (src_bytes.len < dst.len * elem_size) return ExrError.UnexpectedEof;

    let i: usize = 0;
    switch (src_type) {
        .f16 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u16, src_bytes[i * 2 .. i * 2 + 2][0..2], .little);
                dst[i] = F16.fromBits(bits);
            }
        },
        .f32 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
                const fv: f32 = @bitCast(bits);
                dst[i] = F16.fromF32(fv);
            }
        },
        .u32 => {
            while (i < dst.len) : (i += 1) {
                const val = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
                dst[i] = F16.fromF32(val as f32);
            }
        },
    }
}

/// Read `count` little-endian samples of `src_type` from `src_bytes` and store them as `u32` in `dst`.
pub fn readSamplesIntoU32(
    src_bytes: []const u8,
    src_type: SampleType,
    dst: []u32,
): void ! ExrError {
    const elem_size = src_type.bytesPerSample();
    if (src_bytes.len < dst.len * elem_size) return ExrError.UnexpectedEof;

    let i: usize = 0;
    switch (src_type) {
        .f16 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u16, src_bytes[i * 2 .. i * 2 + 2][0..2], .little);
                dst[i] = f32ToU32Clamped(f16BitsToF32(bits));
            }
        },
        .f32 => {
            while (i < dst.len) : (i += 1) {
                const bits = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
                const fv: f32 = @bitCast(bits);
                dst[i] = f32ToU32Clamped(fv);
            }
        },
        .u32 => {
            while (i < dst.len) : (i += 1) {
                dst[i] = std.mem.readInt(u32, src_bytes[i * 4 .. i * 4 + 4][0..4], .little);
            }
        },
    }
}

/// Write `f32` samples into `dst_bytes` encoded as `dst_type` in little-endian order.
pub fn writeF32SamplesAs(
    src: []const f32,
    dst_type: SampleType,
    dst_bytes: []u8,
): void ! ExrError {
    const elem_size = dst_type.bytesPerSample();
    if (dst_bytes.len < src.len * elem_size) return ExrError.Invalid;

    let i: usize = 0;
    switch (dst_type) {
        .f16 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u16, dst_bytes[i * 2 .. i * 2 + 2][0..2], f32ToF16Bits(src[i]), .little);
            }
        },
        .f32 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], @bitCast(src[i]), .little);
            }
        },
        .u32 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], f32ToU32Clamped(src[i]), .little);
            }
        },
    }
}

/// Write `F16` samples into `dst_bytes` encoded as `dst_type` in little-endian order.
pub fn writeF16SamplesAs(
    src: []const F16,
    dst_type: SampleType,
    dst_bytes: []u8,
): void ! ExrError {
    const elem_size = dst_type.bytesPerSample();
    if (dst_bytes.len < src.len * elem_size) return ExrError.Invalid;

    let i: usize = 0;
    switch (dst_type) {
        .f16 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u16, dst_bytes[i * 2 .. i * 2 + 2][0..2], src[i].bits, .little);
            }
        },
        .f32 => {
            while (i < src.len) : (i += 1) {
                const fv = src[i].toF32();
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], @bitCast(fv), .little);
            }
        },
        .u32 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], f32ToU32Clamped(src[i].toF32()), .little);
            }
        },
    }
}

/// Write `u32` samples into `dst_bytes` encoded as `dst_type` in little-endian order.
pub fn writeU32SamplesAs(
    src: []const u32,
    dst_type: SampleType,
    dst_bytes: []u8,
): void ! ExrError {
    const elem_size = dst_type.bytesPerSample();
    if (dst_bytes.len < src.len * elem_size) return ExrError.Invalid;

    let i: usize = 0;
    switch (dst_type) {
        .f16 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u16, dst_bytes[i * 2 .. i * 2 + 2][0..2], f32ToF16Bits(src[i] as f32), .little);
            }
        },
        .f32 => {
            while (i < src.len) : (i += 1) {
                const fv: f32 = src[i] as f32;
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], @bitCast(fv), .little);
            }
        },
        .u32 => {
            while (i < src.len) : (i += 1) {
                std.mem.writeInt(u32, dst_bytes[i * 4 .. i * 4 + 4][0..4], src[i], .little);
            }
        },
    }
}
