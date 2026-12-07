// Curve25519 scalar multiplication, Box, Ed25519 signatures, and SHA-512 (TweetNaCl 20140427)
const std = @import("std");
import { sha512Raw, fillRandom } from "cap:crypto";
import {
    SIGMA,
    crypto_verify_32,
    crypto_core_hsalsa20,
    crypto_secretbox,
    crypto_secretbox_open,
} from "./salsa_poly.cp";

export type Gf = [16]i64;
export type Point = [4]Gf;
export type PrngFn = *const fn (buf: []u8) void;

let active_prng: PrngFn? = null;

export fn setPRNG(prng: PrngFn) {
    active_prng = prng;
}

export fn resetPRNG() {
    active_prng = null;
}

export fn fillPrng(buf: []u8) {
    if (custom := active_prng) {
        custom(buf);
    } else {
        fillRandom(buf);
    }
}

const ZERO_16: [16]u8 = [0; 16];
const BASE_9: [32]u8 = [
    9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

export const GF0: Gf = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
export const GF1: Gf = [1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
const C_121665: Gf = [0xdb41, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
export const D: Gf = [
    0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
    0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203,
];
const D2: Gf = [
    0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
    0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406,
];
const X_BASE: Gf = [
    0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
    0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169,
];
const Y_BASE: Gf = [
    0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
    0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
];
const I_SQRT: Gf = [
    0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
    0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83,
];
export const L_ORDER: [32]i64 = [
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10,
];

export fn set25519(r: *Gf, a: *const Gf) {
    for (i of 0..16) r[i] = a[i];
}

export fn car25519(o: *Gf) {
    for (i of 0..16) {
        o[i] += 65536;
        const c = @divFloor(o[i], 65536);
        if (i < 15) {
            o[i + 1] += c - 1;
        } else {
            o[0] += 38 * (c - 1);
        }
        o[i] -= c * 65536;
    }
}

export fn sel25519(p: *Gf, q: *Gf, b: i32) {
    const c: i64 = ~(@as(i64, b) - 1);
    for (i of 0..16) {
        const t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

export fn pack25519(o: []u8, n: *const Gf) {
    let m: Gf = GF0;
    let t: Gf = GF0;
    for (i of 0..16) t[i] = n[i];
    car25519(&t);
    car25519(&t);
    car25519(&t);
    for (j of 0..2) {
        * = j;
        m[0] = t[0] - 0xffed;
        for (i of 1..15) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const b: i32 = @intCast((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        sel25519(&t, &m, 1 - b);
    }
    for (i of 0..16) {
        o[2 * i] = @intCast(t[i] & 0xff);
        o[2 * i + 1] = @intCast((t[i] >> 8) & 0xff);
    }
}

export fn neq25519(a: *const Gf, b: *const Gf): i32 {
    let c: [32]u8 = [0; 32];
    let d: [32]u8 = [0; 32];
    pack25519(&c, a);
    pack25519(&d, b);
    return crypto_verify_32(&c, 0, &d, 0);
}

export fn par25519(a: *const Gf): u8 {
    let d: [32]u8 = [0; 32];
    pack25519(&d, a);
    return d[0] & 1;
}

export fn unpack25519(o: *Gf, n: []const u8) {
    for (i of 0..16) {
        o[i] = @as(i64, n[2 * i]) + (@as(i64, n[2 * i + 1]) << 8);
    }
    o[15] &= 0x7fff;
}

export fn A(o: *Gf, a: *const Gf, b: *const Gf) {
    for (i of 0..16) o[i] = a[i] + b[i];
}

export fn Z(o: *Gf, a: *const Gf, b: *const Gf) {
    for (i of 0..16) o[i] = a[i] - b[i];
}

export fn M(o: *Gf, a: *const Gf, b: *const Gf) {
    let t: [31]i64 = [0; 31];
    for (i of 0..16) {
        for (j of 0..16) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (i of 0..15) {
        t[i] += 38 * t[i + 16];
    }
    for (i of 0..16) o[i] = t[i];
    car25519(o);
    car25519(o);
}

export fn S(o: *Gf, a: *const Gf) {
    M(o, a, a);
}

export fn inv25519(o: *Gf, inp: *const Gf) {
    let c: Gf = GF0;
    for (a of 0..16) c[a] = inp[a];
    let a: i32 = 253;
    while (a >= 0) {
        S(&c, &c);
        if (a != 2 && a != 4) M(&c, &c, inp);
        a -= 1;
    }
    for (i of 0..16) o[i] = c[i];
}

export fn pow2523(o: *Gf, inp: *const Gf) {
    let c: Gf = GF0;
    for (a of 0..16) c[a] = inp[a];
    let a: i32 = 250;
    while (a >= 0) {
        S(&c, &c);
        if (a != 1) M(&c, &c, inp);
        a -= 1;
    }
    for (i of 0..16) o[i] = c[i];
}

export fn crypto_scalarmult(q: []u8, n: []const u8, p: []const u8): i32 {
    let z: [32]u8 = [0; 32];
    for (i of 0..31) z[i] = n[i];
    z[31] = (n[31] & 127) | 64;
    z[0] &= 248;

    let x0: Gf = GF0;
    unpack25519(&x0, p);

    let a: Gf = GF0;
    let b: Gf = x0;
    let c: Gf = GF0;
    let d: Gf = GF0;
    let e: Gf = GF0;
    let f: Gf = GF0;
    a[0] = 1;
    d[0] = 1;

    let i: i32 = 254;
    while (i >= 0) {
        const idx: usize = @intCast(i >> 3);
        const shift: u3 = @intCast(i & 7);
        const r: i32 = @intCast((z[idx] >> shift) & 1);
        sel25519(&a, &b, r);
        sel25519(&c, &d, r);
        A(&e, &a, &c);
        Z(&a, &a, &c);
        A(&c, &b, &d);
        Z(&b, &b, &d);
        S(&d, &e);
        S(&f, &a);
        M(&a, &c, &a);
        M(&c, &b, &e);
        A(&e, &a, &c);
        Z(&a, &a, &c);
        S(&b, &a);
        Z(&c, &d, &f);
        M(&a, &c, &C_121665);
        A(&a, &a, &d);
        M(&c, &c, &a);
        M(&a, &d, &f);
        M(&d, &b, &x0);
        S(&b, &e);
        sel25519(&a, &b, r);
        sel25519(&c, &d, r);
        i -= 1;
    }

    let c_inv: Gf = GF0;
    inv25519(&c_inv, &c);
    M(&a, &a, &c_inv);
    pack25519(q, &a);
    return 0;
}

export fn crypto_scalarmult_base(q: []u8, n: []const u8): i32 {
    return crypto_scalarmult(q, n, &BASE_9);
}

export fn crypto_box_keypair(y: []u8, x: []u8): i32 {
    fillPrng(x[0..32]);
    return crypto_scalarmult_base(y, x);
}

export fn crypto_box_beforenm(k: []u8, y: []const u8, x: []const u8): i32 {
    let s: [32]u8 = [0; 32];
    * = crypto_scalarmult(&s, x, y);
    return crypto_core_hsalsa20(k, &ZERO_16, &s, &SIGMA);
}

export fn crypto_box_afternm(c: []u8, m: []const u8, d: usize, n: []const u8, k: []const u8): i32 {
    return crypto_secretbox(c, m, d, n, k);
}

export fn crypto_box_open_afternm(m: []u8, c: []const u8, d: usize, n: []const u8, k: []const u8): i32 {
    return crypto_secretbox_open(m, c, d, n, k);
}

export fn crypto_box(c: []u8, m: []const u8, d: usize, n: []const u8, y: []const u8, x: []const u8): i32 {
    let k: [32]u8 = [0; 32];
    * = crypto_box_beforenm(&k, y, x);
    return crypto_box_afternm(c, m, d, n, &k);
}

export fn crypto_box_open(m: []u8, c: []const u8, d: usize, n: []const u8, y: []const u8, x: []const u8): i32 {
    let k: [32]u8 = [0; 32];
    * = crypto_box_beforenm(&k, y, x);
    return crypto_box_open_afternm(m, c, d, n, &k);
}

/// SHA-512 hash backed by cap:crypto's sha512Raw.
export fn crypto_hash(out: *[64]u8, m: []const u8): i32 {
    sha512Raw(out, m);
    return 0;
}

export fn addPoint(p: *Point, q: *const Point) {
    let a: Gf = GF0;
    let b: Gf = GF0;
    let c: Gf = GF0;
    let d: Gf = GF0;
    let e: Gf = GF0;
    let f: Gf = GF0;
    let g: Gf = GF0;
    let h: Gf = GF0;
    let t: Gf = GF0;

    Z(&a, &p[1], &p[0]);
    Z(&t, &q[1], &q[0]);
    M(&a, &a, &t);
    A(&b, &p[0], &p[1]);
    A(&t, &q[0], &q[1]);
    M(&b, &b, &t);
    M(&c, &p[3], &q[3]);
    M(&c, &c, &D2);
    M(&d, &p[2], &q[2]);
    A(&d, &d, &d);
    Z(&e, &b, &a);
    Z(&f, &d, &c);
    A(&g, &d, &c);
    A(&h, &b, &a);

    M(&p[0], &e, &f);
    M(&p[1], &h, &g);
    M(&p[2], &g, &f);
    M(&p[3], &e, &h);
}

fn cswap(p: *Point, q: *Point, b: i32) {
    for (i of 0..4) {
        sel25519(&p[i], &q[i], b);
    }
}

fn packPoint(r: []u8, p: *const Point) {
    let tx: Gf = GF0;
    let ty: Gf = GF0;
    let zi: Gf = GF0;
    inv25519(&zi, &p[2]);
    M(&tx, &p[0], &zi);
    M(&ty, &p[1], &zi);
    pack25519(r, &ty);
    r[31] ^= par25519(&tx) << 7;
}

export fn scalarmultPoint(p: *Point, q_in: *const Point, s: []const u8) {
    let q: Point = q_in.*;
    set25519(&p[0], &GF0);
    set25519(&p[1], &GF1);
    set25519(&p[2], &GF1);
    set25519(&p[3], &GF0);
    let i: i32 = 255;
    while (i >= 0) {
        const idx: usize = @intCast(i >> 3);
        const shift: u3 = @intCast(i & 7);
        const b: i32 = @intCast((s[idx] >> shift) & 1);
        cswap(p, &q, b);
        addPoint(&q, p);
        let p_copy = p.*;
        addPoint(p, &p_copy);
        cswap(p, &q, b);
        i -= 1;
    }
}

export fn scalarbase(p: *Point, s: []const u8) {
    let q: Point = [GF0, GF0, GF0, GF0];
    set25519(&q[0], &X_BASE);
    set25519(&q[1], &Y_BASE);
    set25519(&q[2], &GF1);
    M(&q[3], &X_BASE, &Y_BASE);
    scalarmultPoint(p, &q, s);
}

export fn crypto_sign_keypair(pk: []u8, sk: []u8, seeded: bool): i32 {
    let d: [64]u8 = [0; 64];
    let p: Point = [GF0, GF0, GF0, GF0];
    if (!seeded) {
        fillPrng(sk[0..32]);
    }
    * = crypto_hash(&d, sk[0..32]);
    d[0] &= 248;
    d[31] &= 127;
    d[31] |= 64;

    scalarbase(&p, &d);
    packPoint(pk, &p);
    for (i of 0..32) {
        sk[i + 32] = pk[i];
    }
    return 0;
}

export fn modL(r: []u8, x: *[64]i64) {
    let i: usize = 63;
    while (i >= 32) {
        let carry: i64 = 0;
        let j = i - 32;
        const k = i - 12;
        while (j < k) {
            x[j] += carry - 16 * x[i] * L_ORDER[j - (i - 32)];
            carry = @divFloor(x[j] + 128, 256);
            x[j] -= carry * 256;
            j += 1;
        }
        x[j] += carry;
        x[i] = 0;
        i -= 1;
    }
    let carry: i64 = 0;
    for (j of 0..32) {
        x[j] += carry - (x[31] >> 4) * L_ORDER[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (j of 0..32) {
        x[j] -= carry * L_ORDER[j];
    }
    for (idx of 0..32) {
        x[idx + 1] += x[idx] >> 8;
        r[idx] = @intCast(x[idx] & 255);
    }
}

fn reduce(r: *[64]u8) {
    let x: [64]i64 = [0; 64];
    for (i of 0..64) {
        x[i] = @as(i64, r[i]);
        r[i] = 0;
    }
    modL(r, &x);
}

export fn crypto_sign(sm: []u8, m: []const u8, sk: []const u8): usize {
    let d: [64]u8 = [0; 64];
    let h: [64]u8 = [0; 64];
    let r: [64]u8 = [0; 64];
    let x: [64]i64 = [0; 64];
    let p: Point = [GF0, GF0, GF0, GF0];
    const n = m.len;

    * = crypto_hash(&d, sk[0..32]);
    d[0] &= 248;
    d[31] &= 127;
    d[31] |= 64;

    const smlen = n + 64;
    for (i of 0..n) sm[64 + i] = m[i];
    for (i of 0..32) sm[32 + i] = d[32 + i];

    * = crypto_hash(&r, sm[32..32 + n + 32]);
    reduce(&r);
    scalarbase(&p, &r);
    packPoint(sm, &p);

    for (i of 32..64) sm[i] = sk[i];
    * = crypto_hash(&h, sm[0..smlen]);
    reduce(&h);

    for (i of 0..32) x[i] = @as(i64, r[i]);
    for (i of 0..32) {
        for (j of 0..32) {
            x[i + j] += @as(i64, h[i]) * @as(i64, d[j]);
        }
    }
    modL(sm[32..], &x);
    return smlen;
}

fn unpackneg(r: *Point, p: []const u8): i32 {
    let t: Gf = GF0;
    let chk: Gf = GF0;
    let num: Gf = GF0;
    let den: Gf = GF0;
    let den2: Gf = GF0;
    let den4: Gf = GF0;
    let den6: Gf = GF0;

    set25519(&r[2], &GF1);
    unpack25519(&r[1], p);
    S(&num, &r[1]);
    M(&den, &num, &D);
    Z(&num, &num, &r[2]);
    A(&den, &r[2], &den);

    S(&den2, &den);
    S(&den4, &den2);
    M(&den6, &den4, &den2);
    M(&t, &den6, &num);
    M(&t, &t, &den);

    pow2523(&t, &t);
    M(&t, &t, &num);
    M(&t, &t, &den);
    M(&t, &t, &den);
    M(&r[0], &t, &den);

    S(&chk, &r[0]);
    M(&chk, &chk, &den);
    if (neq25519(&chk, &num) != 0) M(&r[0], &r[0], &I_SQRT);

    S(&chk, &r[0]);
    M(&chk, &chk, &den);
    if (neq25519(&chk, &num) != 0) return -1;

    if (par25519(&r[0]) == (p[31] >> 7)) Z(&r[0], &GF0, &r[0]);

    M(&r[3], &r[0], &r[1]);
    return 0;
}

export fn crypto_sign_open(m: []u8, sm: []const u8, pk: []const u8): i64 {
    let t: [32]u8 = [0; 32];
    let h: [64]u8 = [0; 64];
    let p: Point = [GF0, GF0, GF0, GF0];
    let q: Point = [GF0, GF0, GF0, GF0];
    const n = sm.len;

    if (n < 64) return -1;
    if (unpackneg(&q, pk) != 0) return -1;

    for (i of 0..n) m[i] = sm[i];
    for (i of 0..32) m[i + 32] = pk[i];
    * = crypto_hash(&h, m[0..n]);
    reduce(&h);
    scalarmultPoint(&p, &q, &h);

    scalarbase(&q, sm[32..]);
    addPoint(&p, &q);
    packPoint(&t, &p);

    const mlen = n - 64;
    if (crypto_verify_32(sm, 0, &t, 0) != 0) {
        for (i of 0..mlen) m[i] = 0;
        return -1;
    }

    for (i of 0..mlen) m[i] = sm[i + 64];
    return @intCast(mlen);
}
