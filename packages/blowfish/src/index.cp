// Source: crates.io/blowfish@0.10.0 (https://github.com/RustCrypto/block-ciphers, MIT OR Apache-2.0) | Upstream LOC: 441 -> CP LOC: 619 (140.4%)
//
// Pure CP implementation of the Blowfish block cipher.
//
// # Security Warning: Hazmat!
//
// This package implements only the low-level block cipher function, and is intended
// for use for implementing higher-level constructions *only*. It is NOT
// intended for direct use in applications.
//
// [Blowfish]: https://en.wikipedia.org/wiki/Blowfish_(cipher)

const std = @import("std");
import { P, S } from "./consts.cp";

export { P, S } from "./consts.cp";

/// Maximum Blowfish key size in bytes (448 bits = 56 bytes, `U56`).
export const KEY_SIZE: usize = 56;

/// Minimum Blowfish key size in bytes (32 bits = 4 bytes).
export const MIN_KEY_SIZE: usize = 4;

/// Blowfish block size in bytes (64 bits = 8 bytes, `U8`).
export const BLOCK_SIZE: usize = 8;

/// Parallel blocks size (`U1`).
export const PAR_BLOCKS_SIZE: usize = 1;

/// Byte order used when reading/writing 64-bit blocks as two `u32` words.
export enum ByteOrder {
    BigEndian,
    LittleEndian,
}

/// Read the next big-endian `u32` from `buf`, wrapping `offset` around `buf.len`.
export fn nextU32Wrap(buf: []const u8, offset: *usize): u32 {
    let v: u32 = 0;
    let k: usize = 0;
    while (k < 4) {
        if (offset.* >= buf.len) {
            offset.* = 0;
        }
        v = (v << 8) | @as(u32, buf[offset.*]);
        offset.* += 1;
        k += 1;
    }
    return v;
}

/// Read two `u32` words from an 8-byte block according to `order`.
fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32 {
    if (order == ByteOrder.BigEndian) {
        let l: u32 = (@as(u32, block[0]) << 24)
            | (@as(u32, block[1]) << 16)
            | (@as(u32, block[2]) << 8)
            | @as(u32, block[3]);
        let r: u32 = (@as(u32, block[4]) << 24)
            | (@as(u32, block[5]) << 16)
            | (@as(u32, block[6]) << 8)
            | @as(u32, block[7]);
        return [l, r];
    } else {
        let l: u32 = @as(u32, block[0])
            | (@as(u32, block[1]) << 8)
            | (@as(u32, block[2]) << 16)
            | (@as(u32, block[3]) << 24);
        let r: u32 = @as(u32, block[4])
            | (@as(u32, block[5]) << 8)
            | (@as(u32, block[6]) << 16)
            | (@as(u32, block[7]) << 24);
        return [l, r];
    }
}

/// Write two `u32` words into an 8-byte block according to `order`.
fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8 {
    let l = words[0];
    let r = words[1];
    if (order == ByteOrder.BigEndian) {
        return [
            @as(u8, @truncate(l >> 24)),
            @as(u8, @truncate(l >> 16)),
            @as(u8, @truncate(l >> 8)),
            @as(u8, @truncate(l)),
            @as(u8, @truncate(r >> 24)),
            @as(u8, @truncate(r >> 16)),
            @as(u8, @truncate(r >> 8)),
            @as(u8, @truncate(r)),
        ];
    } else {
        return [
            @as(u8, @truncate(l)),
            @as(u8, @truncate(l >> 8)),
            @as(u8, @truncate(l >> 16)),
            @as(u8, @truncate(l >> 24)),
            @as(u8, @truncate(r)),
            @as(u8, @truncate(r >> 8)),
            @as(u8, @truncate(r >> 16)),
            @as(u8, @truncate(r >> 24)),
        ];
    }
}

/// Blowfish block cipher instance (Big-Endian by default, matching `Blowfish<BE>`).
export class Blowfish {
    pub s: [4][256]u32,
    pub p: [18]u32,
    pub order: ByteOrder,

    /// Initialize Blowfish state with the standard pi constants (Big-Endian).
    pub static fn initState(): Blowfish {
        return Blowfish {
            s: S,
            p: P,
            order: ByteOrder.BigEndian,
        };
    }

    /// Initialize Blowfish state with the given byte order.
    pub static fn initStateWithOrder(order: ByteOrder): Blowfish {
        return Blowfish {
            s: S,
            p: P,
            order: order,
        };
    }

    /// Construct a new Big-Endian `Blowfish` cipher from a fixed 56-byte key (`KeyInit::new`).
    pub static fn new(key: [56]u8): Blowfish {
        let bf = Blowfish.initState();
        bf.expandKey(&key);
        return bf;
    }

    /// Construct a new Big-Endian `Blowfish` cipher from a variable-length key slice (`4..=56` bytes).
    /// Returns `error.InvalidLength` if `key.len < 4 || key.len > 56`.
    pub static fn newFromSlice(key: []const u8): Blowfish! {
        if (key.len < MIN_KEY_SIZE || key.len > KEY_SIZE) {
            return error.InvalidLength;
        }
        let bf = Blowfish.initState();
        bf.expandKey(key);
        return bf;
    }

    /// Construct a new `Blowfish` cipher with explicit `ByteOrder` from a variable-length key slice.
    pub static fn newFromSliceWithOrder(key: []const u8, order: ByteOrder): Blowfish! {
        if (key.len < MIN_KEY_SIZE || key.len > KEY_SIZE) {
            return error.InvalidLength;
        }
        let bf = Blowfish.initStateWithOrder(order);
        bf.expandKey(key);
        return bf;
    }

    /// Key size in bytes (`KeySizeUser::KeySize` = 56).
    pub static fn keySize(): usize {
        return KEY_SIZE;
    }

    /// Block size in bytes (`BlockSizeUser::BlockSize` = 8).
    pub static fn blockSize(): usize {
        return BLOCK_SIZE;
    }

    /// Parallel block size (`ParBlocksSizeUser::ParBlocksSize` = 1).
    pub static fn parBlocksSize(): usize {
        return PAR_BLOCKS_SIZE;
    }

    /// Clone this cipher state.
    pub fn clone(): Blowfish {
        return Blowfish {
            s: _.s,
            p: _.p,
            order: _.order,
        };
    }

    /// Blowfish Feistel F-function.
    pub fn roundFunction(x: u32): u32 {
        let a = _.s[0][@as(usize, x >> 24)];
        let b = _.s[1][@as(usize, (x >> 16) & 0xff)];
        let c = _.s[2][@as(usize, (x >> 8) & 0xff)];
        let d = _.s[3][@as(usize, x & 0xff)];
        return ((a +% b) ^ c) +% d;
    }

    /// Encrypt a pair of `u32` words `[l, r]` in 16 Feistel rounds.
    pub fn encryptWords(lr: [2]u32): [2]u32 {
        let l = lr[0];
        let r = lr[1];
        let i: usize = 0;
        while (i < 8) {
            l ^= _.p[2 * i];
            r ^= _.roundFunction(l);
            r ^= _.p[2 * i + 1];
            l ^= _.roundFunction(r);
            i += 1;
        }
        l ^= _.p[16];
        r ^= _.p[17];
        return [r, l];
    }

    /// Decrypt a pair of `u32` words `[l, r]` in 16 reverse Feistel rounds.
    pub fn decryptWords(lr: [2]u32): [2]u32 {
        let l = lr[0];
        let r = lr[1];
        let i: usize = 8;
        while (i >= 1) {
            l ^= _.p[2 * i + 1];
            r ^= _.roundFunction(l);
            r ^= _.p[2 * i];
            l ^= _.roundFunction(r);
            i -= 1;
        }
        l ^= _.p[1];
        r ^= _.p[0];
        return [r, l];
    }

    /// Expand a key into the P-array and S-boxes.
    pub fn expandKey(*_, key: []const u8) {
        let key_pos: usize = 0;
        let i: usize = 0;
        while (i < 18) {
            _.p[i] ^= nextU32Wrap(key, &key_pos);
            i += 1;
        }
        let lr: [2]u32 = [0, 0];
        i = 0;
        while (i < 9) {
            lr = _.encryptWords(lr);
            _.p[2 * i] = lr[0];
            _.p[2 * i + 1] = lr[1];
            i += 1;
        }
        i = 0;
        while (i < 4) {
            let j: usize = 0;
            while (j < 128) {
                lr = _.encryptWords(lr);
                _.s[i][2 * j] = lr[0];
                _.s[i][2 * j + 1] = lr[1];
                j += 1;
            }
            i += 1;
        }
    }

    /// Encrypt a single 8-byte block, returning the encrypted block (`BlockCipherEncBackend::encrypt_block`).
    pub fn encryptBlock(block: [8]u8): [8]u8 {
        let words = readU32Pair(block, _.order);
        let out_words = _.encryptWords(words);
        return writeU32Pair(out_words, _.order);
    }

    /// Decrypt a single 8-byte block, returning the decrypted block (`BlockCipherDecBackend::decrypt_block`).
    pub fn decryptBlock(block: [8]u8): [8]u8 {
        let words = readU32Pair(block, _.order);
        let out_words = _.decryptWords(words);
        return writeU32Pair(out_words, _.order);
    }

    /// Encrypt an 8-byte block in place.
    pub fn encryptBlockInPlace(block: *[8]u8) {
        block.* = _.encryptBlock(block.*);
    }

    /// Decrypt an 8-byte block in place.
    pub fn decryptBlockInPlace(block: *[8]u8) {
        block.* = _.decryptBlock(block.*);
    }

    /// Encrypt a slice of 8-byte blocks in place.
    pub fn encryptBlocks(blocks: [][8]u8) {
        let i: usize = 0;
        while (i < blocks.len) {
            blocks[i] = _.encryptBlock(blocks[i]);
            i += 1;
        }
    }

    /// Decrypt a slice of 8-byte blocks in place.
    pub fn decryptBlocks(blocks: [][8]u8) {
        let i: usize = 0;
        while (i < blocks.len) {
            blocks[i] = _.decryptBlock(blocks[i]);
            i += 1;
        }
    }

    /// Return the algorithm name (`AlgorithmName::write_alg_name`).
    pub fn algorithmName(): []const u8 {
        if (_.order == ByteOrder.BigEndian) {
            return "Blowfish<BE>";
        }
        return "Blowfish<LE>";
    }

    /// Return the debug representation (`fmt::Debug`).
    pub fn debugString(): []const u8 {
        if (_.order == ByteOrder.BigEndian) {
            return "Blowfish<BE> { ... }";
        }
        return "Blowfish<LE> { ... }";
    }

    /// Securely zero out P-array and S-boxes (`Zeroize` / `Drop`).
    pub fn zeroize(*_) {
        std.crypto.secureZero(u32, &_.p);
        let i: usize = 0;
        while (i < 4) {
            std.crypto.secureZero(u32, &_.s[i]);
            i += 1;
        }
    }

    /// Drop / cleanup hook that zeroizes key material (`ZeroizeOnDrop`).
    pub fn deinit(*_) {
        _.zeroize();
    }

    // -------------------------------------------------------------------------
    // Bcrypt extension of Blowfish (`#[cfg(feature = "bcrypt")]`)
    // -------------------------------------------------------------------------

    /// Salted key expansion used by Eksblowfish / bcrypt (`Blowfish::salted_expand_key`).
    pub fn saltedExpandKey(*_, salt: []const u8, key: []const u8) {
        let key_pos: usize = 0;
        let i: usize = 0;
        while (i < 18) {
            _.p[i] ^= nextU32Wrap(key, &key_pos);
            i += 1;
        }
        let lr: [2]u32 = [0, 0];
        let salt_pos: usize = 0;
        i = 0;
        while (i < 9) {
            lr[0] ^= nextU32Wrap(salt, &salt_pos);
            lr[1] ^= nextU32Wrap(salt, &salt_pos);
            lr = _.encryptWords(lr);

            _.p[2 * i] = lr[0];
            _.p[2 * i + 1] = lr[1];
            i += 1;
        }
        i = 0;
        while (i < 4) {
            let j: usize = 0;
            while (j < 64) {
                lr[0] ^= nextU32Wrap(salt, &salt_pos);
                lr[1] ^= nextU32Wrap(salt, &salt_pos);
                lr = _.encryptWords(lr);

                _.s[i][4 * j] = lr[0];
                _.s[i][4 * j + 1] = lr[1];

                lr[0] ^= nextU32Wrap(salt, &salt_pos);
                lr[1] ^= nextU32Wrap(salt, &salt_pos);
                lr = _.encryptWords(lr);

                _.s[i][4 * j + 2] = lr[0];
                _.s[i][4 * j + 3] = lr[1];
                j += 1;
            }
            i += 1;
        }
    }

    /// Bcrypt init state (`Blowfish::bc_init_state`).
    pub static fn bcInitState(): Blowfish {
        return Blowfish.initState();
    }

    /// Bcrypt raw 64-bit word-pair encrypt (`Blowfish::bc_encrypt`).
    pub fn bcEncrypt(lr: [2]u32): [2]u32 {
        return _.encryptWords(lr);
    }

    /// Bcrypt expand key (`Blowfish::bc_expand_key`).
    pub fn bcExpandKey(*_, key: []const u8) {
        _.expandKey(key);
    }
}

/// Blowfish variant which uses Little Endian byte order read/writes (`Blowfish<LE>`).
export class BlowfishLE {
    pub inner: Blowfish,

    /// Construct a new Little-Endian `BlowfishLE` cipher from a fixed 56-byte key.
    pub static fn new(key: [56]u8): BlowfishLE {
        let bf = Blowfish.initStateWithOrder(ByteOrder.LittleEndian);
        bf.expandKey(&key);
        return BlowfishLE { inner: bf };
    }

    /// Construct a new Little-Endian `BlowfishLE` cipher from a variable-length key slice (`4..=56` bytes).
    pub static fn newFromSlice(key: []const u8): BlowfishLE! {
        let bf = try Blowfish.newFromSliceWithOrder(key, ByteOrder.LittleEndian);
        return BlowfishLE { inner: bf };
    }

    /// Encrypt a single 8-byte block using Little-Endian byte order.
    pub fn encryptBlock(block: [8]u8): [8]u8 {
        return _.inner.encryptBlock(block);
    }

    /// Decrypt a single 8-byte block using Little-Endian byte order.
    pub fn decryptBlock(block: [8]u8): [8]u8 {
        return _.inner.decryptBlock(block);
    }

    /// Encrypt an 8-byte block in place using Little-Endian byte order.
    pub fn encryptBlockInPlace(block: *[8]u8) {
        _.inner.encryptBlockInPlace(block);
    }

    /// Decrypt an 8-byte block in place using Little-Endian byte order.
    pub fn decryptBlockInPlace(block: *[8]u8) {
        _.inner.decryptBlockInPlace(block);
    }

    /// Return the algorithm name (`"Blowfish<LE>"`).
    pub fn algorithmName(): []const u8 {
        return _.inner.algorithmName();
    }

    /// Return the debug representation (`"Blowfish<LE> { ... }"`).
    pub fn debugString(): []const u8 {
        return _.inner.debugString();
    }

    /// Clone this Little-Endian cipher state.
    pub fn clone(): BlowfishLE {
        return BlowfishLE { inner: _.inner.clone() };
    }

    /// Securely zero out key material.
    pub fn zeroize(*_) {
        _.inner.zeroize();
    }

    /// Drop / cleanup hook that zeroizes key material.
    pub fn deinit(*_) {
        _.inner.deinit();
    }
}
