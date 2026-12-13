// packages/compiler-builtins/src/int_ops.cp — Integer compiler-rt intrinsics (32/64/128-bit shift, mul, div/rem, leading/trailing zeros, overflow)

const std = @import("std");

pub struct DivRemU64 {
    pub quot: u64;
    pub rem: u64;
}

pub struct DivRemI64 {
    pub quot: i64;
    pub rem: i64;
}

pub struct DivRemU128 {
    pub quot: u128;
    pub rem: u128;
}

pub struct DivRemI128 {
    pub quot: i128;
    pub rem: i128;
}

pub struct MulOverflowI64 {
    pub value: i64;
    pub overflow: bool;
}

pub struct MulOverflowI128 {
    pub value: i128;
    pub overflow: bool;
}

pub fn ashlti3(a: u128, b: u32): u128 {
    let s: u7 = @as(u7, @truncate(b & 127));
    return a << s;
}

pub fn lshrti3(a: u128, b: u32): u128 {
    let s: u7 = @as(u7, @truncate(b & 127));
    return a >> s;
}

pub fn ashrti3(a: i128, b: u32): i128 {
    let s: u7 = @as(u7, @truncate(b & 127));
    return a >> s;
}

pub fn ashldi3(a: u64, b: u32): u64 {
    let s: u6 = @as(u6, @truncate(b & 63));
    return a << s;
}

pub fn lshrdi3(a: u64, b: u32): u64 {
    let s: u6 = @as(u6, @truncate(b & 63));
    return a >> s;
}

pub fn ashrdi3(a: i64, b: u32): i64 {
    let s: u6 = @as(u6, @truncate(b & 63));
    return a >> s;
}

pub fn multi3(a: i128, b: i128): i128 {
    return a *% b;
}

pub fn muldi3(a: i64, b: i64): i64 {
    return a *% b;
}

pub fn mulodi4(a: i64, b: i64): MulOverflowI64 {
    let res = @mulWithOverflow(a, b);
    return MulOverflowI64 { value: res[0], overflow: res[1] != 0 };
}

pub fn muloti4(a: i128, b: i128): MulOverflowI128 {
    let res = @mulWithOverflow(a, b);
    return MulOverflowI128 { value: res[0], overflow: res[1] != 0 };
}

pub fn udivmoddi4(n: u64, d: u64): DivRemU64 {
    if (d == 0) { return DivRemU64 { quot: 0, rem: 0 }; }
    if (n < d) { return DivRemU64 { quot: 0, rem: n }; }
    if (d == 1) { return DivRemU64 { quot: n, rem: 0 }; }
    // Binary long division algorithm matching compiler_builtins::int::specialized_div_rem::binary_long
    let q: u64 = 0;
    let r: u64 = 0;
    let shift: i32 = 63;
    while (shift >= 0) {
        r = (r << 1) | ((n >> @as(u6, @intCast(shift))) & 1);
        if (r >= d) {
            r -= d;
            q |= (@as(u64, 1) << @as(u6, @intCast(shift)));
        }
        shift -= 1;
    }
    return DivRemU64 { quot: q, rem: r };
}

pub fn udivdi3(n: u64, d: u64): u64 { return udivmoddi4(n, d).quot; }
pub fn umoddi3(n: u64, d: u64): u64 { return udivmoddi4(n, d).rem; }

pub fn divmoddi4(n: i64, d: i64): DivRemI64 {
    if (d == 0) { return DivRemI64 { quot: 0, rem: 0 }; }
    let neg_n = n < 0;
    let neg_d = d < 0;
    let un: u64 = if (neg_n) @as(u64, @bitCast(0 -% n)) else @as(u64, @bitCast(n));
    let ud: u64 = if (neg_d) @as(u64, @bitCast(0 -% d)) else @as(u64, @bitCast(d));
    let dr = udivmoddi4(un, ud);
    let sq: i64 = @bitCast(dr.quot);
    let sr: i64 = @bitCast(dr.rem);
    let q = if (neg_n != neg_d) (0 -% sq) else sq;
    let r = if (neg_n) (0 -% sr) else sr;
    return DivRemI64 { quot: q, rem: r };
}

pub fn divdi3(n: i64, d: i64): i64 { return divmoddi4(n, d).quot; }
pub fn moddi3(n: i64, d: i64): i64 { return divmoddi4(n, d).rem; }

pub fn udivmodti4(n: u128, d: u128): DivRemU128 {
    if (d == 0) { return DivRemU128 { quot: 0, rem: 0 }; }
    if (n < d) { return DivRemU128 { quot: 0, rem: n }; }
    if (d == 1) { return DivRemU128 { quot: n, rem: 0 }; }
    let q: u128 = 0;
    let r: u128 = 0;
    let shift: i32 = 127;
    while (shift >= 0) {
        r = (r << 1) | ((n >> @as(u7, @intCast(shift))) & 1);
        if (r >= d) {
            r -= d;
            q |= (@as(u128, 1) << @as(u7, @intCast(shift)));
        }
        shift -= 1;
    }
    return DivRemU128 { quot: q, rem: r };
}

pub fn udivti3(n: u128, d: u128): u128 { return udivmodti4(n, d).quot; }
pub fn umodti3(n: u128, d: u128): u128 { return udivmodti4(n, d).rem; }

pub fn divmodti4(n: i128, d: i128): DivRemI128 {
    if (d == 0) { return DivRemI128 { quot: 0, rem: 0 }; }
    let neg_n = n < 0;
    let neg_d = d < 0;
    let un: u128 = if (neg_n) @as(u128, @bitCast(0 -% n)) else @as(u128, @bitCast(n));
    let ud: u128 = if (neg_d) @as(u128, @bitCast(0 -% d)) else @as(u128, @bitCast(d));
    let dr = udivmodti4(un, ud);
    let sq: i128 = @bitCast(dr.quot);
    let sr: i128 = @bitCast(dr.rem);
    let q = if (neg_n != neg_d) (0 -% sq) else sq;
    let r = if (neg_n) (0 -% sr) else sr;
    return DivRemI128 { quot: q, rem: r };
}

pub fn divti3(n: i128, d: i128): i128 { return divmodti4(n, d).quot; }
pub fn modti3(n: i128, d: i128): i128 { return divmodti4(n, d).rem; }

pub fn clzsi2(x: u32): u32 { return @as(u32, @clz(x)); }
pub fn clzdi2(x: u64): u32 { return @as(u32, @clz(x)); }
pub fn clzti2(x: u128): u32 { return @as(u32, @clz(x)); }
pub fn ctzsi2(x: u32): u32 { return @as(u32, @ctz(x)); }
pub fn ctzdi2(x: u64): u32 { return @as(u32, @ctz(x)); }
pub fn ctzti2(x: u128): u32 { return @as(u32, @ctz(x)); }
pub fn popcountsi2(x: u32): u32 { return @as(u32, @popCount(x)); }
pub fn popcountdi2(x: u64): u32 { return @as(u32, @popCount(x)); }
pub fn popcountti2(x: u128): u32 { return @as(u32, @popCount(x)); }
pub fn paritysi2(x: u32): u32 { return popcountsi2(x) & 1; }
pub fn paritydi2(x: u64): u32 { return popcountdi2(x) & 1; }
pub fn bswapsi2(x: u32): u32 { return @byteSwap(x); }
pub fn bswapdi2(x: u64): u64 { return @byteSwap(x); }
pub fn ffssi2(x: u32): u32 { if (x == 0) { return 0; } return ctzsi2(x) + 1; }
pub fn ffsdi2(x: u64): u32 { if (x == 0) { return 0; } return ctzdi2(x) + 1; }
pub fn absvsi2(x: i32): i32 { return if (x < 0) (0 -% x) else x; }
pub fn absvdi2(x: i64): i64 { return if (x < 0) (0 -% x) else x; }
pub fn addvsi3(a: i32, b: i32): i32 { return a +% b; }
pub fn subvsi3(a: i32, b: i32): i32 { return a -% b; }
pub fn mulvsi3(a: i32, b: i32): i32 { return a *% b; }
pub fn negvsi2(a: i32): i32 { return 0 -% a; }
pub fn cmpdi2(a: i64, b: i64): i32 { if (a < b) { return 0; } if (a > b) { return 2; } return 1; }
pub fn ucmpdi2(a: u64, b: u64): i32 { if (a < b) { return 0; } if (a > b) { return 2; } return 1; }
pub fn cmpti2(a: i128, b: i128): i32 { if (a < b) { return 0; } if (a > b) { return 2; } return 1; }
pub fn ucmpti2(a: u128, b: u128): i32 { if (a < b) { return 0; } if (a > b) { return 2; } return 1; }
