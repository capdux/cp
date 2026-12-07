// 256-bit unsigned integer type `U256` (`crates.io/ethnum@1.5.3/src/uint.rs` & `uint/api.rs`).
// Representation: `[2]u128` in little-endian word order (`words[0]` = low, `words[1]` = high).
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
    WideningMulResult,
    CarryResult,
} from "./error.cp";
import {
    uadd3,
    uaddc,
    uaddCarryIn,
    usub3,
    usubc,
    usubBorrowIn,
    umul3,
    umulc,
    umulWide,
    udivmod4,
    udiv3,
    urem3,
    ushl3,
    ushr3,
    urotl,
    urotr,
    uctz,
    uclz,
    upopcnt,
    ucmp,
    uneg,
    uswapBytes,
    ureverseBits,
    uwordsToNative,
    nativeToUwords,
} from "./intrinsics.cp";

/// A 256-bit unsigned integer (`ethnum::U256`).
pub struct U256 {
    /// Two 128-bit unsigned words: `words[0]` is low 128 bits, `words[1]` is high 128 bits.
    words: [2]u128,

    /// Number of bits in `U256` (256).
    pub const BITS: u32 = 256;

    /// Additive identity `0`.
    pub const ZERO: U256 = U256{ .words = [0, 0] };

    /// Multiplicative identity `1`.
    pub const ONE: U256 = U256{ .words = [1, 0] };

    /// Smallest representable value (`0`).
    pub const MIN: U256 = U256{ .words = [0, 0] };

    /// Largest representable value (`2^256 - 1`).
    pub const MAX: U256 = U256{
        .words = [std.math.maxInt(u128), std.math.maxInt(u128)],
    };

    // ========================================================================
    // Constructors & word/byte accessors
    // ========================================================================

    /// Create a new `U256` from a `u128` value (`U256::new`).
    pub static fn new(value: u128): U256 {
        return U256{ .words = [value, 0] };
    }

    /// Create a `U256` from high and low 128-bit words (`U256::from_words`).
    pub static fn fromWords(hi: u128, lo: u128): U256 {
        return U256{ .words = [lo, hi] };
    }

    /// Create a `U256` from four 64-bit limbs in big-endian order `(w3, w2, w1, w0)`.
    pub static fn fromU64Words(w3: u64, w2: u64, w1: u64, w0: u64): U256 {
        const hi: u128 = (@as(u128, w3) << 64) | @as(u128, w2);
        const lo: u128 = (@as(u128, w1) << 64) | @as(u128, w0);
        return U256{ .words = [lo, hi] };
    }

    /// Create a `U256` from a native Zig/CP `u256`.
    pub static fn fromNative(v: u256): U256 {
        return U256{ .words = nativeToUwords(v) };
    }

    /// Convert this `U256` into a native Zig/CP `u256`.
    pub fn toNative(): u256 {
        return uwordsToNative(_.words);
    }

    /// Split into `(hi, lo)` 128-bit words (`U256::into_words`).
    pub fn intoWords(): struct { hi: u128, lo: u128 } {
        return .{ .hi = _.words[1], .lo = _.words[0] };
    }

    /// Return the low 128-bit word (`U256::low`).
    pub fn low(): u128 {
        return _.words[0];
    }

    /// Return a mutable pointer to the low 128-bit word (`U256::low_mut`).
    pub fn lowMut(*_): *u128 {
        return &_.words[0];
    }

    /// Return the high 128-bit word (`U256::high`).
    pub fn high(): u128 {
        return _.words[1];
    }

    /// Return a mutable pointer to the high 128-bit word (`U256::high_mut`).
    pub fn highMut(*_): *u128 {
        return &_.words[1];
    }

    /// Construct from a `u8`.
    pub static fn fromU8(v: u8): U256 {
        return U256.new(v as u128);
    }

    /// Construct from a `u16`.
    pub static fn fromU16(v: u16): U256 {
        return U256.new(v as u128);
    }

    /// Construct from a `u32`.
    pub static fn fromU32(v: u32): U256 {
        return U256.new(v as u128);
    }

    /// Construct from a `u64`.
    pub static fn fromU64(v: u64): U256 {
        return U256.new(v as u128);
    }

    /// Construct from a `usize`.
    pub static fn fromUsize(v: usize): U256 {
        return U256.new(v as u128);
    }

    /// Construct from a `bool` (`0` or `1`).
    pub static fn fromBool(v: bool): U256 {
        return if (v) U256.ONE else U256.ZERO;
    }

    /// Fallibly construct from a signed `i8`.
    pub static fn tryFromI8(v: i8): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    /// Fallibly construct from a signed `i16`.
    pub static fn tryFromI16(v: i16): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    /// Fallibly construct from a signed `i32`.
    pub static fn tryFromI32(v: i32): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    /// Fallibly construct from a signed `i64`.
    pub static fn tryFromI64(v: i64): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    /// Fallibly construct from a signed `i128`.
    pub static fn tryFromI128(v: i128): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    /// Fallibly construct from a signed `isize`.
    pub static fn tryFromIsize(v: isize): TryFromIntError!U256 {
        if (v < 0) {
            return TryFromIntError.OutOfRange;
        }
        return U256.new(@intCast(v));
    }

    // ========================================================================
    // Byte array conversions (reusing `cap:bin` BE/LE readers & writers)
    // ========================================================================

    /// Create a `U256` from its 32-byte big-endian representation (`U256::from_be_bytes`).
    pub static fn fromBeBytes(bytes: [32]u8): U256 {
        const w3 = readU64BE(&bytes, 0) ?? 0;
        const w2 = readU64BE(&bytes, 8) ?? 0;
        const w1 = readU64BE(&bytes, 16) ?? 0;
        const w0 = readU64BE(&bytes, 24) ?? 0;
        return U256.fromU64Words(w3, w2, w1, w0);
    }

    /// Create a `U256` from a big-endian byte slice of length 32.
    pub static fn fromBeSlice(slice: []const u8): TryFromIntError!U256 {
        if (slice.len != 32) {
            return TryFromIntError.OutOfRange;
        }
        let buf: [32]u8 = undefined;
        @memcpy(&buf, slice);
        return U256.fromBeBytes(buf);
    }

    /// Create a `U256` from its 32-byte little-endian representation (`U256::from_le_bytes`).
    pub static fn fromLeBytes(bytes: [32]u8): U256 {
        const w0 = readU64LE(&bytes, 0) ?? 0;
        const w1 = readU64LE(&bytes, 8) ?? 0;
        const w2 = readU64LE(&bytes, 16) ?? 0;
        const w3 = readU64LE(&bytes, 24) ?? 0;
        return U256.fromU64Words(w3, w2, w1, w0);
    }

    /// Create a `U256` from a little-endian byte slice of length 32.
    pub static fn fromLeSlice(slice: []const u8): TryFromIntError!U256 {
        if (slice.len != 32) {
            return TryFromIntError.OutOfRange;
        }
        let buf: [32]u8 = undefined;
        @memcpy(&buf, slice);
        return U256.fromLeBytes(buf);
    }

    /// Create a `U256` from its 32-byte native-endian representation (`U256::from_ne_bytes`).
    pub static fn fromNeBytes(bytes: [32]u8): U256 {
        return U256.fromLeBytes(bytes);
    }

    /// Return the 32-byte big-endian representation of this `U256` (`U256::to_be_bytes`).
    pub fn toBeBytes(): [32]u8 {
        let out: [32]u8 = undefined;
        const w3: u64 = @truncate(_.words[1] >> 64);
        const w2: u64 = @truncate(_.words[1]);
        const w1: u64 = @truncate(_.words[0] >> 64);
        const w0: u64 = @truncate(_.words[0]);
        * = writeU64BE(&out, 0, w3);
        * = writeU64BE(&out, 8, w2);
        * = writeU64BE(&out, 16, w1);
        * = writeU64BE(&out, 24, w0);
        return out;
    }

    /// Return the 32-byte little-endian representation of this `U256` (`U256::to_le_bytes`).
    pub fn toLeBytes(): [32]u8 {
        let out: [32]u8 = undefined;
        const w0: u64 = @truncate(_.words[0]);
        const w1: u64 = @truncate(_.words[0] >> 64);
        const w2: u64 = @truncate(_.words[1]);
        const w3: u64 = @truncate(_.words[1] >> 64);
        * = writeU64LE(&out, 0, w0);
        * = writeU64LE(&out, 8, w1);
        * = writeU64LE(&out, 16, w2);
        * = writeU64LE(&out, 24, w3);
        return out;
    }

    /// Return the 32-byte native-endian representation (`U256::to_ne_bytes`).
    pub fn toNeBytes(): [32]u8 {
        return _.toLeBytes();
    }

    /// Reverse byte order (`U256::swap_bytes`).
    pub fn swapBytes(): U256 {
        return U256{ .words = uswapBytes(_.words) };
    }

    /// Reverse bit order (`U256::reverse_bits`).
    pub fn reverseBits(): U256 {
        return U256{ .words = ureverseBits(_.words) };
    }

    /// Convert from big-endian to host endianness (`U256::from_be`).
    pub static fn fromBe(x: U256): U256 {
        return x.swapBytes();
    }

    /// Convert from little-endian to host endianness (`U256::from_le`).
    pub static fn fromLe(x: U256): U256 {
        return x;
    }

    /// Convert from host endianness to big-endian (`U256::to_be`).
    pub fn toBe(): U256 {
        return _.swapBytes();
    }

    /// Convert from host endianness to little-endian (`U256::to_le`).
    pub fn toLe(): U256 {
        return _;
    }

    // ========================================================================
    // Truncating & fallible narrowing casts (`as_*`, `tryInto*`)
    // ========================================================================

    pub fn asU8(): u8 {
        return @truncate(_.words[0]);
    }

    pub fn asU16(): u16 {
        return @truncate(_.words[0]);
    }

    pub fn asU32(): u32 {
        return @truncate(_.words[0]);
    }

    pub fn asU64(): u64 {
        return @truncate(_.words[0]);
    }

    pub fn asU128(): u128 {
        return _.words[0];
    }

    pub fn asUsize(): usize {
        return @truncate(_.words[0]);
    }

    pub fn asI8(): i8 {
        return @bitCast(_.asU8());
    }

    pub fn asI16(): i16 {
        return @bitCast(_.asU16());
    }

    pub fn asI32(): i32 {
        return @bitCast(_.asU32());
    }

    pub fn asI64(): i64 {
        return @bitCast(_.asU64());
    }

    pub fn asI128(): i128 {
        return @bitCast(_.words[0]);
    }

    pub fn asIsize(): isize {
        return @bitCast(_.asUsize());
    }

    /// Lossy conversion to `f64` (`U256::as_f64`).
    pub fn asF64(): f64 {
        return @floatFromInt(_.toNative());
    }

    /// Lossy conversion to `f32` (`U256::as_f32`).
    pub fn asF32(): f32 {
        return @floatFromInt(_.toNative());
    }

    /// Truncating conversion from `f64` (`U256::from_f64`). Clamps negatives/NaN to `0` and >= 2^256 to `MAX`.
    pub static fn fromF64(v: f64): U256 {
        if (std.math.isNan(v) || v <= 0.0) {
            return U256.ZERO;
        }
        if (std.math.isInf(v)) {
            return U256.MAX;
        }
        const limit: f64 = 1.15792089237316195423570985008687907853269984665640564039457584007913129639936e77;
        if (v >= limit) {
            return U256.MAX;
        }
        const n: u256 = @intFromFloat(v);
        return U256.fromNative(n);
    }

    /// Truncating conversion from `f32` (`U256::from_f32`).
    pub static fn fromF32(v: f32): U256 {
        return U256.fromF64(@floatCast(v));
    }

    pub fn tryIntoU8(): TryFromIntError!u8 {
        if (_.words[1] != 0 || _.words[0] > std.math.maxInt(u8)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoU16(): TryFromIntError!u16 {
        if (_.words[1] != 0 || _.words[0] > std.math.maxInt(u16)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoU32(): TryFromIntError!u32 {
        if (_.words[1] != 0 || _.words[0] > std.math.maxInt(u32)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoU64(): TryFromIntError!u64 {
        if (_.words[1] != 0 || _.words[0] > std.math.maxInt(u64)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoU128(): TryFromIntError!u128 {
        if (_.words[1] != 0) {
            return TryFromIntError.OutOfRange;
        }
        return _.words[0];
    }

    pub fn tryIntoUsize(): TryFromIntError!usize {
        if (_.words[1] != 0 || _.words[0] > std.math.maxInt(usize)) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoI8(): TryFromIntError!i8 {
        if (_.words[1] != 0 || _.words[0] > @as(u128, @intCast(std.math.maxInt(i8)))) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoI16(): TryFromIntError!i16 {
        if (_.words[1] != 0 || _.words[0] > @as(u128, @intCast(std.math.maxInt(i16)))) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoI32(): TryFromIntError!i32 {
        if (_.words[1] != 0 || _.words[0] > @as(u128, @intCast(std.math.maxInt(i32)))) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoI64(): TryFromIntError!i64 {
        if (_.words[1] != 0 || _.words[0] > @as(u128, @intCast(std.math.maxInt(i64)))) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    pub fn tryIntoI128(): TryFromIntError!i128 {
        if (_.words[1] != 0 || _.words[0] > @as(u128, @intCast(std.math.maxInt(i128)))) {
            return TryFromIntError.OutOfRange;
        }
        return @intCast(_.words[0]);
    }

    // ========================================================================
    // Comparisons & ordering
    // ========================================================================

    pub fn isZero(): bool {
        return _.words[0] == 0 && _.words[1] == 0;
    }

    pub fn eql(other: U256): bool {
        return _.words[0] == other.words[0] && _.words[1] == other.words[1];
    }

    pub fn cmp(other: U256): Ordering {
        const c = ucmp(_.words, other.words);
        if (c < 0) { return Ordering.Less; }
        if (c > 0) { return Ordering.Greater; }
        return Ordering.Equal;
    }

    pub fn lt(other: U256): bool {
        return ucmp(_.words, other.words) < 0;
    }

    pub fn le(other: U256): bool {
        return ucmp(_.words, other.words) <= 0;
    }

    pub fn gt(other: U256): bool {
        return ucmp(_.words, other.words) > 0;
    }

    pub fn ge(other: U256): bool {
        return ucmp(_.words, other.words) >= 0;
    }

    pub fn min(other: U256): U256 {
        return if (_.le(other)) _ else other;
    }

    pub fn max(other: U256): U256 {
        return if (_.ge(other)) _ else other;
    }

    pub fn clamp(lo: U256, hi: U256): U256 {
        if (_.lt(lo)) { return lo; }
        if (_.gt(hi)) { return hi; }
        return _;
    }

    // ========================================================================
    // Bitwise operations & bit inspection
    // ========================================================================

    pub fn bitAnd(rhs: U256): U256 {
        return U256{ .words = [_.words[0] & rhs.words[0], _.words[1] & rhs.words[1]] };
    }

    pub fn bitOr(rhs: U256): U256 {
        return U256{ .words = [_.words[0] | rhs.words[0], _.words[1] | rhs.words[1]] };
    }

    pub fn bitXor(rhs: U256): U256 {
        return U256{ .words = [_.words[0] ^ rhs.words[0], _.words[1] ^ rhs.words[1]] };
    }

    pub fn bitNot(): U256 {
        return U256{ .words = [~_.words[0], ~_.words[1]] };
    }

    /// Return the number of ones in the binary representation (`U256::count_ones`).
    pub fn countOnes(): u32 {
        return upopcnt(_.words);
    }

    /// Return the number of zeros in the binary representation (`U256::count_zeros`).
    pub fn countZeros(): u32 {
        return 256 - upopcnt(_.words);
    }

    /// Return the number of leading zeros (`U256::leading_zeros`).
    pub fn leadingZeros(): u32 {
        return uclz(_.words);
    }

    /// Return the number of trailing zeros (`U256::trailing_zeros`).
    pub fn trailingZeros(): u32 {
        return uctz(_.words);
    }

    /// Return the number of leading ones (`U256::leading_ones`).
    pub fn leadingOnes(): u32 {
        return _.bitNot().leadingZeros();
    }

    /// Return the number of trailing ones (`U256::trailing_ones`).
    pub fn trailingOnes(): u32 {
        return _.bitNot().trailingZeros();
    }

    /// Return the bit-length (`256 - leadingZeros()`).
    pub fn bitLength(): u32 {
        return 256 - _.leadingZeros();
    }

    /// Rotate bits left by `n` (`U256::rotate_left`).
    pub fn rotateLeft(n: u32): U256 {
        return U256{ .words = urotl(_.words, n) };
    }

    /// Rotate bits right by `n` (`U256::rotate_right`).
    pub fn rotateRight(n: u32): U256 {
        return U256{ .words = urotr(_.words, n) };
    }

    /// Returns `true` if `self` is a power of two (`U256::is_power_of_two`).
    pub fn isPowerOfTwo(): bool {
        return _.countOnes() == 1;
    }

    /// Returns the smallest power of two >= `self`, or `null` on overflow (`U256::checked_next_power_of_two`).
    pub fn checkedNextPowerOfTwo(): U256? {
        if (_.le(U256.ONE)) {
            return U256.ONE;
        }
        const prev = _.wrappingSub(U256.ONE);
        const lz = prev.leadingZeros();
        if (lz == 0) {
            return null;
        }
        return U256.ONE.wrappingShl(256 - lz);
    }

    /// Returns the smallest power of two >= `self` (wraps to `0` on overflow).
    pub fn nextPowerOfTwo(): U256 {
        return _.checkedNextPowerOfTwo() ?? U256.ZERO;
    }

    // ========================================================================
    // Wrapping arithmetic (`wrapping_*`)
    // ========================================================================

    pub fn wrappingAdd(rhs: U256): U256 {
        return U256{ .words = uadd3(_.words, rhs.words) };
    }

    pub fn wrappingSub(rhs: U256): U256 {
        return U256{ .words = usub3(_.words, rhs.words) };
    }

    pub fn wrappingMul(rhs: U256): U256 {
        return U256{ .words = umul3(_.words, rhs.words) };
    }

    pub fn wrappingDiv(rhs: U256): U256 {
        return U256{ .words = udiv3(_.words, rhs.words) };
    }

    pub fn wrappingRem(rhs: U256): U256 {
        return U256{ .words = urem3(_.words, rhs.words) };
    }

    pub fn wrappingDivRem(rhs: U256): DivRemResult(U256) {
        const dm = udivmod4(_.words, rhs.words);
        return DivRemResult(U256){
            .quot = U256{ .words = dm.quot },
            .rem = U256{ .words = dm.rem },
        };
    }

    pub fn wrappingDivEuclid(rhs: U256): U256 {
        return _.wrappingDiv(rhs);
    }

    pub fn wrappingRemEuclid(rhs: U256): U256 {
        return _.wrappingRem(rhs);
    }

    pub fn wrappingDivRemEuclid(rhs: U256): DivRemResult(U256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn wrappingNeg(): U256 {
        return U256{ .words = uneg(_.words) };
    }

    pub fn wrappingShl(rhs: u32): U256 {
        return U256{ .words = ushl3(_.words, rhs) };
    }

    pub fn wrappingShr(rhs: u32): U256 {
        return U256{ .words = ushr3(_.words, rhs) };
    }

    pub fn wrappingPow(exp: u32): U256 {
        if (exp == 0) {
            return U256.ONE;
        }
        let base = _;
        let acc = U256.ONE;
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

    pub fn overflowingAdd(rhs: U256): OverflowResult(U256) {
        const res = uaddc(_.words, rhs.words);
        return OverflowResult(U256){
            .value = U256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingSub(rhs: U256): OverflowResult(U256) {
        const res = usubc(_.words, rhs.words);
        return OverflowResult(U256){
            .value = U256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingMul(rhs: U256): OverflowResult(U256) {
        const res = umulc(_.words, rhs.words);
        return OverflowResult(U256){
            .value = U256{ .words = res.words },
            .overflow = res.overflow,
        };
    }

    pub fn overflowingDiv(rhs: U256): OverflowResult(U256) {
        return OverflowResult(U256){
            .value = _.wrappingDiv(rhs),
            .overflow = false,
        };
    }

    pub fn overflowingRem(rhs: U256): OverflowResult(U256) {
        return OverflowResult(U256){
            .value = _.wrappingRem(rhs),
            .overflow = false,
        };
    }

    pub fn overflowingDivRem(rhs: U256): OverflowDivRemResult(U256) {
        const dm = _.wrappingDivRem(rhs);
        return OverflowDivRemResult(U256){
            .quot = dm.quot,
            .rem = dm.rem,
            .overflow = false,
        };
    }

    pub fn overflowingDivEuclid(rhs: U256): OverflowResult(U256) {
        return _.overflowingDiv(rhs);
    }

    pub fn overflowingRemEuclid(rhs: U256): OverflowResult(U256) {
        return _.overflowingRem(rhs);
    }

    pub fn overflowingDivRemEuclid(rhs: U256): OverflowDivRemResult(U256) {
        return _.overflowingDivRem(rhs);
    }

    pub fn overflowingNeg(): OverflowResult(U256) {
        return U256.ZERO.overflowingSub(_);
    }

    pub fn overflowingShl(rhs: u32): OverflowResult(U256) {
        return OverflowResult(U256){
            .value = _.wrappingShl(rhs),
            .overflow = rhs >= 256,
        };
    }

    pub fn overflowingShr(rhs: u32): OverflowResult(U256) {
        return OverflowResult(U256){
            .value = _.wrappingShr(rhs),
            .overflow = rhs >= 256,
        };
    }

    pub fn overflowingPow(exp: u32): OverflowResult(U256) {
        if (exp == 0) {
            return OverflowResult(U256){ .value = U256.ONE, .overflow = false };
        }
        let base = _;
        let acc = U256.ONE;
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
        return OverflowResult(U256){
            .value = final_m.value,
            .overflow = overflowed || final_m.overflow,
        };
    }

    // ========================================================================
    // Checked arithmetic (`checked_*`)
    // ========================================================================

    pub fn checkedAdd(rhs: U256): U256? {
        const res = _.overflowingAdd(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedSub(rhs: U256): U256? {
        const res = _.overflowingSub(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedMul(rhs: U256): U256? {
        const res = _.overflowingMul(rhs);
        if (res.overflow) { return null; }
        return res.value;
    }

    pub fn checkedDiv(rhs: U256): U256? {
        if (rhs.isZero()) { return null; }
        return _.wrappingDiv(rhs);
    }

    pub fn checkedRem(rhs: U256): U256? {
        if (rhs.isZero()) { return null; }
        return _.wrappingRem(rhs);
    }

    pub fn checkedDivRem(rhs: U256): DivRemResult(U256)? {
        if (rhs.isZero()) { return null; }
        return _.wrappingDivRem(rhs);
    }

    pub fn checkedDivEuclid(rhs: U256): U256? {
        return _.checkedDiv(rhs);
    }

    pub fn checkedRemEuclid(rhs: U256): U256? {
        return _.checkedRem(rhs);
    }

    pub fn checkedDivRemEuclid(rhs: U256): DivRemResult(U256)? {
        return _.checkedDivRem(rhs);
    }

    pub fn checkedNeg(): U256? {
        if (_.isZero()) { return U256.ZERO; }
        return null;
    }

    pub fn checkedShl(rhs: u32): U256? {
        if (rhs >= 256) { return null; }
        return _.wrappingShl(rhs);
    }

    pub fn checkedShr(rhs: u32): U256? {
        if (rhs >= 256) { return null; }
        return _.wrappingShr(rhs);
    }

    pub fn checkedPow(exp: u32): U256? {
        if (exp == 0) {
            return U256.ONE;
        }
        let base = _;
        let acc = U256.ONE;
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

    pub fn saturatingAdd(rhs: U256): U256 {
        return _.checkedAdd(rhs) ?? U256.MAX;
    }

    pub fn saturatingSub(rhs: U256): U256 {
        return _.checkedSub(rhs) ?? U256.ZERO;
    }

    pub fn saturatingMul(rhs: U256): U256 {
        return _.checkedMul(rhs) ?? U256.MAX;
    }

    pub fn saturatingDiv(rhs: U256): U256 {
        return _.wrappingDiv(rhs);
    }

    pub fn saturatingDivRem(rhs: U256): DivRemResult(U256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn saturatingDivRemEuclid(rhs: U256): DivRemResult(U256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn saturatingPow(exp: u32): U256 {
        return _.checkedPow(exp) ?? U256.MAX;
    }

    // ========================================================================
    // Standard & extended arithmetic (`add`, `sub`, `mul`, `div`, `rem`, `ilog`, `isqrt`, etc.)
    // ========================================================================

    pub fn add(rhs: U256): U256 {
        return _.wrappingAdd(rhs);
    }

    pub fn sub(rhs: U256): U256 {
        return _.wrappingSub(rhs);
    }

    pub fn mul(rhs: U256): U256 {
        return _.wrappingMul(rhs);
    }

    pub fn div(rhs: U256): U256 {
        return _.wrappingDiv(rhs);
    }

    pub fn rem(rhs: U256): U256 {
        return _.wrappingRem(rhs);
    }

    pub fn divRem(rhs: U256): DivRemResult(U256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn divEuclid(rhs: U256): U256 {
        return _.wrappingDiv(rhs);
    }

    pub fn remEuclid(rhs: U256): U256 {
        return _.wrappingRem(rhs);
    }

    pub fn divRemEuclid(rhs: U256): DivRemResult(U256) {
        return _.wrappingDivRem(rhs);
    }

    pub fn pow(exp: u32): U256 {
        return _.wrappingPow(exp);
    }

    pub fn shl(rhs: u32): U256 {
        return _.wrappingShl(rhs);
    }

    pub fn shr(rhs: u32): U256 {
        return _.wrappingShr(rhs);
    }

    /// Absolute difference `|self - other|` without overflow (`U256::abs_diff`).
    pub fn absDiff(other: U256): U256 {
        if (_.ge(other)) {
            return _.wrappingSub(other);
        }
        return other.wrappingSub(_);
    }

    /// Carrying addition `self + rhs + carry` (`U256::carrying_add`).
    pub fn carryingAdd(rhs: U256, carry: bool): CarryResult(U256) {
        const res = uaddCarryIn(_.words, rhs.words, carry);
        return CarryResult(U256){
            .value = U256{ .words = res.words },
            .carry = res.overflow,
        };
    }

    /// Borrowing subtraction `self - rhs - borrow` (`U256::borrowing_sub`).
    pub fn borrowingSub(rhs: U256, borrow: bool): CarryResult(U256) {
        const res = usubBorrowIn(_.words, rhs.words, borrow);
        return CarryResult(U256){
            .value = U256{ .words = res.words },
            .carry = res.overflow,
        };
    }

    /// Full 256x256 -> 512-bit widening multiplication (`U256::widening_mul`).
    pub fn wideningMul(rhs: U256): WideningMulResult(U256) {
        const full = umulWide(_.words, rhs.words);
        return WideningMulResult(U256){
            .low = U256{ .words = full.low },
            .high = U256{ .words = full.high },
        };
    }

    /// Ceiling division `ceil(self / rhs)` (`U256::div_ceil`).
    pub fn divCeil(rhs: U256): U256 {
        const dm = _.wrappingDivRem(rhs);
        if (!dm.rem.isZero()) {
            return dm.quot.wrappingAdd(U256.ONE);
        }
        return dm.quot;
    }

    /// Next multiple of `rhs` greater than or equal to `self` (`U256::checked_next_multiple_of`).
    pub fn checkedNextMultipleOf(rhs: U256): U256? {
        if (rhs.isZero()) {
            return null;
        }
        const r = _.wrappingRem(rhs);
        if (r.isZero()) {
            return _;
        }
        return _.checkedAdd(rhs.wrappingSub(r));
    }

    /// Overflow-free midpoint `(self + rhs) / 2` rounded down (`U256::midpoint`).
    pub fn midpoint(rhs: U256): U256 {
        const both = _.bitAnd(rhs);
        const diff = _.bitXor(rhs).wrappingShr(1);
        return both.wrappingAdd(diff);
    }

    /// Base-2 integer logarithm `floor(log2(self))`, or `null` if `self == 0` (`U256::checked_ilog2`).
    pub fn checkedIlog2(): u32? {
        if (_.isZero()) {
            return null;
        }
        return 255 - _.leadingZeros();
    }

    /// Base-10 integer logarithm `floor(log10(self))`, or `null` if `self == 0` (`U256::checked_ilog10`).
    pub fn checkedIlog10(): u32? {
        if (_.isZero()) {
            return null;
        }
        let n = _;
        let count: u32 = 0;
        const ten = U256.new(10);
        while (n.ge(ten)) {
            n = n.wrappingDiv(ten);
            count += 1;
        }
        return count;
    }

    /// Arbitrary-base integer logarithm `floor(log_base(self))`, or `null` if `self == 0` or `base < 2`.
    pub fn checkedIlog(base: U256): u32? {
        if (_.isZero() || base.lt(U256.new(2))) {
            return null;
        }
        let n = _;
        let count: u32 = 0;
        while (n.ge(base)) {
            n = n.wrappingDiv(base);
            count += 1;
        }
        return count;
    }

    /// Integer square root `floor(sqrt(self))` using Newton-Raphson iteration (`U256::isqrt`).
    pub fn isqrt(): U256 {
        if (_.le(U256.ONE)) {
            return _;
        }
        const shift = (_.bitLength() + 1) / 2;
        let x0 = U256.ONE.wrappingShl(shift);
        while (true) {
            const x1 = x0.wrappingAdd(_.wrappingDiv(x0)).wrappingShr(1);
            if (x1.ge(x0)) {
                return x0;
            }
            x0 = x1;
        }
    }

    /// Compute a 64-bit FNV-1a hash of this `U256`.
    pub fn hash64(): u64 {
        const prime: u64 = 1099511628211;
        let h: u64 = 14695981039346656037;
        const bytes = _.toLeBytes();
        for (i of 0..32) {
            h = (h ^ (bytes[i] as u64)) *% prime;
        }
        return h;
    }
}
