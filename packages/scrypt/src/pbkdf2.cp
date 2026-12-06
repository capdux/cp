// packages/scrypt/src/pbkdf2.cp — Pure-CP SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256 & constant-time compare
// Implements RFC 6234 (SHA-256), RFC 2104 (HMAC), and RFC 2898 / RFC 7914 (PBKDF2-HMAC-SHA256)
// with zero external C dependencies.

const SHA256_K: [64]u32 = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

fn rotr32(x: u32, n: u5): u32 {
    const shift_left: u5 = @intCast(32 - @as(u32, n));
    return (x >> n) | (x << shift_left);
}

fn readU32Be(b: []const u8, off: usize): u32 {
    return (@as(u32, b[off]) << 24)
        | (@as(u32, b[off + 1]) << 16)
        | (@as(u32, b[off + 2]) << 8)
        | @as(u32, b[off + 3]);
}

fn writeU32Be(out: []u8, off: usize, v: u32) {
    out[off] = @truncate(v >> 24);
    out[off + 1] = @truncate(v >> 16);
    out[off + 2] = @truncate(v >> 8);
    out[off + 3] = @truncate(v);
}

/// Streaming RFC 6234 SHA-256 hasher.
pub struct Sha256 {
    pub state: [8]u32 = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    ];
    pub buf: [64]u8 = [0; 64];
    pub buf_len: usize = 0;
    pub total_len: u64 = 0;

    /// Initialize a fresh SHA-256 context.
    pub static fn init(): Sha256 {
        return Sha256 {};
    }

    fn compress(*_, block: []const u8) {
        let w: [64]u32 = [0; 64];
        let i: usize = 0;
        while (i < 16) {
            w[i] = readU32Be(block, i * 4);
            i += 1;
        }
        while (i < 64) {
            const s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] +% s0 +% w[i - 7] +% s1;
            i += 1;
        }

        let a = _.state[0];
        let b = _.state[1];
        let c = _.state[2];
        let d = _.state[3];
        let e = _.state[4];
        let f = _.state[5];
        let g = _.state[6];
        let h = _.state[7];

        let r: usize = 0;
        while (r < 64) {
            const s1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
            const ch = (e & f) ^ ((~e) & g);
            const temp1 = h +% s1 +% ch +% SHA256_K[r] +% w[r];
            const s0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
            const maj = (a & b) ^ (a & c) ^ (b & c);
            const temp2 = s0 +% maj;

            h = g;
            g = f;
            f = e;
            e = d +% temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 +% temp2;
            r += 1;
        }

        _.state[0] +%= a;
        _.state[1] +%= b;
        _.state[2] +%= c;
        _.state[3] +%= d;
        _.state[4] +%= e;
        _.state[5] +%= f;
        _.state[6] +%= g;
        _.state[7] +%= h;
    }

    /// Absorb `data` into the running SHA-256 hash.
    pub fn update(*_, data: []const u8) {
        let pos: usize = 0;
        _.total_len += data.len as u64;

        if (_.buf_len > 0) {
            const need = 64 - _.buf_len;
            const take: usize = if (data.len < need) data.len else need;
            let i: usize = 0;
            while (i < take) {
                _.buf[_.buf_len + i] = data[i];
                i += 1;
            }
            _.buf_len += take;
            pos += take;
            if (_.buf_len == 64) {
                _.compress(_.buf[0..64]);
                _.buf_len = 0;
            }
        }

        while (pos + 64 <= data.len) {
            _.compress(data[pos..pos + 64]);
            pos += 64;
        }

        while (pos < data.len) {
            _.buf[_.buf_len] = data[pos];
            _.buf_len += 1;
            pos += 1;
        }
    }

    /// Finalize the SHA-256 digest into `out` (must be at least 32 bytes).
    pub fn finalize(*_, out: []u8) {
        const bit_len: u64 = _.total_len * 8;
        _.buf[_.buf_len] = 0x80;
        _.buf_len += 1;

        if (_.buf_len > 56) {
            while (_.buf_len < 64) {
                _.buf[_.buf_len] = 0;
                _.buf_len += 1;
            }
            _.compress(_.buf[0..64]);
            _.buf_len = 0;
        }

        while (_.buf_len < 56) {
            _.buf[_.buf_len] = 0;
            _.buf_len += 1;
        }

        _.buf[56] = @truncate(bit_len >> 56);
        _.buf[57] = @truncate(bit_len >> 48);
        _.buf[58] = @truncate(bit_len >> 40);
        _.buf[59] = @truncate(bit_len >> 32);
        _.buf[60] = @truncate(bit_len >> 24);
        _.buf[61] = @truncate(bit_len >> 16);
        _.buf[62] = @truncate(bit_len >> 8);
        _.buf[63] = @truncate(bit_len);
        _.compress(_.buf[0..64]);

        let i: usize = 0;
        while (i < 8) {
            writeU32Be(out, i * 4, _.state[i]);
            i += 1;
        }
    }
}

/// Compute one-shot SHA-256 of `data` into `out` (32 bytes).
pub fn sha256(data: []const u8, out: []u8) {
    let h = Sha256.init();
    h.update(data);
    h.finalize(out);
}

/// Streaming RFC 2104 HMAC-SHA256.
pub struct HmacSha256 {
    pub inner: Sha256 = Sha256.init();
    pub outer: Sha256 = Sha256.init();

    /// Initialize HMAC-SHA256 with `key`.
    pub static fn init(key: []const u8): HmacSha256 {
        let key_block: [64]u8 = [0; 64];
        if (key.len > 64) {
            sha256(key, key_block[0..32]);
        } else {
            let i: usize = 0;
            while (i < key.len) {
                key_block[i] = key[i];
                i += 1;
            }
        }

        let ipad: [64]u8 = [0; 64];
        let opad: [64]u8 = [0; 64];
        let j: usize = 0;
        while (j < 64) {
            ipad[j] = key_block[j] ^ 0x36;
            opad[j] = key_block[j] ^ 0x5c;
            j += 1;
        }

        let inner = Sha256.init();
        inner.update(ipad[0..64]);
        let outer = Sha256.init();
        outer.update(opad[0..64]);

        return HmacSha256 {
            inner: inner,
            outer: outer,
        };
    }

    /// Feed message bytes into the HMAC.
    pub fn update(*_, data: []const u8) {
        _.inner.update(data);
    }

    /// Finalize HMAC-SHA256 tag into `out` (32 bytes).
    pub fn finalize(*_, out: []u8) {
        let inner_hash: [32]u8 = [0; 32];
        _.inner.finalize(inner_hash[0..32]);
        _.outer.update(inner_hash[0..32]);
        _.outer.finalize(out);
    }
}

/// Compute one-shot HMAC-SHA256(key, msg) into `out` (32 bytes).
pub fn hmacSha256(key: []const u8, msg: []const u8, out: []u8) {
    let mac = HmacSha256.init(key);
    mac.update(msg);
    mac.finalize(out);
}

/// RFC 2898 / RFC 7914 PBKDF2-HMAC-SHA256.
/// Derives `output.len` bytes from `password`, `salt`, and `rounds` iterations.
pub fn pbkdf2HmacSha256(password: []const u8, salt: []const u8, rounds: u32, output: []u8) {
    if (output.len == 0) {
        return;
    }
    const base_hmac = HmacSha256.init(password);
    let block_index: u32 = 1;
    let out_pos: usize = 0;

    while (out_pos < output.len) {
        let idx_be: [4]u8 = [0; 4];
        writeU32Be(idx_be[0..4], 0, block_index);

        let mac = base_hmac;
        mac.update(salt);
        mac.update(idx_be[0..4]);

        let u_buf: [32]u8 = [0; 32];
        let t_buf: [32]u8 = [0; 32];
        mac.finalize(u_buf[0..32]);

        let k: usize = 0;
        while (k < 32) {
            t_buf[k] = u_buf[k];
            k += 1;
        }

        let r: u32 = 1;
        while (r < rounds) {
            let mac_r = base_hmac;
            mac_r.update(u_buf[0..32]);
            mac_r.finalize(u_buf[0..32]);
            let j: usize = 0;
            while (j < 32) {
                t_buf[j] ^= u_buf[j];
                j += 1;
            }
            r += 1;
        }

        const rem = output.len - out_pos;
        const copy_len: usize = if (rem < 32) rem else 32;
        let m: usize = 0;
        while (m < copy_len) {
            output[out_pos + m] = t_buf[m];
            m += 1;
        }

        out_pos += copy_len;
        block_index += 1;
    }
}

/// Constant-time byte slice equality comparison (prevents timing side-channels).
pub fn ctEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= a[i] ^ b[i];
        i += 1;
    }
    return diff == 0;
}
