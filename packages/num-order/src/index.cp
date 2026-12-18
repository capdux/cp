// Source: crates.io/num-order@1.2.0 (https://github.com/cmpute/num-order, Apache-2.0) | Upstream LOC: 1563 -> CP LOC: 1327 (84.9%)
// Numerically consistent cross-type Eq, Ord, TotalOrd, and Hash across
// signed/unsigned integers, f32/f64 (including NaN/Inf), Ratio, and Complex.
const std = @import("std");
import * as ord_mod from "./ord.cp";
import * as hash_mod from "./hash.cp";
import * as rat_mod from "./rational.cp";

pub const Ordering = ord_mod.Ordering;
pub const NumValue = ord_mod.NumValue;
pub const NumHasher = hash_mod.NumHasher;
pub const Ratio = rat_mod.Ratio;
pub const Complex32 = rat_mod.Complex32;
pub const Complex64 = rat_mod.Complex64;
pub const U256 = rat_mod.U256;

pub const M127 = hash_mod.M127;
pub const M127U = hash_mod.M127U;
pub const HASH_INF = hash_mod.HASH_INF;
pub const HASH_NEGINF = hash_mod.HASH_NEGINF;
pub const HASH_NAN = hash_mod.HASH_NAN;

pub const numPartialCmp = ord_mod.numPartialCmp;
pub const numCmp = ord_mod.numCmp;
pub const numTotalCmp = ord_mod.numTotalCmp;
pub const totalOrderF32 = ord_mod.totalOrderF32;
pub const totalOrderF64 = ord_mod.totalOrderF64;
pub const numEq = ord_mod.numEq;
pub const numNe = ord_mod.numNe;
pub const numLt = ord_mod.numLt;
pub const numLe = ord_mod.numLe;
pub const numGt = ord_mod.numGt;
pub const numGe = ord_mod.numGe;
pub const sortNumValues = ord_mod.sortNumValues;
pub const minNumValue = ord_mod.minNumValue;
pub const maxNumValue = ord_mod.maxNumValue;

pub const numHashKey = hash_mod.numHashKey;
pub const numValueHashKey = hash_mod.numValueHashKey;
pub const numHash = hash_mod.numHash;
pub const numHash64 = hash_mod.numHash64;
pub const numValueHash64 = hash_mod.numValueHash64;
pub const reduceM127 = hash_mod.reduceM127;
pub const mulModM127 = hash_mod.mulModM127;
pub const modInvM127 = hash_mod.modInvM127;

/// Snake-case aliases matching upstream `NumOrd` / `NumHash` trait method names.
pub const num_partial_cmp = ord_mod.numPartialCmp;
pub const num_cmp = ord_mod.numCmp;
pub const num_total_cmp = ord_mod.numTotalCmp;
pub const num_eq = ord_mod.numEq;
pub const num_ne = ord_mod.numNe;
pub const num_lt = ord_mod.numLt;
pub const num_le = ord_mod.numLe;
pub const num_gt = ord_mod.numGt;
pub const num_ge = ord_mod.numGe;
pub const num_hash = hash_mod.numHash;
pub const num_hash_64 = hash_mod.numHash64;

/// Wrapper type providing method-style `NumOrd` and `NumHash` over any primitive numeric type `T`.
pub fn NumOrd(comptime T: type) -> type {
    return struct {
        const Self = @This();
        value: T,

        pub static fn init(v: T) -> Self {
            return Self { value: v };
        }

        pub fn partialCmp(other: anytype) -> Ordering? {
            return numPartialCmp(_.value, other);
        }

        pub fn cmp(other: anytype) -> Ordering {
            return numCmp(_.value, other);
        }

        pub fn totalCmp(other: anytype) -> Ordering {
            return numTotalCmp(_.value, other);
        }

        pub fn eq(other: anytype) -> bool {
            return numEq(_.value, other);
        }

        pub fn ne(other: anytype) -> bool {
            return numNe(_.value, other);
        }

        pub fn lt(other: anytype) -> bool {
            return numLt(_.value, other);
        }

        pub fn le(other: anytype) -> bool {
            return numLe(_.value, other);
        }

        pub fn gt(other: anytype) -> bool {
            return numGt(_.value, other);
        }

        pub fn ge(other: anytype) -> bool {
            return numGe(_.value, other);
        }

        pub fn hashKey() -> i128 {
            return numHashKey(_.value);
        }

        pub fn hash64() -> u64 {
            return numHash64(_.value);
        }

        pub fn hashInto(hasher: anytype) {
            numHash(_.value, hasher);
        }
    };
}

/// Sort a homogeneous slice of any primitive numeric type (including `f32`/`f64` with NaN/Inf)
/// in total numeric order.
pub fn sortNums(comptime T: type, items: []T) {
    const Ctx = struct {
        static fn lessThan(_: void, a: T, b: T) -> bool {
            return numTotalCmp(a, b) == Ordering.Less;
        }
    };
    std.mem.sort(T, items, {}, Ctx.lessThan);
}

/// Return the minimum of two values of the same type using total numeric ordering.
pub fn minNum(comptime T: type, a: T, b: T) -> T {
    return if (numTotalCmp(a, b) == Ordering.Greater) b else a;
}

/// Return the maximum of two values of the same type using total numeric ordering.
pub fn maxNum(comptime T: type, a: T, b: T) -> T {
    return if (numTotalCmp(a, b) == Ordering.Less) b else a;
}

/// Clamp `val` into `[lo, hi]` using total numeric ordering.
pub fn clampNum(comptime T: type, val: T, lo: T, hi: T) -> T {
    if (numTotalCmp(val, lo) == Ordering.Less) return lo;
    if (numTotalCmp(val, hi) == Ordering.Greater) return hi;
    return val;
}
