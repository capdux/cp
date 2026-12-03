// @cap/aes — Zero-allocation pure CP FIPS-197 AES-128 / AES-192 / AES-256 block cipher
// Parity with RustCrypto crates.io:aes (MIT OR Apache-2.0)
// Accelerated with comptime 256-entry GF(2^8) multiplication LUTs, 16-lane @Vector(16, u8)
// SIMD AddRoundKey, @memcpy key copy, and zero-copy round-key slicing.

type AesVec16 = @Vector(16, u8);

const AES_SBOX: [256]u8 = @as([256]u8, [
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
]);

const AES_INV_SBOX: [256]u8 = @as([256]u8, [
    0x52, 0x09, 0x6a, 0xd5, 0x30, 0x36, 0xa5, 0x38, 0xbf, 0x40, 0xa3, 0x9e, 0x81, 0xf3, 0xd7, 0xfb,
    0x7c, 0xe3, 0x39, 0x82, 0x9b, 0x2f, 0xff, 0x87, 0x34, 0x8e, 0x43, 0x44, 0xc4, 0xde, 0xe9, 0xcb,
    0x54, 0x7b, 0x94, 0x32, 0xa6, 0xc2, 0x23, 0x3d, 0xee, 0x4c, 0x95, 0x0b, 0x42, 0xfa, 0xc3, 0x4e,
    0x08, 0x2e, 0xa1, 0x66, 0x28, 0xd9, 0x24, 0xb2, 0x76, 0x5b, 0xa2, 0x49, 0x6d, 0x8b, 0xd1, 0x25,
    0x72, 0xf8, 0xf6, 0x64, 0x86, 0x68, 0x98, 0x16, 0xd4, 0xa4, 0x5c, 0xcc, 0x5d, 0x65, 0xb6, 0x92,
    0x6c, 0x70, 0x48, 0x50, 0xfd, 0xed, 0xb9, 0xda, 0x5e, 0x15, 0x46, 0x57, 0xa7, 0x8d, 0x9d, 0x84,
    0x90, 0xd8, 0xab, 0x00, 0x8c, 0xbc, 0xd3, 0x0a, 0xf7, 0xe4, 0x58, 0x05, 0xb8, 0xb3, 0x45, 0x06,
    0xd0, 0x2c, 0x1e, 0x8f, 0xca, 0x3f, 0x0f, 0x02, 0xc1, 0xaf, 0xbd, 0x03, 0x01, 0x13, 0x8a, 0x6b,
    0x3a, 0x91, 0x11, 0x41, 0x4f, 0x67, 0xdc, 0xea, 0x97, 0xf2, 0xcf, 0xce, 0xf0, 0xb4, 0xe6, 0x73,
    0x96, 0xac, 0x74, 0x22, 0xe7, 0xad, 0x35, 0x85, 0xe2, 0xf9, 0x37, 0xe8, 0x1c, 0x75, 0xdf, 0x6e,
    0x47, 0xf1, 0x1a, 0x71, 0x1d, 0x29, 0xc5, 0x89, 0x6f, 0xb7, 0x62, 0x0e, 0xaa, 0x18, 0xbe, 0x1b,
    0xfc, 0x56, 0x3e, 0x4b, 0xc6, 0xd2, 0x79, 0x20, 0x9a, 0xdb, 0xc0, 0xfe, 0x78, 0xcd, 0x5a, 0xf4,
    0x1f, 0xdd, 0xa8, 0x33, 0x88, 0x07, 0xc7, 0x31, 0xb1, 0x12, 0x10, 0x59, 0x27, 0x80, 0xec, 0x5f,
    0x60, 0x51, 0x7f, 0xa9, 0x19, 0xb5, 0x4a, 0x0d, 0x2d, 0xe5, 0x7a, 0x9f, 0x93, 0xc9, 0x9c, 0xef,
    0xa0, 0xe0, 0x3b, 0x4d, 0xae, 0x2a, 0xf5, 0xb0, 0xc8, 0xeb, 0xbb, 0x3c, 0x83, 0x53, 0x99, 0x61,
    0x17, 0x2b, 0x04, 0x7e, 0xba, 0x77, 0xd6, 0x26, 0xe1, 0x69, 0x14, 0x63, 0x55, 0x21, 0x0c, 0x7d,
]);

const AES_RCON: [10]u8 = @as([10]u8, [
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36,
]);

fn aesXtime(x: u8): u8 {
    const shifted: u8 = x << 1;
    if ((x & (0x80 as u8)) != (0 as u8)) {
        return shifted ^ (0x1b as u8);
    }
    return shifted;
}

fn aesMul(a_in: u8, b_in: u8): u8 {
    let a = a_in;
    let b = b_in;
    let p: u8 = 0;
    let i: usize = 0;
    while (i < 8) {
        if ((b & (1 as u8)) != (0 as u8)) {
            p = p ^ a;
        }
        a = aesXtime(a);
        b = b >> 1;
        i += 1;
    }
    return p;
}

fn aesBuildMulLut(factor: u8): [256]u8 {
    @setEvalBranchQuota(100000);
    let lut: [256]u8 = [0; 256];
    let i: usize = 0;
    while (i < 256) {
        lut[i] = aesMul(i as u8, factor);
        i += 1;
    }
    return lut;
}

const AES_XTIME_LUT: [256]u8 = aesBuildMulLut(0x02 as u8);
const AES_MUL9_LUT: [256]u8 = aesBuildMulLut(0x09 as u8);
const AES_MUL11_LUT: [256]u8 = aesBuildMulLut(0x0b as u8);
const AES_MUL13_LUT: [256]u8 = aesBuildMulLut(0x0d as u8);
const AES_MUL14_LUT: [256]u8 = aesBuildMulLut(0x0e as u8);

fn aesSubBytes(state: []u8) {
    let i: usize = 0;
    while (i < 16) {
        state[i] = AES_SBOX[state[i] as usize];
        i += 1;
    }
}

fn aesInvSubBytes(state: []u8) {
    let i: usize = 0;
    while (i < 16) {
        state[i] = AES_INV_SBOX[state[i] as usize];
        i += 1;
    }
}

fn aesShiftRows(s: []u8) {
    // Row 1: shift left by 1
    const t1 = s[1];
    s[1] = s[5];
    s[5] = s[9];
    s[9] = s[13];
    s[13] = t1;
    // Row 2: shift left by 2
    const t2 = s[2];
    const t6 = s[6];
    s[2] = s[10];
    s[6] = s[14];
    s[10] = t2;
    s[14] = t6;
    // Row 3: shift left by 3 (right by 1)
    const t15 = s[15];
    s[15] = s[11];
    s[11] = s[7];
    s[7] = s[3];
    s[3] = t15;
}

fn aesInvShiftRows(s: []u8) {
    // Row 1: shift right by 1
    const t13 = s[13];
    s[13] = s[9];
    s[9] = s[5];
    s[5] = s[1];
    s[1] = t13;
    // Row 2: shift right by 2
    const t2 = s[2];
    const t6 = s[6];
    s[2] = s[10];
    s[6] = s[14];
    s[10] = t2;
    s[14] = t6;
    // Row 3: shift right by 3 (left by 1)
    const t3 = s[3];
    s[3] = s[7];
    s[7] = s[11];
    s[11] = s[15];
    s[15] = t3;
}

fn aesMixColumns(s: []u8) {
    let c: usize = 0;
    while (c < 4) {
        const idx = c * 4;
        const a0 = s[idx];
        const a1 = s[idx + 1];
        const a2 = s[idx + 2];
        const a3 = s[idx + 3];
        const t = a0 ^ a1 ^ a2 ^ a3;
        s[idx] = a0 ^ t ^ AES_XTIME_LUT[(a0 ^ a1) as usize];
        s[idx + 1] = a1 ^ t ^ AES_XTIME_LUT[(a1 ^ a2) as usize];
        s[idx + 2] = a2 ^ t ^ AES_XTIME_LUT[(a2 ^ a3) as usize];
        s[idx + 3] = a3 ^ t ^ AES_XTIME_LUT[(a3 ^ a0) as usize];
        c += 1;
    }
}

fn aesInvMixColumns(s: []u8) {
    let c: usize = 0;
    while (c < 4) {
        const idx = c * 4;
        const a0 = s[idx] as usize;
        const a1 = s[idx + 1] as usize;
        const a2 = s[idx + 2] as usize;
        const a3 = s[idx + 3] as usize;
        s[idx] = AES_MUL14_LUT[a0] ^ AES_MUL11_LUT[a1] ^ AES_MUL13_LUT[a2] ^ AES_MUL9_LUT[a3];
        s[idx + 1] = AES_MUL9_LUT[a0] ^ AES_MUL14_LUT[a1] ^ AES_MUL11_LUT[a2] ^ AES_MUL13_LUT[a3];
        s[idx + 2] = AES_MUL13_LUT[a0] ^ AES_MUL9_LUT[a1] ^ AES_MUL14_LUT[a2] ^ AES_MUL11_LUT[a3];
        s[idx + 3] = AES_MUL11_LUT[a0] ^ AES_MUL13_LUT[a1] ^ AES_MUL9_LUT[a2] ^ AES_MUL14_LUT[a3];
        c += 1;
    }
}

fn aesAddRoundKey(s: []u8, rk: []const u8, round: usize) {
    const off = round * 16;
    const sv: AesVec16 = s[0..16][0..16].*;
    const rv: AesVec16 = rk[off .. off + 16][0..16].*;
    const out: [16]u8 = sv ^ rv;
    @memcpy(s[0..16], out[0..16]);
}

fn aesExpandKey(key: []const u8, nk: usize, nr: usize, rk: []u8) {
    const totalWords = 4 * (nr + 1);
    @memcpy(rk[0 .. nk * 4], key[0 .. nk * 4]);
    let w: usize = nk;
    while (w < totalWords) {
        const prev = (w - 1) * 4;
        let t0 = rk[prev];
        let t1 = rk[prev + 1];
        let t2 = rk[prev + 2];
        let t3 = rk[prev + 3];
        if ((w % nk) == 0) {
            const tmp = t0;
            t0 = AES_SBOX[t1 as usize] ^ AES_RCON[(w / nk) - 1];
            t1 = AES_SBOX[t2 as usize];
            t2 = AES_SBOX[t3 as usize];
            t3 = AES_SBOX[tmp as usize];
        } else if (nk > 6 && (w % nk) == 4) {
            t0 = AES_SBOX[t0 as usize];
            t1 = AES_SBOX[t1 as usize];
            t2 = AES_SBOX[t2 as usize];
            t3 = AES_SBOX[t3 as usize];
        }
        const back = (w - nk) * 4;
        const dst = w * 4;
        rk[dst] = rk[back] ^ t0;
        rk[dst + 1] = rk[back + 1] ^ t1;
        rk[dst + 2] = rk[back + 2] ^ t2;
        rk[dst + 3] = rk[back + 3] ^ t3;
        w += 1;
    }
}

fn aesEncryptCore(block: [16]u8, rk: []const u8, nr: usize): [16]u8 {
    let s: [16]u8 = block;
    aesAddRoundKey(s[0..16], rk, 0);
    let r: usize = 1;
    while (r < nr) {
        aesSubBytes(s[0..16]);
        aesShiftRows(s[0..16]);
        aesMixColumns(s[0..16]);
        aesAddRoundKey(s[0..16], rk, r);
        r += 1;
    }
    aesSubBytes(s[0..16]);
    aesShiftRows(s[0..16]);
    aesAddRoundKey(s[0..16], rk, nr);
    return s;
}

fn aesDecryptCore(block: [16]u8, rk: []const u8, nr: usize): [16]u8 {
    let s: [16]u8 = block;
    aesAddRoundKey(s[0..16], rk, nr);
    let r: usize = nr - 1;
    while (r >= 1) {
        aesInvShiftRows(s[0..16]);
        aesInvSubBytes(s[0..16]);
        aesAddRoundKey(s[0..16], rk, r);
        aesInvMixColumns(s[0..16]);
        r -= 1;
    }
    aesInvShiftRows(s[0..16]);
    aesInvSubBytes(s[0..16]);
    aesAddRoundKey(s[0..16], rk, 0);
    return s;
}

/// FIPS-197 AES-128 block cipher (10 rounds, 128-bit key).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aes128 {
    rk: [176]u8;

    static fn new(key: [16]u8): Aes128 {
        let rk: [176]u8 = undefined;
        let k: [16]u8 = key;
        aesExpandKey(k[0..16], 4, 10, rk[0..176]);
        return Aes128{ rk: rk };
    }

    fn encryptBlock(block: [16]u8): [16]u8 {
        return aesEncryptCore(block, _.rk[0..176], 10);
    }

    fn decryptBlock(block: [16]u8): [16]u8 {
        return aesDecryptCore(block, _.rk[0..176], 10);
    }
}

/// FIPS-197 AES-192 block cipher (12 rounds, 192-bit key).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aes192 {
    rk: [208]u8;

    static fn new(key: [24]u8): Aes192 {
        let rk: [208]u8 = undefined;
        let k: [24]u8 = key;
        aesExpandKey(k[0..24], 6, 12, rk[0..208]);
        return Aes192{ rk: rk };
    }

    fn encryptBlock(block: [16]u8): [16]u8 {
        return aesEncryptCore(block, _.rk[0..208], 12);
    }

    fn decryptBlock(block: [16]u8): [16]u8 {
        return aesDecryptCore(block, _.rk[0..208], 12);
    }
}

/// FIPS-197 AES-256 block cipher (14 rounds, 256-bit key).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Aes256 {
    rk: [240]u8;

    static fn new(key: [32]u8): Aes256 {
        let rk: [240]u8 = undefined;
        let k: [32]u8 = key;
        aesExpandKey(k[0..32], 8, 14, rk[0..240]);
        return Aes256{ rk: rk };
    }

    fn encryptBlock(block: [16]u8): [16]u8 {
        return aesEncryptCore(block, _.rk[0..240], 14);
    }

    fn decryptBlock(block: [16]u8): [16]u8 {
        return aesDecryptCore(block, _.rk[0..240], 14);
    }
}
