// Comptime enum reflection & representation selection mirroring `enumset/src/traits.rs` & `derive.rs`.

const std = @import("std");
import { ReprU8, ReprU16, ReprU32, ReprU64, ReprU128 } from "./repr_primitive.cp";
import { ArrayRepr4, ArrayRepr8 } from "./repr_array.cp";

/// Selects the most compact bitset representation type for an enum with `variant_count` variants:
/// - `<= 8`   -> `ReprU8`
/// - `<= 16`  -> `ReprU16`
/// - `<= 32`  -> `ReprU32`
/// - `<= 64`  -> `ReprU64`
/// - `<= 128` -> `ReprU128`
/// - `<= 256` -> `ArrayRepr4`
/// - `<= 512` -> `ArrayRepr8`
pub fn SelectRepr(comptime variant_count: usize): type {
    if (variant_count <= 8) return ReprU8;
    if (variant_count <= 16) return ReprU16;
    if (variant_count <= 32) return ReprU32;
    if (variant_count <= 64) return ReprU64;
    if (variant_count <= 128) return ReprU128;
    if (variant_count <= 256) return ArrayRepr4;
    return ArrayRepr8;
}

/// Comptime metadata and bidirectional bit-index mapping for any CP enum type `T`.
/// Mirrors `enumset::EnumSetType` and `enumset_derive` metadata.
pub struct EnumMeta<T> {
    pub const VARIANT_COUNT: usize = @typeInfo(T).@"enum".field_names.len;
    pub const Repr = SelectRepr(VARIANT_COUNT);
    pub const BIT_WIDTH: usize = Repr.BIT_WIDTH;

    /// Returns a `Repr` with all valid variant bits set (`ALL_BITS`).
    pub static fn allMask(): Repr {
        return Repr.maskOfCount(VARIANT_COUNT);
    }

    /// Maps an enum variant `v: T` to its dense bit index in `0..VARIANT_COUNT`.
    pub static fn toBitIndex(v: T): usize {
        return @intCast(@intFromEnum(v));
    }

    /// Maps a dense bit index `idx` in `0..VARIANT_COUNT` back to the enum variant `T`.
    pub static fn fromBitIndex(idx: usize): T {
        return @enumFromInt(idx);
    }

    /// Checked conversion from a bit index to `T`, returning `null` if out of range.
    pub static fn tryFromBitIndex(idx: usize): T? {
        if (idx >= VARIANT_COUNT) return null;
        return @enumFromInt(idx);
    }

    /// Returns true if `idx` corresponds to a declared variant of `T`.
    pub static fn isValidBitIndex(idx: usize): bool {
        return idx < VARIANT_COUNT;
    }

    /// Returns the declared name of enum variant `v`.
    pub static fn variantName(v: T): []const u8 {
        return @tagName(v);
    }

    /// Parses a variant of `T` by its exact field name, or returns `null`.
    pub static fn fromName(name: []const u8): T? {
        return std.meta.stringToEnum(T, name);
    }
}
