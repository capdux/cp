// Shared SHA-1, SHA-256, and SHA-512 round logic functions.

import { rotr32, rotr64_hi, rotr64_lo, shr64_hi, shr64_lo } from "./utils.cp";

pub fn ch32(x: u32, y: u32, z: u32): u32 {
    return (x & y) ^ ((~x) & z);
}

pub fn maj32(x: u32, y: u32, z: u32): u32 {
    return (x & y) ^ (x & z) ^ (y & z);
}

pub fn p32(x: u32, y: u32, z: u32): u32 {
    return x ^ y ^ z;
}

pub fn ft_1(s: u32, x: u32, y: u32, z: u32): u32 {
    if (s == 0) return ch32(x, y, z);
    if (s == 1 || s == 3) return p32(x, y, z);
    if (s == 2) return maj32(x, y, z);
    return 0;
}

pub fn s0_256(x: u32): u32 {
    return rotr32(x, 2) ^ rotr32(x, 13) ^ rotr32(x, 22);
}

pub fn s1_256(x: u32): u32 {
    return rotr32(x, 6) ^ rotr32(x, 11) ^ rotr32(x, 25);
}

pub fn g0_256(x: u32): u32 {
    return rotr32(x, 7) ^ rotr32(x, 18) ^ (x >> 3);
}

pub fn g1_256(x: u32): u32 {
    return rotr32(x, 17) ^ rotr32(x, 19) ^ (x >> 10);
}

pub fn ch64_hi(xh: u32, xl: u32, yh: u32, yl: u32, zh: u32, zl: u32): u32 {
    * = xl;
    * = yl;
    * = zl;
    return (xh & yh) ^ ((~xh) & zh);
}

pub fn ch64_lo(xh: u32, xl: u32, yh: u32, yl: u32, zh: u32, zl: u32): u32 {
    * = xh;
    * = yh;
    * = zh;
    return (xl & yl) ^ ((~xl) & zl);
}

pub fn maj64_hi(xh: u32, xl: u32, yh: u32, yl: u32, zh: u32, zl: u32): u32 {
    * = xl;
    * = yl;
    * = zl;
    return (xh & yh) ^ (xh & zh) ^ (yh & zh);
}

pub fn maj64_lo(xh: u32, xl: u32, yh: u32, yl: u32, zh: u32, zl: u32): u32 {
    * = xh;
    * = yh;
    * = zh;
    return (xl & yl) ^ (xl & zl) ^ (yl & zl);
}

pub fn s0_512_hi(xh: u32, xl: u32): u32 {
    return rotr64_hi(xh, xl, 28) ^ rotr64_lo(xh, xl, 2) ^ rotr64_lo(xh, xl, 7);
}

pub fn s0_512_lo(xh: u32, xl: u32): u32 {
    return rotr64_lo(xh, xl, 28) ^ rotr64_hi(xh, xl, 2) ^ rotr64_hi(xh, xl, 7);
}

pub fn s1_512_hi(xh: u32, xl: u32): u32 {
    return rotr64_hi(xh, xl, 14) ^ rotr64_hi(xh, xl, 18) ^ rotr64_lo(xh, xl, 9);
}

pub fn s1_512_lo(xh: u32, xl: u32): u32 {
    return rotr64_lo(xh, xl, 14) ^ rotr64_lo(xh, xl, 18) ^ rotr64_hi(xh, xl, 9);
}

pub fn g0_512_hi(xh: u32, xl: u32): u32 {
    return rotr64_hi(xh, xl, 1) ^ rotr64_hi(xh, xl, 8) ^ shr64_hi(xh, xl, 7);
}

pub fn g0_512_lo(xh: u32, xl: u32): u32 {
    return rotr64_lo(xh, xl, 1) ^ rotr64_lo(xh, xl, 8) ^ shr64_lo(xh, xl, 7);
}

pub fn g1_512_hi(xh: u32, xl: u32): u32 {
    return rotr64_hi(xh, xl, 19) ^ rotr64_lo(xh, xl, 29) ^ shr64_hi(xh, xl, 6);
}

pub fn g1_512_lo(xh: u32, xl: u32): u32 {
    return rotr64_lo(xh, xl, 19) ^ rotr64_hi(xh, xl, 29) ^ shr64_lo(xh, xl, 6);
}
