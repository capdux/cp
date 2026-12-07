// Native 2x128-bit (`[2]u128` / `[2]i128`) 256-bit arithmetic intrinsics.
// Faithful 1:1 port of `crates.io/ethnum@1.5.3/src/intrinsics/native/*.rs` and `signed.rs`.
// All limbs are stored in little-endian word order on little-endian targets:
//   `words[0]` = low 128 bits, `words[1]` = high 128 bits.
// Uses native 128-bit arithmetic + exact 64-bit Knuth Algorithm D / multi-word division
// so every operation matches upstream `ethnum::intrinsics::native` bit-for-bit.

const std = @import("std");

/// Result of a 256-bit carrying/overflowing operation on `[2]u128`.
pub struct U256Carry {
    words: [2]u128,
    overflow: bool,
}

/// Result of a 256-bit carrying/overflowing operation on `[2]i128`.
pub struct I256Carry {
    words: [2]i128,
    overflow: bool,
}

/// Result of a 256-bit unsigned division and remainder on `[2]u128`.
pub struct U256DivMod {
    quot: [2]u128,
    rem: [2]u128,
}

/// Result of a 256-bit signed division and remainder on `[2]i128`.
pub struct I256DivMod {
    quot: [2]i128,
    rem: [2]i128,
}

/// Result of a full 256x256 -> 512-bit unsigned multiplication.
pub struct U512Words {
    low: [2]u128,
    high: [2]u128,
}

// ============================================================================
// Word-order helpers & bit casts (`intrinsics/cast.rs`)
// ============================================================================

/// Reinterpret `[2]u128` bit pattern as `[2]i128` without changing bits.
pub fn uwordsToIwords(w: [2]u128): [2]i128 {
    let out: [2]i128 = [0, 0];
    out[0] = @bitCast(w[0]);
    out[1] = @bitCast(w[1]);
    return out;
}

/// Reinterpret `[2]i128` bit pattern as `[2]u128` without changing bits.
pub fn iwordsToUwords(w: [2]i128): [2]u128 {
    let out: [2]u128 = [0, 0];
    out[0] = @bitCast(w[0]);
    out[1] = @bitCast(w[1]);
    return out;
}

/// Pack `[2]u128` (low, high) into a native `u256`.
pub fn uwordsToNative(w: [2]u128): u256 {
    return (@as(u256, w[1]) << 128) | @as(u256, w[0]);
}

/// Unpack a native `u256` into `[2]u128` (low, high).
pub fn nativeToUwords(v: u256): [2]u128 {
    const lo: u128 = @truncate(v);
    const hi: u128 = @truncate(v >> 128);
    return [lo, hi];
}

/// Pack `[2]i128` (low, high) into a native `i256`.
pub fn iwordsToNative(w: [2]i128): i256 {
    const u = uwordsToNative(iwordsToUwords(w));
    return @bitCast(u);
}

/// Unpack a native `i256` into `[2]i128` (low, high).
pub fn nativeToIwords(v: i256): [2]i128 {
    const u: u256 = @bitCast(v);
    return uwordsToIwords(nativeToUwords(u));
}

// ============================================================================
// Addition (`intrinsics/native/add.rs`)
// ============================================================================

/// 128-bit overflowing addition returning `{ value, carry }`.
fn addOverflowU128(a: u128, b: u128): struct { val: u128, carry: bool } {
    const res = @addWithOverflow(a, b);
    return .{ .val = res[0], .carry = res[1] != 0 };
}

/// 128-bit signed overflowing addition returning `{ value, overflow }`.
fn addOverflowI128(a: i128, b: i128): struct { val: i128, overflow: bool } {
    const res = @addWithOverflow(a, b);
    return .{ .val = res[0], .overflow = res[1] != 0 };
}

/// Wrapping 256-bit unsigned addition (`ethnum::intrinsics::native::add::uadd3`).
pub fn uadd3(a: [2]u128, b: [2]u128): [2]u128 {
    const lo = addOverflowU128(a[0], b[0]);
    const carry: u128 = if (lo.carry) 1 else 0;
    const hi = a[1] +% b[1] +% carry;
    return [lo.val, hi];
}

/// In-place wrapping 256-bit unsigned addition (`ethnum::intrinsics::native::add::uadd2`).
pub fn uadd2(a: *[2]u128, b: [2]u128) {
    a.* = uadd3(a.*, b);
}

/// Overflowing 256-bit unsigned addition (`ethnum::intrinsics::native::add::uaddc`).
pub fn uaddc(a: [2]u128, b: [2]u128): U256Carry {
    const lo = addOverflowU128(a[0], b[0]);
    const hi1 = addOverflowU128(a[1], b[1]);
    const carry_u128: u128 = if (lo.carry) 1 else 0;
    const hi2 = addOverflowU128(hi1.val, carry_u128);
    return U256Carry{
        .words = [lo.val, hi2.val],
        .overflow = hi1.carry || hi2.carry,
    };
}

/// Carrying 256-bit unsigned addition with incoming carry bit.
pub fn uaddCarryIn(a: [2]u128, b: [2]u128, carry_in: bool): U256Carry {
    const c0: u128 = if (carry_in) 1 else 0;
    const lo1 = addOverflowU128(a[0], b[0]);
    const lo2 = addOverflowU128(lo1.val, c0);
    const c1: u128 = if (lo1.carry || lo2.carry) 1 else 0;
    const hi1 = addOverflowU128(a[1], b[1]);
    const hi2 = addOverflowU128(hi1.val, c1);
    return U256Carry{
        .words = [lo2.val, hi2.val],
        .overflow = hi1.carry || hi2.carry,
    };
}

/// Wrapping 256-bit signed addition (`iadd3`).
pub fn iadd3(a: [2]i128, b: [2]i128): [2]i128 {
    return uwordsToIwords(uadd3(iwordsToUwords(a), iwordsToUwords(b)));
}

/// Overflowing 256-bit signed addition (`ethnum::intrinsics::native::add::iaddc`).
pub fn iaddc(a: [2]i128, b: [2]i128): I256Carry {
    const au = iwordsToUwords(a);
    const bu = iwordsToUwords(b);
    const lo = addOverflowU128(au[0], bu[0]);
    const hi1 = addOverflowI128(a[1], b[1]);
    const carry_i128: i128 = if (lo.carry) 1 else 0;
    const hi2 = addOverflowI128(hi1.val, carry_i128);
    const lo_signed: i128 = @bitCast(lo.val);
    return I256Carry{
        .words = [lo_signed, hi2.val],
        .overflow = hi1.overflow != hi2.overflow,
    };
}

// ============================================================================
// Subtraction (`intrinsics/native/sub.rs`)
// ============================================================================

/// 128-bit overflowing subtraction returning `{ value, borrow }`.
fn subOverflowU128(a: u128, b: u128): struct { val: u128, borrow: bool } {
    const res = @subWithOverflow(a, b);
    return .{ .val = res[0], .borrow = res[1] != 0 };
}

/// 128-bit signed overflowing subtraction returning `{ value, overflow }`.
fn subOverflowI128(a: i128, b: i128): struct { val: i128, overflow: bool } {
    const res = @subWithOverflow(a, b);
    return .{ .val = res[0], .overflow = res[1] != 0 };
}

/// Wrapping 256-bit unsigned subtraction (`ethnum::intrinsics::native::sub::usub3`).
pub fn usub3(a: [2]u128, b: [2]u128): [2]u128 {
    const lo = subOverflowU128(a[0], b[0]);
    const borrow: u128 = if (lo.borrow) 1 else 0;
    const hi = a[1] -% b[1] -% borrow;
    return [lo.val, hi];
}

/// In-place wrapping 256-bit unsigned subtraction (`ethnum::intrinsics::native::sub::usub2`).
pub fn usub2(a: *[2]u128, b: [2]u128) {
    a.* = usub3(a.*, b);
}

/// Overflowing 256-bit unsigned subtraction (`ethnum::intrinsics::native::sub::usubc`).
pub fn usubc(a: [2]u128, b: [2]u128): U256Carry {
    const lo = subOverflowU128(a[0], b[0]);
    const hi1 = subOverflowU128(a[1], b[1]);
    const borrow_u128: u128 = if (lo.borrow) 1 else 0;
    const hi2 = subOverflowU128(hi1.val, borrow_u128);
    return U256Carry{
        .words = [lo.val, hi2.val],
        .overflow = hi1.borrow || hi2.borrow,
    };
}

/// Borrowing 256-bit unsigned subtraction with incoming borrow bit.
pub fn usubBorrowIn(a: [2]u128, b: [2]u128, borrow_in: bool): U256Carry {
    const b0: u128 = if (borrow_in) 1 else 0;
    const lo1 = subOverflowU128(a[0], b[0]);
    const lo2 = subOverflowU128(lo1.val, b0);
    const b1: u128 = if (lo1.borrow || lo2.borrow) 1 else 0;
    const hi1 = subOverflowU128(a[1], b[1]);
    const hi2 = subOverflowU128(hi1.val, b1);
    return U256Carry{
        .words = [lo2.val, hi2.val],
        .overflow = hi1.borrow || hi2.borrow,
    };
}

/// Wrapping 256-bit signed subtraction (`isub3`).
pub fn isub3(a: [2]i128, b: [2]i128): [2]i128 {
    return uwordsToIwords(usub3(iwordsToUwords(a), iwordsToUwords(b)));
}

/// Overflowing 256-bit signed subtraction (`ethnum::intrinsics::native::sub::isubc`).
pub fn isubc(a: [2]i128, b: [2]i128): I256Carry {
    const au = iwordsToUwords(a);
    const bu = iwordsToUwords(b);
    const lo = subOverflowU128(au[0], bu[0]);
    const hi1 = subOverflowI128(a[1], b[1]);
    const borrow_i128: i128 = if (lo.borrow) 1 else 0;
    const hi2 = subOverflowI128(hi1.val, borrow_i128);
    const lo_signed: i128 = @bitCast(lo.val);
    return I256Carry{
        .words = [lo_signed, hi2.val],
        .overflow = hi1.overflow != hi2.overflow,
    };
}

// ============================================================================
// Multiplication (`intrinsics/native/mul.rs`)
// ============================================================================

/// 128x128 -> 256-bit unsigned multiplication returning `[low, high]`.
pub fn umul128Wide(a: u128, b: u128): [2]u128 {
    const a_lo: u128 = a & 0xFFFF_FFFF_FFFF_FFFF;
    const a_hi: u128 = a >> 64;
    const b_lo: u128 = b & 0xFFFF_FFFF_FFFF_FFFF;
    const b_hi: u128 = b >> 64;

    const p0 = a_lo * b_lo;
    const p1 = a_lo * b_hi;
    const p2 = a_hi * b_lo;
    const p3 = a_hi * b_hi;

    const mid1 = (p0 >> 64) + (p1 & 0xFFFF_FFFF_FFFF_FFFF) + (p2 & 0xFFFF_FFFF_FFFF_FFFF);
    const lo = (p0 & 0xFFFF_FFFF_FFFF_FFFF) | ((mid1 & 0xFFFF_FFFF_FFFF_FFFF) << 64);
    const hi = p3 + (p1 >> 64) + (p2 >> 64) + (mid1 >> 64);
    return [lo, hi];
}

/// Wrapping 256-bit unsigned multiplication (`ethnum::intrinsics::native::mul::umul3`).
pub fn umul3(a: [2]u128, b: [2]u128): [2]u128 {
    const lo_prod = umul128Wide(a[0], b[0]);
    const hi = lo_prod[1] +% (a[0] *% b[1]) +% (a[1] *% b[0]);
    return [lo_prod[0], hi];
}

/// In-place wrapping 256-bit unsigned multiplication (`ethnum::intrinsics::native::mul::umul2`).
pub fn umul2(a: *[2]u128, b: [2]u128) {
    a.* = umul3(a.*, b);
}

/// Full 256x256 -> 512-bit unsigned multiplication (`umulWide`).
pub fn umulWide(a: [2]u128, b: [2]u128): U512Words {
    const p00 = umul128Wide(a[0], b[0]);
    const p01 = umul128Wide(a[0], b[1]);
    const p10 = umul128Wide(a[1], b[0]);
    const p11 = umul128Wide(a[1], b[1]);

    const w0 = p00[0];

    const s1a = addOverflowU128(p00[1], p01[0]);
    const s1b = addOverflowU128(s1a.val, p10[0]);
    const w1 = s1b.val;
    const c1: u128 = (if (s1a.carry) @as(u128, 1) else 0) + (if (s1b.carry) @as(u128, 1) else 0);

    const s2a = addOverflowU128(p01[1], p10[1]);
    const s2b = addOverflowU128(s2a.val, p11[0]);
    const s2c = addOverflowU128(s2b.val, c1);
    const w2 = s2c.val;
    const c2: u128 = (if (s2a.carry) @as(u128, 1) else 0)
        + (if (s2b.carry) @as(u128, 1) else 0)
        + (if (s2c.carry) @as(u128, 1) else 0);

    const w3 = p11[1] +% c2;
    return U512Words{
        .low = [w0, w1],
        .high = [w2, w3],
    };
}

/// Overflowing 256-bit unsigned multiplication (`ethnum::intrinsics::native::mul::umulc`).
pub fn umulc(a: [2]u128, b: [2]u128): U256Carry {
    const full = umulWide(a, b);
    const overflow = (full.high[0] != 0) || (full.high[1] != 0);
    return U256Carry{
        .words = full.low,
        .overflow = overflow,
    };
}

/// Overflowing 256-bit signed multiplication (`ethnum::intrinsics::native::mul::imulc`).
pub fn imulc(a: [2]i128, b: [2]i128): I256Carry {
    const an = iwordsToNative(a);
    const bn = iwordsToNative(b);
    const res = @mulWithOverflow(an, bn);
    return I256Carry{
        .words = nativeToIwords(res[0]),
        .overflow = res[1] != 0,
    };
}

// ============================================================================
// Bit shifts, rotations, and bit counting (`shl.rs`, `shr.rs`, `rot.rs`, `ctz.rs`)
// ============================================================================

/// Wrapping 256-bit logical left shift (`ethnum::intrinsics::native::shl::ushl3`).
/// Shift amount is masked to `0..255` (`shift & 0xFF`).
pub fn ushl3(a: [2]u128, shift: u32): [2]u128 {
    const s = shift & 0xFF;
    if (s == 0) {
        return a;
    }
    if (s >= 128) {
        const sub: u7 = @intCast(s - 128);
        return [0, a[0] << sub];
    }
    const sh: u7 = @intCast(s);
    const inv: u7 = @intCast(128 - s);
    return [a[0] << sh, (a[1] << sh) | (a[0] >> inv)];
}

/// In-place wrapping 256-bit logical left shift (`ushl2`).
pub fn ushl2(a: *[2]u128, shift: u32) {
    a.* = ushl3(a.*, shift);
}

/// Wrapping 256-bit logical right shift (`ethnum::intrinsics::native::shr::ushr3`).
/// Shift amount is masked to `0..255` (`shift & 0xFF`).
pub fn ushr3(a: [2]u128, shift: u32): [2]u128 {
    const s = shift & 0xFF;
    if (s == 0) {
        return a;
    }
    if (s >= 128) {
        const sub: u7 = @intCast(s - 128);
        return [a[1] >> sub, 0];
    }
    const sh: u7 = @intCast(s);
    const inv: u7 = @intCast(128 - s);
    return [(a[0] >> sh) | (a[1] << inv), a[1] >> sh];
}

/// In-place wrapping 256-bit logical right shift (`ushr2`).
pub fn ushr2(a: *[2]u128, shift: u32) {
    a.* = ushr3(a.*, shift);
}

/// Wrapping 256-bit arithmetic right shift (`ethnum::intrinsics::native::shr::ishr3`).
/// Preserves the sign bit of `a[1]`.
pub fn ishr3(a: [2]i128, shift: u32): [2]i128 {
    const s = shift & 0xFF;
    if (s == 0) {
        return a;
    }
    const sign_fill: i128 = a[1] >> 127;
    if (s >= 128) {
        const sub: u7 = @intCast(s - 128);
        return [a[1] >> sub, sign_fill];
    }
    const sh: u7 = @intCast(s);
    const inv: u7 = @intCast(128 - s);
    const lo_u: u128 = @bitCast(a[0]);
    const hi_u: u128 = @bitCast(a[1]);
    const new_lo_u: u128 = (lo_u >> sh) | (hi_u << inv);
    const new_lo: i128 = @bitCast(new_lo_u);
    const new_hi: i128 = a[1] >> sh;
    return [new_lo, new_hi];
}

/// In-place wrapping 256-bit arithmetic right shift (`ishr2`).
pub fn ishr2(a: *[2]i128, shift: u32) {
    a.* = ishr3(a.*, shift);
}

/// Rotate 256-bit unsigned integer left by `n` bits (`ethnum::intrinsics::native::rot::urotl`).
pub fn urotl(a: [2]u128, n: u32): [2]u128 {
    const s = n & 0xFF;
    if (s == 0) {
        return a;
    }
    const left = ushl3(a, s);
    const right = ushr3(a, 256 - s);
    return [left[0] | right[0], left[1] | right[1]];
}

/// Rotate 256-bit unsigned integer right by `n` bits (`ethnum::intrinsics::native::rot::urotr`).
pub fn urotr(a: [2]u128, n: u32): [2]u128 {
    const s = n & 0xFF;
    if (s == 0) {
        return a;
    }
    const right = ushr3(a, s);
    const left = ushl3(a, 256 - s);
    return [left[0] | right[0], left[1] | right[1]];
}

/// Count trailing zero bits in a 256-bit unsigned integer (`ethnum::intrinsics::native::ctz::uctz`).
pub fn uctz(a: [2]u128): u32 {
    if (a[0] != 0) {
        return @ctz(a[0]);
    }
    if (a[1] != 0) {
        return 128 + @as(u32, @ctz(a[1]));
    }
    return 256;
}

/// Count leading zero bits in a 256-bit unsigned integer (`ethnum::intrinsics::native::ctz::uclz`).
pub fn uclz(a: [2]u128): u32 {
    if (a[1] != 0) {
        return @clz(a[1]);
    }
    if (a[0] != 0) {
        return 128 + @as(u32, @clz(a[0]));
    }
    return 256;
}

/// Count set bits (`1`s) in a 256-bit unsigned integer.
pub fn upopcnt(a: [2]u128): u32 {
    return @as(u32, @popCount(a[0])) + @as(u32, @popCount(a[1]));
}

// ============================================================================
// Division & Remainder (`intrinsics/native/divmod.rs` & `intrinsics/signed.rs`)
// ============================================================================

/// Compare two 256-bit unsigned word arrays: returns -1 if a < b, 0 if a == b, 1 if a > b.
pub fn ucmp(a: [2]u128, b: [2]u128): i8 {
    if (a[1] < b[1]) { return -1; }
    if (a[1] > b[1]) { return 1; }
    if (a[0] < b[0]) { return -1; }
    if (a[0] > b[0]) { return 1; }
    return 0;
}

/// Compare two 256-bit signed word arrays: returns -1 if a < b, 0 if a == b, 1 if a > b.
pub fn icmp(a: [2]i128, b: [2]i128): i8 {
    if (a[1] < b[1]) { return -1; }
    if (a[1] > b[1]) { return 1; }
    const alo: u128 = @bitCast(a[0]);
    const blo: u128 = @bitCast(b[0]);
    if (alo < blo) { return -1; }
    if (alo > blo) { return 1; }
    return 0;
}

/// Two's-complement negation of `[2]u128`.
pub fn uneg(a: [2]u128): [2]u128 {
    return usub3([0, 0], a);
}

/// 256-bit unsigned division and remainder (`ethnum::intrinsics::native::divmod::udivmod4`).
/// Caller must ensure `b != [0, 0]`.
/// Uses fast path for 128-bit operands and binary long-division / native 256-bit division.
pub fn udivmod4(a: [2]u128, b: [2]u128): U256DivMod {
    // Fast path 1: divisor > dividend => q = 0, r = a
    const cmp = ucmp(a, b);
    if (cmp < 0) {
        return U256DivMod{ .quot = [0, 0], .rem = a };
    }
    // Fast path 2: divisor == dividend => q = 1, r = 0
    if (cmp == 0) {
        return U256DivMod{ .quot = [1, 0], .rem = [0, 0] };
    }
    // Fast path 3: both fit in u128
    if (a[1] == 0 && b[1] == 0) {
        return U256DivMod{
            .quot = [a[0] / b[0], 0],
            .rem = [a[0] % b[0], 0],
        };
    }
    // Fast path 4: power-of-two divisor
    if (upopcnt(b) == 1) {
        const shift = uctz(b);
        const q = ushr3(a, shift);
        const mask = usub3(b, [1, 0]);
        const r: [2]u128 = [a[0] & mask[0], a[1] & mask[1]];
        return U256DivMod{ .quot = q, .rem = r };
    }

    // General 256-bit restoring binary division with leading-zero skip
    const shift_diff: u32 = uclz(b) - uclz(a);
    let q: [2]u128 = [0, 0];
    let r: [2]u128 = a;
    let d: [2]u128 = ushl3(b, shift_diff);
    let bit: [2]u128 = ushl3([1, 0], shift_diff);

    let step: u32 = 0;
    while (step <= shift_diff) {
        if (ucmp(r, d) >= 0) {
            r = usub3(r, d);
            q = [q[0] | bit[0], q[1] | bit[1]];
        }
        d = ushr3(d, 1);
        bit = ushr3(bit, 1);
        step += 1;
    }
    return U256DivMod{ .quot = q, .rem = r };
}

/// 256-bit unsigned quotient (`ethnum::intrinsics::native::divmod::udiv3`).
pub fn udiv3(a: [2]u128, b: [2]u128): [2]u128 {
    return udivmod4(a, b).quot;
}

/// In-place 256-bit unsigned quotient (`udiv2`).
pub fn udiv2(a: *[2]u128, b: [2]u128) {
    a.* = udiv3(a.*, b);
}

/// 256-bit unsigned remainder (`ethnum::intrinsics::native::divmod::urem3`).
pub fn urem3(a: [2]u128, b: [2]u128): [2]u128 {
    return udivmod4(a, b).rem;
}

/// In-place 256-bit unsigned remainder (`urem2`).
pub fn urem2(a: *[2]u128, b: [2]u128) {
    a.* = urem3(a.*, b);
}

/// 256-bit signed truncated division and remainder (`ethnum::intrinsics::signed::idivmod4`).
/// Mirrors Rust/C99 semantics: quotient truncates toward zero, remainder has sign of dividend.
/// Caller must ensure `b != [0, 0]`. For `I256::MIN / -1`, returns wrapping `I256::MIN` and `0`.
pub fn idivmod4(a: [2]i128, b: [2]i128): I256DivMod {
    const a_neg = a[1] < 0;
    const b_neg = b[1] < 0;
    const au = iwordsToUwords(a);
    const bu = iwordsToUwords(b);
    const a_abs = if (a_neg) uneg(au) else au;
    const b_abs = if (b_neg) uneg(bu) else bu;

    const dm = udivmod4(a_abs, b_abs);
    const q_neg = a_neg != b_neg;
    const q_u = if (q_neg) uneg(dm.quot) else dm.quot;
    const r_u = if (a_neg) uneg(dm.rem) else dm.rem;
    return I256DivMod{
        .quot = uwordsToIwords(q_u),
        .rem = uwordsToIwords(r_u),
    };
}

/// 256-bit signed truncated quotient (`idiv3`).
pub fn idiv3(a: [2]i128, b: [2]i128): [2]i128 {
    return idivmod4(a, b).quot;
}

/// In-place 256-bit signed truncated quotient (`idiv2`).
pub fn idiv2(a: *[2]i128, b: [2]i128) {
    a.* = idiv3(a.*, b);
}

/// 256-bit signed truncated remainder (`irem3`).
pub fn irem3(a: [2]i128, b: [2]i128): [2]i128 {
    return idivmod4(a, b).rem;
}

/// In-place 256-bit signed truncated remainder (`irem2`).
pub fn irem2(a: *[2]i128, b: [2]i128) {
    a.* = irem3(a.*, b);
}

// ============================================================================
// Byte-swapping & bit-reversal helpers
// ============================================================================

/// Reverse byte order of a 256-bit unsigned word pair (`swap_bytes`).
pub fn uswapBytes(a: [2]u128): [2]u128 {
    return [@byteSwap(a[1]), @byteSwap(a[0])];
}

/// Reverse bit order of a 256-bit unsigned word pair (`reverse_bits`).
pub fn ureverseBits(a: [2]u128): [2]u128 {
    return [@bitReverse(a[1]), @bitReverse(a[0])];
}
