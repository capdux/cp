// Cross-type exact numeric ordering for num-order (crates.io/num-order@1.2.0)
const std = @import("std");

/// Result of a numeric comparison, mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn reverse() -> Ordering {
        return switch (_.*) {
            .Less => Ordering.Greater,
            .Equal => Ordering.Equal,
            .Greater => Ordering.Less,
        };
    }

    pub fn isLt() -> bool {
        return _.* == Ordering.Less;
    }

    pub fn isEq() -> bool {
        return _.* == Ordering.Equal;
    }

    pub fn isGt() -> bool {
        return _.* == Ordering.Greater;
    }

    pub fn isLe() -> bool {
        return _.* == Ordering.Less or _.* == Ordering.Equal;
    }

    pub fn isGe() -> bool {
        return _.* == Ordering.Greater or _.* == Ordering.Equal;
    }

    pub fn toInt() -> i8 {
        return switch (_.*) {
            .Less => -1,
            .Equal => 0,
            .Greater => 1,
        };
    }

    pub static fn fromStd(o: std.math.Order) -> Ordering {
        return switch (o) {
            .lt => Ordering.Less,
            .eq => Ordering.Equal,
            .gt => Ordering.Greater,
        };
    }

    pub fn toStd() -> std.math.Order {
        return switch (_.*) {
            .Less => std.math.Order.lt,
            .Equal => std.math.Order.eq,
            .Greater => std.math.Order.gt,
        };
    }
}

/// Extract unbiased binary exponent of an `f32` (after subtracting mantissa bits).
/// When `e >= 0`, the finite float has no fractional part.
pub fn floatExp32(x: f32) -> i16 {
    const bits: u32 = @bitCast(x);
    const biased: i16 = @intCast((bits >> 23) & 0xff);
    return biased - (0x7f + 23);
}

/// Extract unbiased binary exponent of an `f64` (after subtracting mantissa bits).
/// When `e >= 0`, the finite float has no fractional part.
pub fn floatExp64(x: f64) -> i16 {
    const bits: u64 = @bitCast(x);
    const biased: i16 = @intCast((bits >> 52) & 0x7ff);
    return biased - (0x3ff + 52);
}

/// Return true if `x` is NaN.
pub fn isNan(comptime T: type, x: T) -> bool {
    return switch (@typeInfo(T)) {
        .float => std.math.isNan(x),
        else => false,
    };
}

/// Return true if `x` is +Inf or -Inf.
pub fn isInf(comptime T: type, x: T) -> bool {
    return switch (@typeInfo(T)) {
        .float => std.math.isInf(x),
        else => false,
    };
}

/// Return true if `x` is negative (handles `-0.0` as not strictly negative).
pub fn isNegative(comptime T: type, x: T) -> bool {
    return switch (@typeInfo(T)) {
        .int => |info| if (info.signedness == .signed) x < 0 else false,
        .float => x < 0.0,
        else => false,
    };
}

/// Compare two values of the same primitive type.
pub fn cmpSame(comptime T: type, a: T, b: T) -> Ordering? {
    const info = @typeInfo(T);
    if (info == .float) {
        if (std.math.isNan(a) or std.math.isNan(b)) {
            return null;
        }
        if (a < b) return Ordering.Less;
        if (a > b) return Ordering.Greater;
        return Ordering.Equal;
    }
    if (a < b) return Ordering.Less;
    if (a > b) return Ordering.Greater;
    return Ordering.Equal;
}

/// Compare two integers of arbitrary signedness and bit width (up to 128-bit) with zero precision loss.
pub fn cmpInts(comptime A: type, a: A, comptime B: type, b: B) -> Ordering {
    const ia = @typeInfo(A).int;
    const ib = @typeInfo(B).int;

    if (ia.signedness == .signed and ib.signedness == .signed) {
        const av: i128 = @intCast(a);
        const bv: i128 = @intCast(b);
        if (av < bv) return Ordering.Less;
        if (av > bv) return Ordering.Greater;
        return Ordering.Equal;
    }

    if (ia.signedness == .unsigned and ib.signedness == .unsigned) {
        const av: u128 = @intCast(a);
        const bv: u128 = @intCast(b);
        if (av < bv) return Ordering.Less;
        if (av > bv) return Ordering.Greater;
        return Ordering.Equal;
    }

    if (ia.signedness == .signed and ib.signedness == .unsigned) {
        const av: i128 = @intCast(a);
        if (av < 0) return Ordering.Less;
        const au: u128 = @intCast(av);
        const bu: u128 = @intCast(b);
        if (au < bu) return Ordering.Less;
        if (au > bu) return Ordering.Greater;
        return Ordering.Equal;
    }

    // A is unsigned, B is signed
    const bv: i128 = @intCast(b);
    if (bv < 0) return Ordering.Greater;
    const au: u128 = @intCast(a);
    const bu: u128 = @intCast(bv);
    if (au < bu) return Ordering.Less;
    if (au > bu) return Ordering.Greater;
    return Ordering.Equal;
}

/// Compare an exact integer `i` against an `f64` with zero precision loss.
/// Mirrors upstream `impl_ord_between_int_float!` using exact IEEE-754 bounds and fractional check.
pub fn cmpIntF64(comptime I: type, iv: I, fv: f64) -> Ordering? {
    if (std.math.isNan(fv)) return null;
    if (std.math.isInf(fv)) {
        return if (fv > 0.0) Ordering.Less else Ordering.Greater;
    }

    const info = @typeInfo(I).int;
    // Fast path for integers that fit losslessly in f64 (<= 53 bits).
    if (info.bits <= 32) {
        const af: f64 = @floatFromInt(iv);
        return cmpSame(f64, af, fv);
    }

    if (info.signedness == .unsigned) {
        const uv: u128 = @intCast(iv);
        if (fv < 0.0) return Ordering.Greater;
        // 2^128 as f64 is exact: 340282366920938463463374607431768211456.0
        const max_plus_one: f64 = 340282366920938463463374607431768211456.0;
        if (fv >= max_plus_one) return Ordering.Less;
        if (floatExp64(fv) >= 0) {
            const fu: u128 = @intFromFloat(fv);
            if (uv < fu) return Ordering.Less;
            if (uv > fu) return Ordering.Greater;
            return Ordering.Equal;
        }
        const trunc_u: u128 = @intFromFloat(@trunc(fv));
        if (uv < trunc_u) return Ordering.Less;
        if (uv > trunc_u) return Ordering.Greater;
        const trunc_f: f64 = @floatFromInt(trunc_u);
        return cmpSame(f64, trunc_f, fv);
    } else {
        const sv: i128 = @intCast(iv);
        // -2^127 and +2^127 are exact in f64
        const min_f: f64 = -170141183460469231731687303715884105728.0;
        const max_plus_one: f64 = 170141183460469231731687303715884105728.0;
        if (fv < min_f) return Ordering.Greater;
        if (fv >= max_plus_one) return Ordering.Less;
        if (floatExp64(fv) >= 0) {
            const fs: i128 = @intFromFloat(fv);
            if (sv < fs) return Ordering.Less;
            if (sv > fs) return Ordering.Greater;
            return Ordering.Equal;
        }
        const trunc_s: i128 = @intFromFloat(@trunc(fv));
        if (sv < trunc_s) return Ordering.Less;
        if (sv > trunc_s) return Ordering.Greater;
        const trunc_f: f64 = @floatFromInt(trunc_s);
        return cmpSame(f64, trunc_f, fv);
    }
}

/// Compare an exact integer `i` against an `f32` with zero precision loss.
/// Every `f32` value is exactly representable as an `f64`, so promoting `f32 -> f64`
/// preserves exact mathematical value, NaN, and ±Inf!
pub fn cmpIntF32(comptime I: type, iv: I, fv: f32) -> Ordering? {
    const info = @typeInfo(I).int;
    if (info.bits <= 16) {
        const af: f32 = @floatFromInt(iv);
        return cmpSame(f32, af, fv);
    }
    const f64_val: f64 = @floatCast(fv);
    return cmpIntF64(I, iv, f64_val);
}

/// Numerically consistent partial comparison across any two primitive numeric types
/// (`u8..u128`, `usize`, `i8..i128`, `isize`, `f32`, `f64`).
/// Returns `null` if either operand is `NaN`.
pub fn numPartialCmp(a: anytype, b: anytype) -> Ordering? {
    const A = @TypeOf(a);
    const B = @TypeOf(b);
    const ia = @typeInfo(A);
    const ib = @typeInfo(B);

    if (A == B) {
        return cmpSame(A, a, b);
    }

    if (ia == .int and ib == .int) {
        return cmpInts(A, a, B, b);
    }

    if (ia == .float and ib == .float) {
        const af: f64 = @floatCast(a);
        const bf: f64 = @floatCast(b);
        return cmpSame(f64, af, bf);
    }

    if (ia == .int and ib == .float) {
        if (B == f32) {
            return cmpIntF32(A, a, b);
        }
        return cmpIntF64(A, a, @floatCast(b));
    }

    if (ia == .float and ib == .int) {
        const rev = if (A == f32) cmpIntF32(B, b, a) else cmpIntF64(B, b, @floatCast(a));
        if (o := rev) {
            return o.reverse();
        }
        return null;
    }

    @compileError("numPartialCmp requires primitive integer or floating-point types");
}

/// Numerically consistent total comparison, panicking if either operand is `NaN`
/// (matches upstream `NumOrd::num_cmp`).
pub fn numCmp(a: anytype, b: anytype) -> Ordering {
    if (ord := numPartialCmp(a, b)) {
        return ord;
    }
    @panic("numCmp called on NaN");
}

/// Extract IEEE-754 sign bit (true if sign bit is 1, including -NaN and -0.0).
fn floatSignBit(x: anytype) -> bool {
    const T = @TypeOf(x);
    if (T == f32) {
        const bits: u32 = @bitCast(x);
        return (bits >> 31) != 0;
    }
    if (T == f64) {
        const bits: u64 = @bitCast(x);
        return (bits >> 63) != 0;
    }
    return false;
}

/// Total ordering across any two numeric values including `NaN` and `±Inf`.
/// Ordering convention: `-NaN < -Inf < finite numbers < +Inf < +NaN`
/// (with `-0.0 == 0 == +0.0`, and NaNs of the same sign equal).
pub fn numTotalCmp(a: anytype, b: anytype) -> Ordering {
    if (ord := numPartialCmp(a, b)) {
        return ord;
    }
    const a_nan = isNan(@TypeOf(a), a);
    const b_nan = isNan(@TypeOf(b), b);
    if (a_nan and b_nan) {
        const a_neg = floatSignBit(a);
        const b_neg = floatSignBit(b);
        if (a_neg == b_neg) return Ordering.Equal;
        return if (a_neg) Ordering.Less else Ordering.Greater;
    }
    if (a_nan) {
        return if (floatSignBit(a)) Ordering.Less else Ordering.Greater;
    }
    // b_nan is true
    return if (floatSignBit(b)) Ordering.Greater else Ordering.Less;
}

/// IEEE-754 totalOrder for two `f64` values (distinguishes `-0.0 < +0.0` and NaN payloads).
pub fn totalOrderF64(a: f64, b: f64) -> Ordering {
    let ab: i64 = @bitCast(a);
    let bb: i64 = @bitCast(b);
    const amask: i64 = @bitCast(@as(u64, @bitCast(ab >> 63)) >> 1);
    const bmask: i64 = @bitCast(@as(u64, @bitCast(bb >> 63)) >> 1);
    ab ^= amask;
    bb ^= bmask;
    if (ab < bb) return Ordering.Less;
    if (ab > bb) return Ordering.Greater;
    return Ordering.Equal;
}

/// IEEE-754 totalOrder for two `f32` values (distinguishes `-0.0 < +0.0` and NaN payloads).
pub fn totalOrderF32(a: f32, b: f32) -> Ordering {
    let ab: i32 = @bitCast(a);
    let bb: i32 = @bitCast(b);
    const amask: i32 = @bitCast(@as(u32, @bitCast(ab >> 31)) >> 1);
    const bmask: i32 = @bitCast(@as(u32, @bitCast(bb >> 31)) >> 1);
    ab ^= amask;
    bb ^= bmask;
    if (ab < bb) return Ordering.Less;
    if (ab > bb) return Ordering.Greater;
    return Ordering.Equal;
}

/// Numerically consistent equality (`==`) across different numeric types.
pub fn numEq(a: anytype, b: anytype) -> bool {
    if (ord := numPartialCmp(a, b)) {
        return ord == Ordering.Equal;
    }
    return false;
}

/// Numerically consistent inequality (`!=`) across different numeric types.
pub fn numNe(a: anytype, b: anytype) -> bool {
    return !numEq(a, b);
}

/// Numerically consistent less-than (`<`) across different numeric types.
pub fn numLt(a: anytype, b: anytype) -> bool {
    if (ord := numPartialCmp(a, b)) {
        return ord == Ordering.Less;
    }
    return false;
}

/// Numerically consistent less-than-or-equal (`<=`) across different numeric types.
pub fn numLe(a: anytype, b: anytype) -> bool {
    if (ord := numPartialCmp(a, b)) {
        return ord == Ordering.Less or ord == Ordering.Equal;
    }
    return false;
}

/// Numerically consistent greater-than (`>`) across different numeric types.
pub fn numGt(a: anytype, b: anytype) -> bool {
    if (ord := numPartialCmp(a, b)) {
        return ord == Ordering.Greater;
    }
    return false;
}

/// Numerically consistent greater-than-or-equal (`>=`) across different numeric types.
pub fn numGe(a: anytype, b: anytype) -> bool {
    if (ord := numPartialCmp(a, b)) {
        return ord == Ordering.Greater or ord == Ordering.Equal;
    }
    return false;
}

/// Dynamically-typed numeric value supporting heterogeneous cross-type comparisons and sorting.
pub const NumValue = union(enum) {
    u8: u8,
    u16: u16,
    u32: u32,
    u64: u64,
    u128: u128,
    i8: i8,
    i16: i16,
    i32: i32,
    i64: i64,
    i128: i128,
    f32: f32,
    f64: f64,

    pub static fn from(val: anytype) -> NumValue {
        const T = @TypeOf(val);
        return switch (T) {
            u8 => NumValue { .u8 = val },
            u16 => NumValue { .u16 = val },
            u32 => NumValue { .u32 = val },
            u64 => NumValue { .u64 = val },
            u128 => NumValue { .u128 = val },
            usize => NumValue { .u64 = @intCast(val) },
            i8 => NumValue { .i8 = val },
            i16 => NumValue { .i16 = val },
            i32 => NumValue { .i32 = val },
            i64 => NumValue { .i64 = val },
            i128 => NumValue { .i128 = val },
            isize => NumValue { .i64 = @intCast(val) },
            f32 => NumValue { .f32 = val },
            f64 => NumValue { .f64 = val },
            else => @compileError("Unsupported type for NumValue.from"),
        };
    }

    pub fn partialCmp(other: NumValue) -> Ordering? {
        return switch (_.*) {
            .u8 => |a| cmpWithValue(a, other),
            .u16 => |a| cmpWithValue(a, other),
            .u32 => |a| cmpWithValue(a, other),
            .u64 => |a| cmpWithValue(a, other),
            .u128 => |a| cmpWithValue(a, other),
            .i8 => |a| cmpWithValue(a, other),
            .i16 => |a| cmpWithValue(a, other),
            .i32 => |a| cmpWithValue(a, other),
            .i64 => |a| cmpWithValue(a, other),
            .i128 => |a| cmpWithValue(a, other),
            .f32 => |a| cmpWithValue(a, other),
            .f64 => |a| cmpWithValue(a, other),
        };
    }

    pub fn totalCmp(other: NumValue) -> Ordering {
        return switch (_.*) {
            .u8 => |a| totalCmpWithValue(a, other),
            .u16 => |a| totalCmpWithValue(a, other),
            .u32 => |a| totalCmpWithValue(a, other),
            .u64 => |a| totalCmpWithValue(a, other),
            .u128 => |a| totalCmpWithValue(a, other),
            .i8 => |a| totalCmpWithValue(a, other),
            .i16 => |a| totalCmpWithValue(a, other),
            .i32 => |a| totalCmpWithValue(a, other),
            .i64 => |a| totalCmpWithValue(a, other),
            .i128 => |a| totalCmpWithValue(a, other),
            .f32 => |a| totalCmpWithValue(a, other),
            .f64 => |a| totalCmpWithValue(a, other),
        };
    }

    pub fn eql(other: NumValue) -> bool {
        if (ord := _.partialCmp(other)) {
            return ord == Ordering.Equal;
        }
        return false;
    }

    pub fn lt(other: NumValue) -> bool {
        if (ord := _.partialCmp(other)) {
            return ord == Ordering.Less;
        }
        return false;
    }

    pub fn le(other: NumValue) -> bool {
        if (ord := _.partialCmp(other)) {
            return ord == Ordering.Less or ord == Ordering.Equal;
        }
        return false;
    }

    pub fn gt(other: NumValue) -> bool {
        if (ord := _.partialCmp(other)) {
            return ord == Ordering.Greater;
        }
        return false;
    }

    pub fn ge(other: NumValue) -> bool {
        if (ord := _.partialCmp(other)) {
            return ord == Ordering.Greater or ord == Ordering.Equal;
        }
        return false;
    }
};

fn cmpWithValue(a: anytype, b: NumValue) -> Ordering? {
    return switch (b) {
        .u8 => |v| numPartialCmp(a, v),
        .u16 => |v| numPartialCmp(a, v),
        .u32 => |v| numPartialCmp(a, v),
        .u64 => |v| numPartialCmp(a, v),
        .u128 => |v| numPartialCmp(a, v),
        .i8 => |v| numPartialCmp(a, v),
        .i16 => |v| numPartialCmp(a, v),
        .i32 => |v| numPartialCmp(a, v),
        .i64 => |v| numPartialCmp(a, v),
        .i128 => |v| numPartialCmp(a, v),
        .f32 => |v| numPartialCmp(a, v),
        .f64 => |v| numPartialCmp(a, v),
    };
}

fn totalCmpWithValue(a: anytype, b: NumValue) -> Ordering {
    return switch (b) {
        .u8 => |v| numTotalCmp(a, v),
        .u16 => |v| numTotalCmp(a, v),
        .u32 => |v| numTotalCmp(a, v),
        .u64 => |v| numTotalCmp(a, v),
        .u128 => |v| numTotalCmp(a, v),
        .i8 => |v| numTotalCmp(a, v),
        .i16 => |v| numTotalCmp(a, v),
        .i32 => |v| numTotalCmp(a, v),
        .i64 => |v| numTotalCmp(a, v),
        .i128 => |v| numTotalCmp(a, v),
        .f32 => |v| numTotalCmp(a, v),
        .f64 => |v| numTotalCmp(a, v),
    };
}

fn numValueLessThan(_: void, a: NumValue, b: NumValue) -> bool {
    return a.totalCmp(b) == Ordering.Less;
}

/// Sort a slice of heterogeneous `NumValue` elements in total numeric order.
pub fn sortNumValues(items: []NumValue) {
    std.mem.sort(NumValue, items, {}, numValueLessThan);
}

/// Return the minimum value in a slice of `NumValue`s (or `null` if empty).
pub fn minNumValue(items: []const NumValue) -> NumValue? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (items[i].totalCmp(best) == Ordering.Less) {
            best = items[i];
        }
    }
    return best;
}

/// Return the maximum value in a slice of `NumValue`s (or `null` if empty).
pub fn maxNumValue(items: []const NumValue) -> NumValue? {
    if (items.len == 0) return null;
    let best = items[0];
    for (i of 1..items.len) {
        if (items[i].totalCmp(best) == Ordering.Greater) {
            best = items[i];
        }
    }
    return best;
}
