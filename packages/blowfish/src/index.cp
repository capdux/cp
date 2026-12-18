// Source: crates.io/blowfish@0.10.0 (https://github.com/RustCrypto/block-ciphers, MIT OR Apache-2.0) | Upstream LOC: 441 -> CP LOC: 375 (85.0%)
const std = @import("std");
import { P, S } from "./consts.cp";
export { P, S } from "./consts.cp";

export const KEY_SIZE: usize = 56;
export const MIN_KEY_SIZE: usize = 4;
export const BLOCK_SIZE: usize = 8;
export const PAR_BLOCKS_SIZE: usize = 1;

export enum ByteOrder { BigEndian, LittleEndian }

export fn nextU32Wrap(buf: []const u8, offset: *usize): u32 {
    let v: u32 = 0;
    let k: usize = 0;
    while (k < 4) {
        if (offset.* >= buf.len) offset.* = 0;
        v = (v << 8) | @as(u32, buf[offset.*]);
        offset.* += 1;
        k += 1;
    }
    return v;
}

fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32 {
    const e: std.builtin.Endian = if (order == ByteOrder.BigEndian) .big else .little;
    return [std.mem.readInt(u32, block[0..4], e), std.mem.readInt(u32, block[4..8], e)];
}

fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8 {
    const e: std.builtin.Endian = if (order == ByteOrder.BigEndian) .big else .little;
    let out: [8]u8 = undefined;
    std.mem.writeInt(u32, out[0..4], words[0], e);
    std.mem.writeInt(u32, out[4..8], words[1], e);
    return out;
}

export struct Blowfish {
    pub s: [4][256]u32,
    pub p: [18]u32,
    pub order: ByteOrder,

    pub static fn initState(): Blowfish { return Blowfish{ s: S, p: P, order: ByteOrder.BigEndian }; }
    pub static fn initStateWithOrder(order: ByteOrder): Blowfish { return Blowfish{ s: S, p: P, order: order }; }

    pub static fn new(key: [56]u8): Blowfish {
        let bf = Blowfish.initState();
        bf.expandKey(&key);
        return bf;
    }

    pub static fn newFromSlice(key: []const u8): Blowfish! {
        return Blowfish.newFromSliceWithOrder(key, ByteOrder.BigEndian);
    }

    pub static fn newFromSliceWithOrder(key: []const u8, order: ByteOrder): Blowfish! {
        if (key.len < MIN_KEY_SIZE || key.len > KEY_SIZE) return error.InvalidLength;
        let bf = Blowfish.initStateWithOrder(order);
        bf.expandKey(key);
        return bf;
    }

    pub static fn keySize(): usize { return KEY_SIZE; }
    pub static fn blockSize(): usize { return BLOCK_SIZE; }
    pub static fn parBlocksSize(): usize { return PAR_BLOCKS_SIZE; }
    pub fn clone(): Blowfish { return Blowfish{ s: _.s, p: _.p, order: _.order }; }

    pub fn roundFunction(x: u32): u32 {
        const a = _.s[0][@as(usize, x >> 24)];
        const b = _.s[1][@as(usize, (x >> 16) & 0xff)];
        const c = _.s[2][@as(usize, (x >> 8) & 0xff)];
        const d = _.s[3][@as(usize, x & 0xff)];
        return ((a +% b) ^ c) +% d;
    }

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
        return [r ^ _.p[17], l ^ _.p[16]];
    }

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
        return [r ^ _.p[0], l ^ _.p[1]];
    }

    pub fn expandKey(*_, key: []const u8) {
        let key_pos: usize = 0;
        let i: usize = 0;
        while (i < 18) { _.p[i] ^= nextU32Wrap(key, &key_pos); i += 1; }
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

    pub fn encryptBlock(block: [8]u8): [8]u8 { return writeU32Pair(_.encryptWords(readU32Pair(block, _.order)), _.order); }
    pub fn decryptBlock(block: [8]u8): [8]u8 { return writeU32Pair(_.decryptWords(readU32Pair(block, _.order)), _.order); }
    pub fn encryptBlockInPlace(block: *[8]u8) { block.* = _.encryptBlock(block.*); }
    pub fn decryptBlockInPlace(block: *[8]u8) { block.* = _.decryptBlock(block.*); }
    pub fn encryptBlocks(blocks: [][8]u8) {
        let i: usize = 0;
        while (i < blocks.len) { blocks[i] = _.encryptBlock(blocks[i]); i += 1; }
    }
    pub fn decryptBlocks(blocks: [][8]u8) {
        let i: usize = 0;
        while (i < blocks.len) { blocks[i] = _.decryptBlock(blocks[i]); i += 1; }
    }
    pub fn algorithmName(): []const u8 { return if (_.order == ByteOrder.BigEndian) "Blowfish<BE>" else "Blowfish<LE>"; }
    pub fn debugString(): []const u8 { return if (_.order == ByteOrder.BigEndian) "Blowfish<BE> { ... }" else "Blowfish<LE> { ... }"; }

    pub fn zeroize(*_) {
        std.crypto.secureZero(u32, &_.p);
        let i: usize = 0;
        while (i < 4) { std.crypto.secureZero(u32, &_.s[i]); i += 1; }
    }
    pub fn deinit(*_) { _.zeroize(); }

    pub fn saltedExpandKey(*_, salt: []const u8, key: []const u8) {
        let key_pos: usize = 0;
        let i: usize = 0;
        while (i < 18) { _.p[i] ^= nextU32Wrap(key, &key_pos); i += 1; }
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
            while (j < 128) {
                lr[0] ^= nextU32Wrap(salt, &salt_pos);
                lr[1] ^= nextU32Wrap(salt, &salt_pos);
                lr = _.encryptWords(lr);
                _.s[i][2 * j] = lr[0];
                _.s[i][2 * j + 1] = lr[1];
                j += 1;
            }
            i += 1;
        }
    }

    pub static fn bcInitState(): Blowfish { return Blowfish.initState(); }
    pub fn bcEncrypt(lr: [2]u32): [2]u32 { return _.encryptWords(lr); }
    pub fn bcExpandKey(*_, key: []const u8) { _.expandKey(key); }
}

export struct BlowfishLE {
    pub inner: Blowfish,

    pub static fn new(key: [56]u8): BlowfishLE {
        let bf = Blowfish.initStateWithOrder(ByteOrder.LittleEndian);
        bf.expandKey(&key);
        return BlowfishLE{ inner: bf };
    }
    pub static fn newFromSlice(key: []const u8): BlowfishLE! {
        return BlowfishLE{ inner: try Blowfish.newFromSliceWithOrder(key, ByteOrder.LittleEndian) };
    }
    pub fn encryptBlock(block: [8]u8): [8]u8 { return _.inner.encryptBlock(block); }
    pub fn decryptBlock(block: [8]u8): [8]u8 { return _.inner.decryptBlock(block); }
    pub fn encryptBlockInPlace(block: *[8]u8) { _.inner.encryptBlockInPlace(block); }
    pub fn decryptBlockInPlace(block: *[8]u8) { _.inner.decryptBlockInPlace(block); }
    pub fn algorithmName(): []const u8 { return _.inner.algorithmName(); }
    pub fn debugString(): []const u8 { return _.inner.debugString(); }
    pub fn clone(): BlowfishLE { return BlowfishLE{ inner: _.inner.clone() }; }
    pub fn zeroize(*_) { _.inner.zeroize(); }
    pub fn deinit(*_) { _.inner.deinit(); }
}
