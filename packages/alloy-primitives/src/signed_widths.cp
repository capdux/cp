// Multi-width signed two's-complement integers (I192, I32/I64/I128 checked/saturating/overflowing wrappers,
// and signed fixed-point math) matching alloy-primitives/src/signed/{int,ops,conversions}.rs
const std = @import("std");
import { AlloyErr, Ordering } from "./errors.cp";
import { U256 } from "./uint256.cp";
import { I256, Sign } from "./signed.cp";

// 192-bit signed two's-complement integer (sign-extended into I256, range [-2^191, 2^191 - 1])
pub struct I192 {
    pub inner: I256 = I256.ZERO;

    pub const ZERO: I192 = I192{ inner: I256.ZERO };
    pub const ONE: I192 = I192{ inner: I256.ONE };
    pub const MINUS_ONE: I192 = I192{ inner: I256.MINUS_ONE };
    pub const MAX_ABS: U256 = U256{ limbs: [0xffffffffffffffff, 0xffffffffffffffff, 0x7fffffffffffffff, 0] };
    pub const MIN_ABS: U256 = U256{ limbs: [0, 0, 0x8000000000000000, 0] };
    pub const BITS: usize = 192;
    pub const BYTES: usize = 24;

    pub static fn tryFromI256(v: I256): !I192 {
        const sa = v.intoSignAndAbs();
        if (sa.sign == .Positive) {
            if (sa.abs.gt(I192.MAX_ABS)) { return AlloyErr.Overflow; }
        } else {
            if (sa.abs.gt(I192.MIN_ABS)) { return AlloyErr.Underflow; }
        }
        return I192{ inner: v };
    }

    pub static fn fromI64(v: i64): I192 {
        return I192{ inner: I256.fromI64(v) };
    }

    pub static fn fromI128(v: i128): I192 {
        return I192{ inner: I256.fromI128(v) };
    }

    pub static fn fromBeBytes(bytes: [24]u8): I192 {
        let full: [32]u8 = [0; 32];
        if ((bytes[0] & 0x80) != 0) {
            @memset(full[0..8], 0xff);
        }
        @memcpy(full[8..32], &bytes);
        return I192{ inner: I256.fromBeBytes(full) };
    }

    pub static fn fromLeBytes(bytes: [24]u8): I192 {
        let full: [32]u8 = [0; 32];
        if ((bytes[23] & 0x80) != 0) {
            @memset(full[24..32], 0xff);
        }
        @memcpy(full[0..24], &bytes);
        return I192{ inner: I256.fromLeBytes(full) };
    }

    pub fn toBeBytes(): [24]u8 {
        const full = _.inner.toBeBytes();
        let out: [24]u8 = [0; 24];
        @memcpy(&out, full[8..32]);
        return out;
    }

    pub fn toLeBytes(): [24]u8 {
        const full = _.inner.toLeBytes();
        let out: [24]u8 = [0; 24];
        @memcpy(&out, full[0..24]);
        return out;
    }

    pub fn isNegative(): bool { return _.inner.isNegative(); }
    pub fn isPositive(): bool { return _.inner.isPositive(); }
    pub fn isZero(): bool { return _.inner.isZero(); }
    pub fn sign(): Sign { return _.inner.sign(); }
    pub fn unsignedAbs(): U256 { return _.inner.unsignedAbs(); }
    pub fn eql(other: I192): bool { return _.inner.eql(other.inner); }
    pub fn cmp(other: I192): Ordering { return _.inner.cmp(other.inner); }
    pub fn lt(other: I192): bool { return _.inner.lt(other.inner); }
    pub fn le(other: I192): bool { return _.inner.le(other.inner); }
    pub fn gt(other: I192): bool { return _.inner.gt(other.inner); }
    pub fn ge(other: I192): bool { return _.inner.ge(other.inner); }

    pub fn checkedAdd(other: I192): I192? {
        const sum = _.inner.checkedAdd(other.inner) orelse return null;
        return I192.tryFromI256(sum) catch return null;
    }

    pub fn checkedSub(other: I192): I192? {
        const diff = _.inner.checkedSub(other.inner) orelse return null;
        return I192.tryFromI256(diff) catch return null;
    }

    pub fn checkedMul(other: I192): I192? {
        const prod = _.inner.checkedMul(other.inner) orelse return null;
        return I192.tryFromI256(prod) catch return null;
    }

    pub fn checkedDiv(other: I192): I192? {
        const q = _.inner.checkedDiv(other.inner) orelse return null;
        return I192.tryFromI256(q) catch return null;
    }

    pub fn checkedRem(other: I192): I192? {
        const r = _.inner.checkedRem(other.inner) orelse return null;
        return I192.tryFromI256(r) catch return null;
    }

    pub fn checkedNeg(): I192? {
        const n = _.inner.checkedNeg() orelse return null;
        return I192.tryFromI256(n) catch return null;
    }

    pub fn checkedAbs(): I192? {
        const a = _.inner.checkedAbs() orelse return null;
        return I192.tryFromI256(a) catch return null;
    }

    pub fn saturatingAdd(other: I192): I192 {
        if (v := _.checkedAdd(other)) { return v; }
        if (_.isNegative()) {
            return I192{ inner: I256.checkedFromSignAndAbs(.Negative, I192.MIN_ABS) orelse unreachable };
        }
        return I192{ inner: I256.fromRaw(I192.MAX_ABS) };
    }

    pub fn saturatingSub(other: I192): I192 {
        if (v := _.checkedSub(other)) { return v; }
        if (_.isNegative()) {
            return I192{ inner: I256.checkedFromSignAndAbs(.Negative, I192.MIN_ABS) orelse unreachable };
        }
        return I192{ inner: I256.fromRaw(I192.MAX_ABS) };
    }

    pub static fn fromDecStr(s: string): !I192 {
        const v = I256.fromDecStr(s)?;
        return I192.tryFromI256(v);
    }

    pub fn toDecString(alloc: std.mem.Allocator): ![]u8 {
        return _.inner.toDecString(alloc);
    }
}

// 96-bit signed integer (Solidity int96)
pub struct I96 {
    pub value: i128 = 0;

    pub const MIN_VAL: i128 = -39614081257132168796771975168;
    pub const MAX_VAL: i128 = 39614081257132168796771975167;
    pub const ZERO: I96 = I96{ value: 0 };
    pub const ONE: I96 = I96{ value: 1 };
    pub const MINUS_ONE: I96 = I96{ value: -1 };
    pub const BITS: usize = 96;
    pub const BYTES: usize = 12;

    pub static fn tryFromI128(v: i128): !I96 {
        if (v < I96.MIN_VAL) { return AlloyErr.Underflow; }
        if (v > I96.MAX_VAL) { return AlloyErr.Overflow; }
        return I96{ value: v };
    }

    pub static fn fromI64(v: i64): I96 {
        return I96{ value: v as i128 };
    }

    pub static fn fromBeBytes(bytes: [12]u8): I96 {
        let full: [16]u8 = [0; 16];
        if ((bytes[0] & 0x80) != 0) {
            @memset(full[0..4], 0xff);
        }
        @memcpy(full[4..16], &bytes);
        return I96{ value: std.mem.readInt(i128, &full, .big) };
    }

    pub fn toBeBytes(): [12]u8 {
        let full: [16]u8 = [0; 16];
        std.mem.writeInt(i128, &full, _.value, .big);
        let out: [12]u8 = [0; 12];
        @memcpy(&out, full[4..16]);
        return out;
    }

    pub fn isNegative(): bool { return _.value < 0; }
    pub fn isPositive(): bool { return _.value > 0; }
    pub fn isZero(): bool { return _.value == 0; }
    pub fn eql(other: I96): bool { return _.value == other.value; }

    pub fn checkedAdd(other: I96): I96? {
        const sum = std.math.add(i128, _.value, other.value) catch return null;
        return I96.tryFromI128(sum) catch return null;
    }

    pub fn checkedSub(other: I96): I96? {
        const diff = std.math.sub(i128, _.value, other.value) catch return null;
        return I96.tryFromI128(diff) catch return null;
    }

    pub fn checkedMul(other: I96): I96? {
        const prod = std.math.mul(i128, _.value, other.value) catch return null;
        return I96.tryFromI128(prod) catch return null;
    }

    pub fn checkedDiv(other: I96): I96? {
        if (other.value == 0) { return null; }
        if (_.value == I96.MIN_VAL && other.value == -1) { return null; }
        return I96{ value: @divTrunc(_.value, other.value) };
    }

    pub fn toI256(): I256 {
        return I256.fromI128(_.value);
    }
}

// 48-bit signed integer (Solidity int48)
pub struct I48 {
    pub value: i64 = 0;

    pub const MIN_VAL: i64 = -140737488355328;
    pub const MAX_VAL: i64 = 140737488355327;
    pub const ZERO: I48 = I48{ value: 0 };
    pub const BITS: usize = 48;
    pub const BYTES: usize = 6;

    pub static fn tryFromI64(v: i64): !I48 {
        if (v < I48.MIN_VAL) { return AlloyErr.Underflow; }
        if (v > I48.MAX_VAL) { return AlloyErr.Overflow; }
        return I48{ value: v };
    }

    pub static fn fromBeBytes(bytes: [6]u8): I48 {
        let full: [8]u8 = [0; 8];
        if ((bytes[0] & 0x80) != 0) {
            full[0] = 0xff;
            full[1] = 0xff;
        }
        @memcpy(full[2..8], &bytes);
        return I48{ value: std.mem.readInt(i64, &full, .big) };
    }

    pub fn toBeBytes(): [6]u8 {
        let full: [8]u8 = [0; 8];
        std.mem.writeInt(i64, &full, _.value, .big);
        let out: [6]u8 = [0; 6];
        @memcpy(&out, full[2..8]);
        return out;
    }

    pub fn checkedAdd(other: I48): I48? {
        return I48.tryFromI64(_.value + other.value) catch return null;
    }

    pub fn checkedSub(other: I48): I48? {
        return I48.tryFromI64(_.value - other.value) catch return null;
    }

    pub fn eql(other: I48): bool { return _.value == other.value; }
}

// Signed 256-bit fixed-point WAD (10^18) arithmetic (SD59x18 / PRBMath style)
pub fn sd59x18Mul(a: I256, b: I256): !I256 {
    const sa = a.intoSignAndAbs();
    const sb = b.intoSignAndAbs();
    const out_sign = sa.sign.mul(sb.sign);
    const wad = U256.fromU64(1000000000000000000);
    const prod = sa.abs.checkedMul(sb.abs) orelse return AlloyErr.Overflow;
    const mag = (prod.divRem(wad)?).quotient;
    return I256.checkedFromSignAndAbs(out_sign, mag) orelse AlloyErr.Overflow;
}

pub fn sd59x18Div(a: I256, b: I256): !I256 {
    if (b.isZero()) {
        return AlloyErr.DivisionByZero;
    }
    const sa = a.intoSignAndAbs();
    const sb = b.intoSignAndAbs();
    const out_sign = sa.sign.mul(sb.sign);
    const wad = U256.fromU64(1000000000000000000);
    const num = sa.abs.checkedMul(wad) orelse return AlloyErr.Overflow;
    const mag = (num.divRem(sb.abs)?).quotient;
    return I256.checkedFromSignAndAbs(out_sign, mag) orelse AlloyErr.Overflow;
}

// Signed 256-bit average rounding toward zero
pub fn i256AvgTrunc(a: I256, b: I256): I256 {
    const two = I256.fromI64(2);
    const qa = a.checkedDiv(two) orelse unreachable;
    const qb = b.checkedDiv(two) orelse unreachable;
    const ra = a.checkedRem(two) orelse unreachable;
    const rb = b.checkedRem(two) orelse unreachable;
    const rem_avg = ra.wrappingAdd(rb).checkedDiv(two) orelse I256.ZERO;
    return qa.wrappingAdd(qb).wrappingAdd(rem_avg);
}
