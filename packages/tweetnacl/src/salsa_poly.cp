// Low-level Salsa20, HSalsa20, XSalsa20, Poly1305, and SecretBox primitives (TweetNaCl 20140427)
const std = @import("std");

/// "expand 32-byte k"
export const SIGMA: [16]u8 = [
    101, 120, 112, 97, 110, 100, 32, 51,
    50,  45,  98,  121, 116, 101, 32, 107,
];

const MINUSP: [17]u32 = [
    5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 252,
];

fn rotl32(x: u32, c: u5): u32 {
    return (x << c) | (x >> (@as(u5, 0) -% c));
}

fn ld32(x: []const u8, i: usize): u32 {
    let u: u32 = @as(u32, x[i + 3]);
    u = (u << 8) | @as(u32, x[i + 2]);
    u = (u << 8) | @as(u32, x[i + 1]);
    return (u << 8) | @as(u32, x[i]);
}

fn st32(x: []u8, j: usize, u_in: u32) {
    let u = u_in;
    for (i of @as(usize, 0)..@as(usize, 4)) {
        x[j + i] = @truncate(u & 0xff);
        u >>= 8;
    }
}

/// Constant-time comparison of `n` bytes. Returns 0 if equal, -1 otherwise.
export fn vn(x: []const u8, xi: usize, y: []const u8, yi: usize, n: usize): i32 {
    let d: u32 = 0;
    for (i of 0..n) {
        d |= @as(u32, x[xi + i] ^ y[yi + i]);
    }
    const eq: i32 = @intCast(1 & ((d -% 1) >> 8));
    return eq - 1;
}

export fn crypto_verify_16(x: []const u8, xi: usize, y: []const u8, yi: usize): i32 {
    return vn(x, xi, y, yi, 16);
}

export fn crypto_verify_32(x: []const u8, xi: usize, y: []const u8, yi: usize): i32 {
    return vn(x, xi, y, yi, 32);
}

fn core(out: []u8, inp: []const u8, k: []const u8, c: []const u8, h: bool) {
    let w: [16]u32 = [0; 16];
    let x: [16]u32 = [0; 16];
    let y: [16]u32 = [0; 16];
    let t: [4]u32 = [0; 4];

    for (i of @as(usize, 0)..@as(usize, 4)) {
        x[5 * i] = ld32(c, @as(usize, @intCast(4 * i)));
        x[1 + i] = ld32(k, 4 * i);
        x[6 + i] = ld32(inp, 4 * i);
        x[11 + i] = ld32(k, 16 + 4 * i);
    }

    for (i of @as(usize, 0)..@as(usize, 16)) {
        y[i] = x[i];
    }

    for (round of @as(usize, 0)..@as(usize, 20)) {
        * = round;
        for (j of @as(usize, 0)..@as(usize, 4)) {
            for (m of @as(usize, 0)..@as(usize, 4)) {
                t[m] = x[(5 * j + 4 * m) % 16];
            }
            t[1] ^= rotl32(t[0] +% t[3], 7);
            t[2] ^= rotl32(t[1] +% t[0], 9);
            t[3] ^= rotl32(t[2] +% t[1], 13);
            t[0] ^= rotl32(t[3] +% t[2], 18);
            for (m of @as(usize, 0)..@as(usize, 4)) {
                w[4 * j + (j + m) % 4] = t[m];
            }
        }
        for (m of @as(usize, 0)..@as(usize, 16)) {
            x[m] = w[m];
        }
    }

    if (h) {
        for (i of @as(usize, 0)..@as(usize, 16)) {
            x[i] = x[i] +% y[i];
        }
        for (i of @as(usize, 0)..@as(usize, 4)) {
            x[5 * i] = x[5 * i] -% ld32(c, @as(usize, @intCast(4 * i)));
            x[6 + i] = x[6 + i] -% ld32(inp, 4 * i);
        }
        for (i of @as(usize, 0)..@as(usize, 4)) {
            st32(out, 4 * i, x[5 * i]);
            st32(out, 16 + 4 * i, x[6 + i]);
        }
    } else {
        for (i of @as(usize, 0)..@as(usize, 16)) {
            st32(out, 4 * i, x[i] +% y[i]);
        }
    }
}

export fn crypto_core_salsa20(out: []u8, inp: []const u8, k: []const u8, c: []const u8): i32 {
    core(out, inp, k, c, false);
    return 0;
}

export fn crypto_core_hsalsa20(out: []u8, inp: []const u8, k: []const u8, c: []const u8): i32 {
    core(out, inp, k, c, true);
    return 0;
}

export fn crypto_stream_salsa20_xor(
    c: []u8,
    cpos_in: usize,
    m_opt: ([]const u8)?,
    mpos_in: usize,
    b_in: usize,
    n: []const u8,
    k: []const u8,
): i32 {
    let z: [16]u8 = [0; 16];
    let x: [64]u8 = [0; 64];
    let b = b_in;
    let cpos = cpos_in;
    let mpos = mpos_in;
    if (b == 0) return 0;

    for (i of @as(usize, 0)..@as(usize, 8)) {
        z[i] = n[i];
    }

    while (b >= 64) {
        * = crypto_core_salsa20(&x, &z, k, &SIGMA);
        for (i of @as(usize, 0)..@as(usize, 64)) {
            const mv: u8 = if (m_opt != null) m_opt.?[mpos + @as(usize, @intCast(i))] else 0;
            c[cpos + i] = mv ^ x[i];
        }
        let u: u32 = 1;
        for (i of 8..16) {
            u += @as(u32, z[i]);
            z[i] = @truncate(u & 0xff);
            u >>= 8;
        }
        b -= 64;
        cpos += 64;
        if (m_opt != null) {
            mpos += 64;
        }
    }

    if (b > 0) {
        * = crypto_core_salsa20(&x, &z, k, &SIGMA);
        for (i of 0..b) {
            const mv: u8 = if (m_opt != null) m_opt.?[mpos + @as(usize, @intCast(i))] else 0;
            c[cpos + i] = mv ^ x[i];
        }
    }
    return 0;
}

export fn crypto_stream_salsa20(c: []u8, cpos: usize, d: usize, n: []const u8, k: []const u8): i32 {
    return crypto_stream_salsa20_xor(c, cpos, null, 0, d, n, k);
}

export fn crypto_stream(c: []u8, cpos: usize, d: usize, n: []const u8, k: []const u8): i32 {
    let s: [32]u8 = [0; 32];
    * = crypto_core_hsalsa20(&s, n, k, &SIGMA);
    return crypto_stream_salsa20(c, cpos, d, n[16..], &s);
}

export fn crypto_stream_xor(c: []u8, cpos: usize, m: []const u8, mpos: usize, d: usize, n: []const u8, k: []const u8): i32 {
    let s: [32]u8 = [0; 32];
    * = crypto_core_hsalsa20(&s, n, k, &SIGMA);
    return crypto_stream_salsa20_xor(c, cpos, m, mpos, d, n[16..], &s);
}

fn add1305(h: *[17]u32, c: *const [17]u32) {
    let u: u32 = 0;
    for (j of @as(usize, 0)..@as(usize, 17)) {
        u = u +% (h[j] +% c[j]);
        h[j] = u & 255;
        u >>= 8;
    }
}

export fn crypto_onetimeauth(out: []u8, outpos: usize, m: []const u8, mpos_in: usize, n_in: usize, k: []const u8): i32 {
    let x: [17]u32 = [0; 17];
    let r: [17]u32 = [0; 17];
    let h: [17]u32 = [0; 17];
    let c: [17]u32 = [0; 17];
    let g: [17]u32 = [0; 17];

    for (j of @as(usize, 0)..@as(usize, 16)) {
        r[j] = @as(u32, k[j]);
    }
    r[3] &= 15;
    r[4] &= 252;
    r[7] &= 15;
    r[8] &= 252;
    r[11] &= 15;
    r[12] &= 252;
    r[15] &= 15;

    let mpos = mpos_in;
    let n = n_in;
    while (n > 0) {
        for (j of @as(usize, 0)..@as(usize, 17)) c[j] = 0;
        let j: usize = 0;
        while (j < 16 && j < n) {
            c[j] = @as(u32, m[mpos + j]);
            j += 1;
        }
        c[j] = 1;
        mpos += j;
        n -= j;
        add1305(&h, &c);
        for (i of @as(usize, 0)..@as(usize, 17)) {
            x[i] = 0;
            for (jj of @as(usize, 0)..@as(usize, 17)) {
                const factor: u32 = if (jj <= i) r[i - jj] else (320 *% r[i + 17 - jj]);
                x[i] = x[i] +% (h[jj] *% factor);
            }
        }
        for (i of @as(usize, 0)..@as(usize, 17)) h[i] = x[i];
        let u: u32 = 0;
        for (jj of @as(usize, 0)..@as(usize, 16)) {
            u = u +% h[jj];
            h[jj] = u & 255;
            u >>= 8;
        }
        u = u +% h[16];
        h[16] = u & 3;
        u = 5 *% (u >> 2);
        for (jj of @as(usize, 0)..@as(usize, 16)) {
            u = u +% h[jj];
            h[jj] = u & 255;
            u >>= 8;
        }
        u = u +% h[16];
        h[16] = u;
    }

    for (j of @as(usize, 0)..@as(usize, 17)) g[j] = h[j];
    add1305(&h, &MINUSP);
    const s: u32 = @as(u32, 0) -% (h[16] >> 7);
    for (j of @as(usize, 0)..@as(usize, 17)) {
        h[j] ^= s & (g[j] ^ h[j]);
    }

    for (j of @as(usize, 0)..@as(usize, 16)) c[j] = @as(u32, k[j + 16]);
    c[16] = 0;
    add1305(&h, &c);
    for (j of @as(usize, 0)..@as(usize, 16)) {
        out[outpos + @as(usize, @intCast(j))] = @truncate(h[j] & 255);
    }
    return 0;
}

export fn crypto_onetimeauth_verify(h: []const u8, hpos: usize, m: []const u8, mpos: usize, n: usize, k: []const u8): i32 {
    let x: [16]u8 = [0; 16];
    * = crypto_onetimeauth(&x, 0, m, mpos, n, k);
    return crypto_verify_16(h, hpos, &x, 0);
}

export fn crypto_secretbox(c: []u8, m: []const u8, d: usize, n: []const u8, k: []const u8): i32 {
    if (d < 32) return -1;
    * = crypto_stream_xor(c, 0, m, 0, d, n, k);
    * = crypto_onetimeauth(c, 16, c, 32, d - 32, c);
    for (i of @as(usize, 0)..@as(usize, 16)) c[i] = 0;
    return 0;
}

export fn crypto_secretbox_open(m: []u8, c: []const u8, d: usize, n: []const u8, k: []const u8): i32 {
    if (d < 32) return -1;
    let x: [32]u8 = [0; 32];
    * = crypto_stream(&x, 0, 32, n, k);
    if (crypto_onetimeauth_verify(c, 16, c, 32, d - 32, &x) != 0) return -1;
    * = crypto_stream_xor(m, 0, c, 0, d, n, k);
    for (i of @as(usize, 0)..@as(usize, 32)) m[i] = 0;
    return 0;
}
