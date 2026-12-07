// Endianness-aware integer and floating-point byte serializers.
// Mirrors crates.io/cookie-factory@0.3.3 `src/bytes.rs` (36 serializers: be_*, le_*, ne_*).
const std = @import("std");
const builtin = @import("builtin");
import { GenError } from "./io_compat.cp";

const NATIVE_ENDIAN: std.builtin.Endian = builtin.cpu.arch.endian();

// ============================================================================
// Big-Endian Serializers (be_*)
// ============================================================================

/// Big-endian `u8` serializer.
pub struct BeU8Ser {
    value: u8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [_.value];
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u8` in big-endian byte order.
pub fn beU8(i: u8): BeU8Ser {
    return BeU8Ser { value: i };
}

/// Big-endian `u16` serializer.
pub struct BeU16Ser {
    value: u16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u16` in big-endian byte order.
pub fn beU16(i: u16): BeU16Ser {
    return BeU16Ser { value: i };
}

/// Big-endian 24-bit unsigned integer (`u24` stored in `u32`) serializer.
pub struct BeU24Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [3]u8 = [
            @as(u8, @truncate(_.value >> 16)),
            @as(u8, @truncate(_.value >> 8)),
            @as(u8, @truncate(_.value)),
        ];
        try ctx.writeAll(&bytes);
    }
}

/// Writes the lower 24 bits of a `u32` in big-endian byte order.
pub fn beU24(i: u32): BeU24Ser {
    return BeU24Ser { value: i };
}

/// Big-endian `u32` serializer.
pub struct BeU32Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u32` in big-endian byte order.
pub fn beU32(i: u32): BeU32Ser {
    return BeU32Ser { value: i };
}

/// Big-endian `u64` serializer.
pub struct BeU64Ser {
    value: u64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u64` in big-endian byte order.
pub fn beU64(i: u64): BeU64Ser {
    return BeU64Ser { value: i };
}

/// Big-endian `i8` serializer.
pub struct BeI8Ser {
    value: i8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [@as(u8, @bitCast(_.value))];
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i8` in big-endian byte order.
pub fn beI8(i: i8): BeI8Ser {
    return BeI8Ser { value: i };
}

/// Big-endian `i16` serializer.
pub struct BeI16Ser {
    value: i16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(i16, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i16` in big-endian byte order.
pub fn beI16(i: i16): BeI16Ser {
    return BeI16Ser { value: i };
}

/// Big-endian 24-bit signed integer (`i24` stored in `i32`) serializer.
pub struct BeI24Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        const u: u32 = @bitCast(_.value);
        const bytes: [3]u8 = [
            @as(u8, @truncate(u >> 16)),
            @as(u8, @truncate(u >> 8)),
            @as(u8, @truncate(u)),
        ];
        try ctx.writeAll(&bytes);
    }
}

/// Writes the lower 24 bits of an `i32` in big-endian byte order.
pub fn beI24(i: i32): BeI24Ser {
    return BeI24Ser { value: i };
}

/// Big-endian `i32` serializer.
pub struct BeI32Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(i32, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i32` in big-endian byte order.
pub fn beI32(i: i32): BeI32Ser {
    return BeI32Ser { value: i };
}

/// Big-endian `i64` serializer.
pub struct BeI64Ser {
    value: i64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(i64, &bytes, _.value, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i64` in big-endian byte order.
pub fn beI64(i: i64): BeI64Ser {
    return BeI64Ser { value: i };
}

/// Big-endian IEEE-754 `f32` serializer.
pub struct BeF32Ser {
    value: f32,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u32 = @bitCast(_.value);
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, bits, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f32` in big-endian IEEE-754 byte order.
pub fn beF32(i: f32): BeF32Ser {
    return BeF32Ser { value: i };
}

/// Big-endian IEEE-754 `f64` serializer.
pub struct BeF64Ser {
    value: f64,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u64 = @bitCast(_.value);
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, bits, .big);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f64` in big-endian IEEE-754 byte order.
pub fn beF64(i: f64): BeF64Ser {
    return BeF64Ser { value: i };
}

// ============================================================================
// Little-Endian Serializers (le_*)
// ============================================================================

/// Little-endian `u8` serializer.
pub struct LeU8Ser {
    value: u8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [_.value];
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u8` in little-endian byte order.
pub fn leU8(i: u8): LeU8Ser {
    return LeU8Ser { value: i };
}

/// Little-endian `u16` serializer.
pub struct LeU16Ser {
    value: u16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u16` in little-endian byte order.
pub fn leU16(i: u16): LeU16Ser {
    return LeU16Ser { value: i };
}

/// Little-endian 24-bit unsigned integer (`u24` stored in `u32`) serializer.
pub struct LeU24Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [3]u8 = [
            @as(u8, @truncate(_.value)),
            @as(u8, @truncate(_.value >> 8)),
            @as(u8, @truncate(_.value >> 16)),
        ];
        try ctx.writeAll(&bytes);
    }
}

/// Writes the lower 24 bits of a `u32` in little-endian byte order.
pub fn leU24(i: u32): LeU24Ser {
    return LeU24Ser { value: i };
}

/// Little-endian `u32` serializer.
pub struct LeU32Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u32` in little-endian byte order.
pub fn leU32(i: u32): LeU32Ser {
    return LeU32Ser { value: i };
}

/// Little-endian `u64` serializer.
pub struct LeU64Ser {
    value: u64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u64` in little-endian byte order.
pub fn leU64(i: u64): LeU64Ser {
    return LeU64Ser { value: i };
}

/// Little-endian `i8` serializer.
pub struct LeI8Ser {
    value: i8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [@as(u8, @bitCast(_.value))];
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i8` in little-endian byte order.
pub fn leI8(i: i8): LeI8Ser {
    return LeI8Ser { value: i };
}

/// Little-endian `i16` serializer.
pub struct LeI16Ser {
    value: i16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(i16, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i16` in little-endian byte order.
pub fn leI16(i: i16): LeI16Ser {
    return LeI16Ser { value: i };
}

/// Little-endian 24-bit signed integer (`i24` stored in `i32`) serializer.
pub struct LeI24Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        const u: u32 = @bitCast(_.value);
        const bytes: [3]u8 = [
            @as(u8, @truncate(u)),
            @as(u8, @truncate(u >> 8)),
            @as(u8, @truncate(u >> 16)),
        ];
        try ctx.writeAll(&bytes);
    }
}

/// Writes the lower 24 bits of an `i32` in little-endian byte order.
pub fn leI24(i: i32): LeI24Ser {
    return LeI24Ser { value: i };
}

/// Little-endian `i32` serializer.
pub struct LeI32Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(i32, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i32` in little-endian byte order.
pub fn leI32(i: i32): LeI32Ser {
    return LeI32Ser { value: i };
}

/// Little-endian `i64` serializer.
pub struct LeI64Ser {
    value: i64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(i64, &bytes, _.value, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i64` in little-endian byte order.
pub fn leI64(i: i64): LeI64Ser {
    return LeI64Ser { value: i };
}

/// Little-endian IEEE-754 `f32` serializer.
pub struct LeF32Ser {
    value: f32,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u32 = @bitCast(_.value);
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, bits, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f32` in little-endian IEEE-754 byte order.
pub fn leF32(i: f32): LeF32Ser {
    return LeF32Ser { value: i };
}

/// Little-endian IEEE-754 `f64` serializer.
pub struct LeF64Ser {
    value: f64,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u64 = @bitCast(_.value);
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, bits, .little);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f64` in little-endian IEEE-754 byte order.
pub fn leF64(i: f64): LeF64Ser {
    return LeF64Ser { value: i };
}

// ============================================================================
// Native-Endian Serializers (ne_*)
// ============================================================================

/// Native-endian `u8` serializer.
pub struct NeU8Ser {
    value: u8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [_.value];
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u8` in native-endian byte order.
pub fn neU8(i: u8): NeU8Ser {
    return NeU8Ser { value: i };
}

/// Native-endian `u16` serializer.
pub struct NeU16Ser {
    value: u16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u16` in native-endian byte order.
pub fn neU16(i: u16): NeU16Ser {
    return NeU16Ser { value: i };
}

/// Native-endian 24-bit unsigned integer (`u24` stored in `u32`) serializer.
pub struct NeU24Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        if (NATIVE_ENDIAN == .big) {
            try beU24(_.value).apply(ctx);
        } else {
            try leU24(_.value).apply(ctx);
        }
    }
}

/// Writes the lower 24 bits of a `u32` in native-endian byte order.
pub fn neU24(i: u32): NeU24Ser {
    return NeU24Ser { value: i };
}

/// Native-endian `u32` serializer.
pub struct NeU32Ser {
    value: u32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u32` in native-endian byte order.
pub fn neU32(i: u32): NeU32Ser {
    return NeU32Ser { value: i };
}

/// Native-endian `u64` serializer.
pub struct NeU64Ser {
    value: u64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes a `u64` in native-endian byte order.
pub fn neU64(i: u64): NeU64Ser {
    return NeU64Ser { value: i };
}

/// Native-endian `i8` serializer.
pub struct NeI8Ser {
    value: i8,
    pub fn apply(ctx: anytype): GenError!void {
        const bytes: [1]u8 = [@as(u8, @bitCast(_.value))];
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i8` in native-endian byte order.
pub fn neI8(i: i8): NeI8Ser {
    return NeI8Ser { value: i };
}

/// Native-endian `i16` serializer.
pub struct NeI16Ser {
    value: i16,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(i16, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i16` in native-endian byte order.
pub fn neI16(i: i16): NeI16Ser {
    return NeI16Ser { value: i };
}

/// Native-endian 24-bit signed integer (`i24` stored in `i32`) serializer.
pub struct NeI24Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        if (NATIVE_ENDIAN == .big) {
            try beI24(_.value).apply(ctx);
        } else {
            try leI24(_.value).apply(ctx);
        }
    }
}

/// Writes the lower 24 bits of an `i32` in native-endian byte order.
pub fn neI24(i: i32): NeI24Ser {
    return NeI24Ser { value: i };
}

/// Native-endian `i32` serializer.
pub struct NeI32Ser {
    value: i32,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(i32, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i32` in native-endian byte order.
pub fn neI32(i: i32): NeI32Ser {
    return NeI32Ser { value: i };
}

/// Native-endian `i64` serializer.
pub struct NeI64Ser {
    value: i64,
    pub fn apply(ctx: anytype): GenError!void {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(i64, &bytes, _.value, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `i64` in native-endian byte order.
pub fn neI64(i: i64): NeI64Ser {
    return NeI64Ser { value: i };
}

/// Native-endian IEEE-754 `f32` serializer.
pub struct NeF32Ser {
    value: f32,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u32 = @bitCast(_.value);
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, bits, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f32` in native-endian IEEE-754 byte order.
pub fn neF32(i: f32): NeF32Ser {
    return NeF32Ser { value: i };
}

/// Native-endian IEEE-754 `f64` serializer.
pub struct NeF64Ser {
    value: f64,
    pub fn apply(ctx: anytype): GenError!void {
        const bits: u64 = @bitCast(_.value);
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, bits, NATIVE_ENDIAN);
        try ctx.writeAll(&bytes);
    }
}

/// Writes an `f64` in native-endian IEEE-754 byte order.
pub fn neF64(i: f64): NeF64Ser {
    return NeF64Ser { value: i };
}
