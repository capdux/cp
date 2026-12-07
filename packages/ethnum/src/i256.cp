// 256-bit signed two's-complement integer type `I256` (`crates.io/ethnum@1.5.3/src/int.rs` & `int/api.rs`).
// Representation: `[2]i128` in little-endian word order (`words[0]` = low, `words[1]` = high).
// Reuses CP standard library `cap:bin` (`readU64BE`, `readU64LE`, `writeU64BE`, `writeU64LE`).

const std = @import("std");
import {
    readU64BE,
    readU64LE,
    writeU64BE,
    writeU64LE,
} from "cap:bin";
import {
    Ordering,
    TryFromIntError,
    OverflowResult,
    DivRemResult,
    OverflowDivRemResult,
} from "./error.cp";
import {
    uwordsToIwords,
    iwordsToUwords,
    iwordsToNative,
    nativeToIwords,
    iadd3,
    iaddc,
    isub3,
    isubc,
    umul3,
    imulc,
    idivmod4,
    idiv3,
    irem3,
    ushl3,
    ishr3,
    urotl,
    urotr,
    uctz,
    uclz,
    upopcnt,
    icmp,
    uneg,
    uswapBytes,
    ureverseBits,
    uaddc,
    usubc,
} from "./intrinsics.cp";
import { U256 } from "./u256.cp";

/// A 256-bit signed two's-complement integer (`ethnum::I256`).
pub struct I256 {
    /// Two 128-bit signed words: `words[0]` is low 128 bits, `words[1]` is high 128 bits (contains sign bit).
    words: [2]i128,

    /// Number of bits in `I256` (256).
    pub const BITS: u32 = 256;

    /// Additive identity `0`.
    pub const ZERO: I256 = I256{ .words = [0, 0] };

    /// Multiplicative identity `1`.
    pub const ONE: I256 = I256{ .words = [1, 0] };

    /// Negative one (`-1`).
    pub const MINUS_ONE: I256 = I256{ .words = [-1, -1] };

    /// Smallest representable signed value (`-2^255`).
    pub const MIN: I256 = I256{ .words = [0, std.math.minInt(i128)] };

    /// Largest representable signed value (`2^255 - 1`).
    pub const MAX: I256 = I256{ .words = [-1, std.math.maxInt(i128)] };

    // ========================================================================
    // Constructors & word/byte accessors
    // ========================================================================

    /// Create a new `I256` by sign-extending an `i128` (`I256::new`).
    pub static fn new(value: i128): I256 {
        const hi: i128 = value >> 127;
        return I256{ .words = [value, hi] };
    }

    /// Create an `I256` from high and low 128-bit words (`I256::from_words`).
    pub static fn fromWords(hi: i128, lo: i128): I256 {
        return I256{ .words = [lo, hi] };
    }

    /// Create an `I256` from a native Zig/CP `i256`.
    pub static fn fromNative(v: i256): I256 {
        return I256{ .words = nativeToIwords(v) };
    }

    /// Convert this `I256` into a native Zig/CP `i256`.
    pub fn toNative(): i256 {
        return iwordsToNative(_.words);
    }

    /// Split into `(hi, lo)` 128-bit words (`I256::into_words`).
    pub fn intoWords(): struct { hi: i128, lo: i128 } {
        return .{ .hi = _.words[1], .lo = _.words[0] };
    }

    /// Return the low 128-bit word (`I256::low`).
    pub fn low(): i128 {
        return _.words[0];
    }

    /// Return a mutable pointer to the low 128-bit word (`I256::low_mut`).
    pub fn lowMut(*_): *i128 {
        return &_.words[0];
    }

    /// Return the high 128-bit word (`I256::high`).
    pub fn high(): i128 {
        return _.words[1];
    }

    /// Return a mutable pointer to the high 128-bit word (`I256::high_mut`).
    pub fn highMut(*_): *i128 {
        return &_.words[1];
    }

    /// Reinterpret bits as `U256` (`I256::as_u256`).
    pub fn asU256(): U256 {
        return U256{ .words = iwordsToUwords(_.words) };
    }

    /// Construct from `U256` by reinterpreting bits (`U256::as_i256`).
    pub static fn fromU256Bits(u: U256): I256 {
        return I256{ .words = uwordsToIwords(u.words) };
    }

    /// Fallibly construct from `U256` (succeeds iff `u <= I256::MAX`).
    pub static fn tryFromU256(u: U256): TryFromIntError!I256 {
        if (u.words[1] > @as(u128, @intCast(std.math.maxInt(i128)))) {
            return TryFromIntError.OutOfRange;
        }
        return I256.fromU256Bits(u);
    }

    /// Fallibly convert to `U256` (succeeds iff `self >= 0`).
    pub fn tryIntoU256(): TryFromIntError!U256 {
        if (_.isNegative()) {
            return TryFromIntError.OutOfRange;
        }
        return _.asU256();
    }

    pub static fn fromI8(v: i8): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromI16(v: i16): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromI32(v: i32): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromI64(v: i64): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromIsize(v: isize): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromU8(v: u8): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromU16(v: u16): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromU32(v: u32): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromU64(v: u64): I256 {
        return I256.new(v as i128);
    }

    pub static fn fromU128(v: u128): I256 {
        return I256.fromU256Bits(U256.new(v));
    }

    pub static fn fromUsize(v: usize): I256 {
        return I256.fromU128(v as u128);
    }

    pub static fn fromBool(v: bool): I256 {
        return if (v) I256.ONE else I256.ZERO;
    }

    // ========================================================================
    // Byte array conversions (reusing `cap:bin`)
    // ========================================================================

    pub static fn fromBeBytes(bytes: [32]u8): I256 {
        return I256.fromU256Bits(U256.fromBeBytes(bytes));
    }

    pub static fn fromBeSlice(slice: []const u8): TryFromIntError!I256 {
        const u = try U256.fromBeSlice(slice);
        return I256.fromU256Bits(u);
    }

    pub static fn fromLeBytes(bytes: [32]u8): I256 {
        return I256.fromU256Bits(U256.fromLeBytes(bytes));
    }

    pub static fn fromLeSlice(slice: []const u8): TryFromIntError!I256 {
        const u = try U256.fromLeSlice(slice);
        return I256.fromU256Bits(u);
    }

    pub static fn fromNeBytes(bytes: [32]u8): I256 {
        return I256.fromLeBytes(bytes);
    }

    pub fn toBeBytes(): [32]u8 {
        return _.asU256().toBeBytes();
    }

    pub fn toLeBytes(): [32]u8 {
        return _.asU256().toLeBytes();
    }

    pub fn toNeBytes(): [32]u8 {
        return _.asU256().toNeBytes();
    }

    pub fn swapBytes(): I256 {
        return I256.fromU256Bits(_.asU256().swapBytes());
    }

    pub fn reverseBits(): I256 {
        return I256.fromU256Bits(_.asU256().reverseBits());
    }

    pub static fn fromBe(x: I256): I256 {
        return x.swapBytes();
    }

    pub static fn fromLe(x: I256): I256 {
        return x;
    }

    pub fn toBe(): I256 {
        return _.swapBytes();
    }

    pub fn toLe(): I256 {
        return _;
    }

    // ========================================================================
    // Truncating & fallible narrowing casts
    // ========================================================================

    pub fn asI8(): i8 {
        return _.asU256().asI8();
    }

    pub fn asI16(): i16 {
        return _.asU256().asI16();
    }

    pub fn asI32(): i32 {
        return _.asU256().asI32();
    }

    pub fn asI64(): i64 {
        return _.asU256().asI64();
    }

    pub fn asI128(): i128 {
        return _.words[0];
    }

    pub fn asIsize(): isize {
        return _.asU256().asIsize();
    }

    pub fn asU8(): u8 {
        return _.asU256().asU8();
    }

    pub fn asU16(): u16 {
        return _.asU256().asU16();
    }

    pub fn asU32(): u32 {
        return _.asU256().asU32();
    }

    pub fn asU64(): u64 {
        return _.asU256().asU64();
    }

    pub fn asU128(): u128 {
        return _.asU256().asU128();
    }

    pub fn asUsize(): usize {
        return _.asU256().asUsize();
    }

    pub fn asF64(): f64 {
        return @floatFromInt(_.toNative());
    }

    pub fn asF32(): f32 {
        return @floatFromInt(_.toNative());
    }

    pub static fn fromF64(v: f64): I256 {
        if (std.math.isNan(v)) {
            return I256.ZERO;
        }
        const pos_limit: f64 = 5.7896044618658097711785492504343953926634992332820282019728792003956564819968e76;
        if (v >= pos_limit) {
            return I256.MAX;
        }
        if (v <= -pos_limit) {
            return I256.MIN;
        }
        const n: i256 = @intFromFloat(v);
        return I256.fromNative(n);
    }

    pub static fn fromF32(v: f32): I256 {
        return I256.fromF64(@floatCast(v));
    }

    pub fn tryIntoI128(): TryFromIntError!i128 {
        const expected_hi: i128 = _.words[0] >> 127;
        if (_.words[1] != expected_hi) {
            return TryFromIntError.OutOfRange;
        }
        return _.words[0];
    }

    pub fn tryIntoI64(): TryFromIntError!i64 {
        const v = try _.tryIntoI128();
        if (v < std.math.minInt(i64) || v > std.math.maxInt(i64)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    pub fn tryIntoI32(): TryFromIntError!i32 {
        const v = try _.tryIntoI128();
        if (v < std.math.minInt(i32) || v > std.math.maxInt(i32)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    pub fn tryIntoI16(): TryFromIntError!i16 {
        const v = try _.tryIntoI128();
        if (v < std.math.minInt(i16) || v > std.math.maxInt(i16)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    pub fn tryIntoI8(): TryFromIntError!i8 {
        const v = try _.tryIntoI128();
        if (v < std.math.minInt(i8) || v > std.math.maxInt(i8)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    pub fn tryIntoU128(): TryFromIntError!u128 {
        if (_.isNegative() || _.words[1] != 0) {
            return TryFromIntError.OutOfRange;
        }
        return _.asU128();
    }

    pub fn tryIntoU64(): TryFromIntError!u64 {
        const v = try _.tryIntoU128();
        if (v > std.math.maxInt(u64)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    pub fn tryIntoU32(): TryFromIntError!u32 {
        const v = try _.tryIntoU128();
        if (v > std.math.maxInt(u32)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(v);
    }

    // ========================================================================
    // Sign predicates, comparisons, and bit inspection
    // ========================================================================

    pub fn isZero(): bool {
        return _.words[0] == 0 && _.words[1] == 0;
    }

    /// Returns `true` if `self > 0` (`I256::is_positive`).
    pub fn isPositive(): bool {
        return _.gt(I256.ZERO);
    }

    /// Returns `true` if `self < 0` (`I256::is_negative`).
    pub fn isNegative(): bool {
        return _.words[1] < 0;
    }

    /// Returns `-1` if negative, `0` if zero, `1` if positive (`I256::signum`).
    pub fn signum(): I256 {
        if (_.isNegative()) { return I256.MINUS_ONE; }
        if (_.isZero()) { return I256.ZERO; }
        return I256.ONE;
    }

    pub fn eql(other: I256): bool {
        return _.words[0] == other.words[0] && _.words[1] == other.words[1];
    }

    pub fn cmp(other: I256): Ordering {
        const c = icmp(_.words, other.words);
        if (c < 0) { return Ordering.Less; }
        if (c > 0) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn lt(other: I256): bool {
        return icmp(_.words, other.words) < 0;
    }

    pub fn le(other: I256): bool {
        return icmp(_.words, other.words) <= 0;
    }

    pub fn gt(other: I256): bool {
        return icmp(_.words, other.words) > 0;
    }

    pub fn ge(other: I256): bool {
        return icmp(_.words, other.words) >= 0;
    }

    pub fn min(other: I256): I256 {
        return if (_.le(other)) _ else other;
    }

    pub fn max(other: I256): I256 {
        return if (_.ge(other)) _ else other;
    }

    pub fn clamp(lo: I256, hi: I256): I256 {
        if (_.lt(lo)) { return lo; }
        if (_.gt(hi)) { return hi; }
        return _;
    }

    pub fn bitAnd(rhs: I256): I256 {
        return I256{ .words = [_.words[0] & rhs.words[0], _.words[1] & rhs.words[1]] };
    }

    pub fn bitOr(rhs: I256): I256 {
        return I256{ .words = [_.words[0] | rhs.words[0], _.words[1] | rhs.words[1]] };
    }

    pub fn bitXor(rhs: I256): I256 {
        return I256{ .words = [_.words[0] ^ rhs.words[0], _.words[1] ^ rhs.words[1]] };
    }

    pub fn bitNot(): I256 {
        return I256{ .words = [~_.words[0], ~_.words[1]] };
    }

    pub fn countOnes(): u32 {
        return upopcnt(iwordsToUwords(_.words));
    }

    pub fn countZeros(): u32 {
        return 256 - _.countOnes();
    }

    pub fn leadingZeros(): u32 {
        return uclz(iwordsToUwords(_.words));
    }

    pub fn trailingZeros(): u32 {
        return uctz(iwordsToUwords(_.words));
    }

    pub fn leadingOnes(): u32 {
        return _.bitNot().leadingZeros();
    }

    pub fn trailingOnes(): u32 {
        return _.bitNot().trailingZeros();
    }

    pub fn rotateLeft(n: u32): I256 {
        return I256.fromU256Bits(_.asU256().rotateLeft(n));
    }

    pub fn rotateRight(n: u32): I256 {
        return I256.fromU256Bits(_.asU256().rotateRight(n));
    }

    // ========================================================================
    // Wrapping arithmetic (`wrapping_*`)
    // ========================================================================

    pub fn wrappingAdd(rhs: I256): I256 {
        return I256{ .words = iadd3(_.words, rhs.words) };
    }

    pub fn wrappingAddUnsigned(rhs: U256): I256 {
        return I256.fromU256Bits(_.asU256().wrappingAdd(rhs));
    }

    pub fn wrappingSub(rhs: I256): I256 {
        return I256{ .words = isub3(_.words, rhs.words) };
    }

    pub fn wrappingSubUnsigned(rhs: U256): I256 {
        return I256.fromU256Bits(_.asU256().wrappingSub(rhs));
    }

    pub fn wrappingMul(rhs: I256): I256 {
        const res = umul3(iwordsToUwords(_.words), iwordsToUwords(rhs.words));
        return I256{ .words = uwordsToIwords(res) };
    }

    pub fn wrappingDiv(rhs: I256): I256 {
        return I256{ .words = idiv3(_.words, rhs.words) };
    }

    pub fn wrappingRem(rhs: I256): I256 {
        return I256{ .words = irem3(_.words, rhs.words) };
    }

    pub fn wrappingDivRem(rhs: I256): DivRemResult(I256) {
        const dm = idivmod4(_.words, rhs.words);
        return DivRemResult(I256){
            .quot = I256{ .words = dm.quot },
            .rem = I256{ .words = dm.rem },
        };
    }

    /// Wrapping Euclidean division and remainder (`I256::wrapping_div_rem_euclid`).
    /// Ensures `0 <= rem < |rhs|` and `self == quot * rhs + rem`.
    pub fn wrappingDivRemEuclid(rhs: I256): DivRemResult(I256) {
        const dm = _.wrappingDivRem(rhs);
        if (dm.rem.isNegative()) {
            if (rhs.isPositive()) {
                return DivRemResult(I256){
                    .quot = dm.quot.wrappingSub(I256.ONE),
                    .rem = dm.rem.wrappingAdd(rhs),
                };
            } else {
                return DivRemResult(I256){
                    .quot = dm.quot.wrappingAdd(I256.ONE),
                    .rem = dm.rem.wrappingSub(rhs),
                };
            }
        }
        return dm;
    }

    pub fn wrappingDivEuclid(rhs: I256): I256 {
        return _.wrappingDivRemEuclid(rhs).quot;
    }

    pub fn wrappingRemEuclid(rhs: I256): I256 {
        return _.wrappingDivRemEuclid(rhs).rem;
    }

    pub fn wrappingNeg(): I256 {
        return I256{ .words = uwordsToIwords(uneg(iwordsToUwords(_.words))) };
    }

    pub fn wrappingAbs(): I256 {
        return if (_.isNegative()) _.wrappingNeg() else _;
    }

    /// Exact unsigned magnitude `|self|` as `U256` without overflow (`I256::unsigned_abs`).
    pub fn unsignedAbs(): U256 {
        return _.wrappingAbs().asU256();
    }

    /// Exact unsigned distance `|self - other|` as `U256` without overflow (`I256::abs_diff`).
    pub fn absDiff(other: I256): U256 {
        if (_.ge(other)) {
            return _.asU256().wrappingSub(other.asU256());
        }
        return other.asU256().wrappingSub(_.asU256());
    }

    pub fn wrappingShl(rhs: u32): I256 {
        return I256{ .words = uwordsToIwords(ushl3(iwordsToUwords(_.words), rhs)) };
    }

    pub fn wrappingShr(rhs: u32): I256 {
        return I256{ .words = ishr3(_.words, rhs) };
    }

    pub fn wrappingPow(exp: u32): I256 {
        if (exp == 0) {
            return I256.ONE;
        }
        let base = _;
        let acc = I256.ONE;
        let e = exp;
        while (e > 1) {
            if ((e & 1) == 1) {
                acc = acc.wrappingMul(base);
            }
            e >>= 1;
            base = base.wrappingMul(base);
        }
        return acc.wrappingMul(base);
    }

    // ========================================================================
    // Overflowing arithmetic (`overflowing_*`)
    // ========================================================================

    pub fn overflowingAdd(rhs: I256): OverflowResult(I256) {
        const res = iaddc(_.words, rhs.words);
        return OverflowResult(I256){
            .value = I256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingAddUnsigned(rhs: U256): OverflowResult(I256) {
        const rhs_i = I256.fromU256Bits(rhs);
        const res = _.overflowingAdd(rhs_i);
        // Overflow occurs iff the mathematical result differs from wrapping result:
        // adding a positive rhs can only overflow upward, so overflow happens when
        // (rhs_i < 0) != res.overflow.
        return OverflowResult(I256){
            .value = res.value,
            .overflow = rhs_i.isNegative() != res.overflow,
        };
    }

    pub fn overflowingSub(rhs: I256): OverflowResult(I256) {
        const res = isubc(_.words, rhs.words);
        return OverflowResult(I256){
            .value = I256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingSubUnsigned(rhs: U256): OverflowResult(I256) {
        const rhs_i = I256.fromU256Bits(rhs);
        const res = _.overflowingSub(rhs_i);
        return OverflowResult(I256){
            .value = res.value,
            .overflow = rhs_i.isNegative() != res.overflow,
        };
    }

    pub fn overflowingMul(rhs: I256): OverflowResult(I256) {
        const res = imulc(_.words, rhs.words);
        return OverflowResult(I256){
            .value = I256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingDivRem(rhs: I256): OverflowDivRemResult(I256) {
        if (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE)) {
            return OverflowDivRemResult(I256){
                .quot = I256.MIN,
                .rem = I256.ZERO,
                .overflow = true,
            };
        }
        const dm = _.wrappingDivRem(rhs);
        return OverflowDivRemResult(I256){
            .quot = dm.quot,
            .rem = dm.rem,
            .overflow = false,
        };
    }

    pub fn overflowingDiv(rhs: I256): OverflowResult(I256) {
        const res = _.overflowingDivRem(rhs);
        return OverflowResult(I256){ .value = res.quot, .overflow = res.overflow };
    }

    pub fn overflowingRem(rhs: I256): OverflowResult(I256) {
        const res = _.overflowingDivRem(rhs);
        return OverflowResult(I256){ .value = res.rem, .overflow = res.overflow };
    }

    pub fn overflowingDivRemEuclid(rhs: I256): OverflowDivRemResult(I256) {
        if (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE)) {
            return OverflowDivRemResult(I256){
                .quot = I256.MIN,
                .rem = I256.ZERO,
                .overflow = true,
            };
        }
        const dm = _.wrappingDivRemEuclid(rhs);
        return OverflowDivRemResult(I256){
            .quot = dm.quot,
            .rem = dm.rem,
            .overflow = false,
        };
    }

    pub fn overflowingDivEuclid(rhs: I256): OverflowResult(I256) {
        const res = _.overflowingDivRemEuclid(rhs);
        return OverflowResult(I256){ .value = res.quot, .overflow = res.overflow };
    }

    pub fn overflowingRemEuclid(rhs: I256): OverflowResult(I256) {
        const res = _.overflowingDivRemEuclid(rhs);
        return OverflowResult(I256){ .value = res.rem, .overflow = res.overflow };
    }

    pub fn overflowingNeg(): OverflowResult(I256) {
        return OverflowResult(I256){
            .value = _.wrappingNeg(),
            .overflow = _.eql(I256.MIN),
        };
    }

    pub fn overflowingAbs(): OverflowResult(I256) {
        return OverflowResult(I256){
            .value = _.wrappingAbs(),
            .overflow = _.eql(I256.MIN),
        };
    }

    pub fn overflowingShl(rhs: u32): OverflowResult(I256) {
        return OverflowResult(I256){
            .value = _.wrappingShl(rhs),
            .overflow = rhs >= 256,
        };
    }

    pub fn overflowingShr(rhs: u32): OverflowResult(I256) {
        return OverflowResult(I256){
            .value = _.wrappingShr(rhs),
            .overflow = rhs >= 256,
        };
    }

    pub fn overflowingPow(exp: u32): OverflowResult(I256) {
        if (exp == 0) {
            return OverflowResult(I256){ .value = I256.ONE, .overflow = false };
        }
        let base = _;
        let acc = I256.ONE;
        let overflowed = false;
        let e = exp;
        while (e > 1) {
            if ((e & 1) == 1) {
                const m = acc.overflowingMul(base);
                acc = m.value;
                overflowed = overflowed || m.overflow;
            }
            e >>= 1;
            const sq = base.overflowingMul(base);
            base = sq.value;
            overflowed = overflowed || sq.overflow;
        }
        const final_m = acc.overflowingMul(base);
        return OverflowResult(I256){
            .value = final_m.value,
            .overflow = overflowed || final_m.overflow,
        };
    }

    // ========================================================================
    // Checked arithmetic (`checked_*`)
    // ========================================================================

    pub fn checkedAdd(rhs: I256): I256? {
        const res = _.overflowingAdd(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedAddUnsigned(rhs: U256): I256? {
        const res = _.overflowingAddUnsigned(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedSub(rhs: I256): I256? {
        const res = _.overflowingSub(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedSubUnsigned(rhs: U256): I256? {
        const res = _.overflowingSubUnsigned(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedMul(rhs: I256): I256? {
        const res = _.overflowingMul(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedDivRem(rhs: I256): DivRemResult(I256)? {
        if (rhs.isZero() || (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE))) {
            return null;
        }
        return _.wrappingDivRem(rhs);
    }

    pub fn checkedDiv(rhs: I256): I256? {
        const dm = _.checkedDivRem(rhs) ?? return null;
        return dm.quot;
    }

    pub fn checkedRem(rhs: I256): I256? {
        const dm = _.checkedDivRem(rhs) ?? return null;
        return dm.rem;
    }

    pub fn checkedDivRemEuclid(rhs: I256): DivRemResult(I256)? {
        if (rhs.isZero() || (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE))) {
            return null;
        }
        return _.wrappingDivRemEuclid(rhs);
    }

    pub fn checkedDivEuclid(rhs: I256): I256? {
        const dm = _.checkedDivRemEuclid(rhs) ?? return null;
        return dm.quot;
    }

    pub fn checkedRemEuclid(rhs: I256): I256? {
        const dm = _.checkedDivRemEuclid(rhs) ?? return null;
        return dm.rem;
    }

    pub fn checkedNeg(): I256? {
        if (_.eql(I256.MIN)) { return null; }
        return _.wrappingNeg();
    }

    pub fn checkedAbs(): I256? {
        if (_.eql(I256.MIN)) { return null; }
        return _.wrappingAbs();
    }

    pub fn checkedShl(rhs: u32): I256? {
        if (rhs >= 256) { return null; }
        return _.wrappingShl(rhs);
    }

    pub fn checkedShr(rhs: u32): I256? {
        if (rhs >= 256) { return null; }
        return _.wrappingShr(rhs);
    }

    pub fn checkedPow(exp: u32): I256? {
        if (exp == 0) {
            return I256.ONE;
        }
        let base = _;
        let acc = I256.ONE;
        let e = exp;
        while (e > 1) {
            if ((e & 1) == 1) {
                acc = acc.checkedMul(base) ?? return null;
            }
            e >>= 1;
            base = base.checkedMul(base) ?? return null;
        }
        return acc.checkedMul(base);
    }

    // ========================================================================
    // Saturating arithmetic (`saturating_*`)
    // ========================================================================

    pub fn saturatingAdd(rhs: I256): I256 {
        const res = _.overflowingAdd(rhs);
        if (!res.overflow) { return res.value; }
        return if (rhs.isNegative()) I256.MIN else I256.MAX;
    }

    pub fn saturatingAddUnsigned(rhs: U256): I256 {
        return _.checkedAddUnsigned(rhs) ?? I256.MAX;
    }

    pub fn saturatingSub(rhs: I256): I256 {
        const res = _.overflowingSub(rhs);
        if (!res.overflow) { return res.value; }
        return if (rhs.isNegative()) I256.MAX else I256.MIN;
    }

    pub fn saturatingSubUnsigned(rhs: U256): I256 {
        return _.checkedSubUnsigned(rhs) ?? I256.MIN;
    }

    pub fn saturatingNeg(): I256 {
        return _.checkedNeg() ?? I256.MAX;
    }

    pub fn saturatingAbs(): I256 {
        return _.checkedAbs() ?? I256.MAX;
    }

    pub fn saturatingMul(rhs: I256): I256 {
        const res = _.overflowingMul(rhs);
        if (!res.overflow) { return res.value; }
        return if (_.isNegative() != rhs.isNegative()) I256.MIN else I256.MAX;
    }

    pub fn saturatingDivRem(rhs: I256): DivRemResult(I256) {
        if (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE)) {
            return DivRemResult(I256){ .quot = I256.MAX, .rem = I256.ZERO };
        }
        return _.wrappingDivRem(rhs);
    }

    pub fn saturatingDiv(rhs: I256): I256 {
        return _.saturatingDivRem(rhs).quot;
    }

    pub fn saturatingDivRemEuclid(rhs: I256): DivRemResult(I256) {
        if (_.eql(I256.MIN) && rhs.eql(I256.MINUS_ONE)) {
            return DivRemResult(I256){ .quot = I256.MAX, .rem = I256.ZERO };
        }
        return _.wrappingDivRemEuclid(rhs);
    }

    pub fn saturatingPow(exp: u32): I256 {
        if (v := _.checkedPow(exp)) {
            return v;
        }
        if (_.isNegative() && (exp & 1) == 1) {
            return I256.MIN;
        }
        return I256.MAX;
    }

    // ========================================================================
    // Standard & extended arithmetic
    // ========================================================================

    pub fn add(rhs: I256): I256 {
        return _.wrappingAdd(rhs);
    }

    pub fn sub(rhs: I256): I256 {
        return _.wrappingSub(rhs);
    }

    pub fn mul(rhs: I256): I256 {
        return _.wrappingMul(rhs);
    }

    pub fn div(rhs: I256): I256 {
        return _.wrappingDiv(rhs);
    }

    pub fn rem(rhs: I256): I256 {
        return _.wrappingRem(rhs);
    }

    pub fn divRem(rhs: I256): DivRemResult(I256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn divEuclid(rhs: I256): I256 {
        return _.wrappingDivEuclid(rhs);
    }

    pub fn remEuclid(rhs: I256): I256 {
        return _.wrappingRemEuclid(rhs);
    }

    pub fn divRemEuclid(rhs: I256): DivRemResult(I256) {
        return _.wrappingDivRemEuclid(rhs);
    }

    pub fn neg(): I256 {
        return _.wrappingNeg();
    }

    pub fn abs(): I256 {
        return _.wrappingAbs();
    }

    pub fn pow(exp: u32): I256 {
        return _.wrappingPow(exp);
    }

    pub fn shl(rhs: u32): I256 {
        return _.wrappingShl(rhs);
    }

    pub fn shr(rhs: u32): I256 {
        return _.wrappingShr(rhs);
    }

    /// Overflow-free midpoint `(self + rhs) / 2` rounded toward zero (`I256::midpoint`).
    pub fn midpoint(rhs: I256): I256 {
        const a = _.asU256().bitXor(I256.MIN.asU256());
        const b = rhs.asU256().bitXor(I256.MIN.asU256());
        const mid = a.midpoint(b).bitXor(I256.MIN.asU256());
        return I256.fromU256Bits(mid);
    }

    /// Base-2 integer logarithm `floor(log2(self))`, or `null` if `self <= 0`.
    pub fn checkedIlog2(): u32? {
        if (!_.isPositive()) {
            return null;
        }
        return _.asU256().checkedIlog2();
    }

    /// Base-10 integer logarithm `floor(log10(self))`, or `null` if `self <= 0`.
    pub fn checkedIlog10(): u32? {
        if (!_.isPositive()) {
            return null;
        }
        return _.asU256().checkedIlog10();
    }

    /// Arbitrary-base integer logarithm `floor(log_base(self))`, or `null` if `self <= 0` or `base < 2`.
    pub fn checkedIlog(base: I256): u32? {
        if (!_.isPositive() || base.lt(I256.new(2))) {
            return null;
        }
        return _.asU256().checkedIlog(base.asU256());
    }

    /// Compute a 64-bit FNV-1a hash of this `I256`.
    pub fn hash64(): u64 {
        return _.asU256().hash64();
    }
}
