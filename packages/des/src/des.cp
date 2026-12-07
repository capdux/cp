// Data Encryption Standard (DES) block cipher.
// 1:1 port of `des/src/des.rs`.

import { fp, genKeys, ip, round, readBeU64, writeBeU64, rotr64 } from "./utils.cp";

pub const DES_BLOCK_SIZE: usize = 8;
pub const DES_KEY_SIZE: usize = 8;

/// Data Encryption Standard (DES) 64-bit block cipher with 56-bit effective key (8 bytes).
pub struct Des {
    pub keys: [16]u64 = [0; 16];

    /// Initialize DES cipher from an 8-byte key array.
    pub static fn new(key: [8]u8): Des {
        return Des { keys: genKeys(readBeU64(&key)) };
    }

    /// Initialize DES cipher from an 8-byte key slice. Returns `null` if `key.len != 8`.
    pub static fn newFromSlice(key: []const u8): Des? {
        if (key.len != DES_KEY_SIZE) return null;
        return Des { keys: genKeys(readBeU64(key)) };
    }

    /// Initialize DES cipher directly from a big-endian 64-bit key word.
    pub static fn fromU64(key: u64): Des {
        return Des { keys: genKeys(key) };
    }

    /// Encrypt a 64-bit block word.
    pub fn encryptU64(data_in: u64): u64 {
        let data = ip(data_in);
        for (i of 0..16) {
            data = round(data, _.keys[i]);
        }
        return fp(rotr64(data, 32));
    }

    /// Decrypt a 64-bit block word.
    pub fn decryptU64(data_in: u64): u64 {
        let data = ip(data_in);
        let i: usize = 16;
        while (i > 0) {
            i -= 1;
            data = round(data, _.keys[i]);
        }
        return fp(rotr64(data, 32));
    }

    /// Encrypt a single 8-byte block in place.
    pub fn encryptBlock(block: *[8]u8) {
        const out = _.encryptU64(readBeU64(block));
        writeBeU64(out, block);
    }

    /// Decrypt a single 8-byte block in place.
    pub fn decryptBlock(block: *[8]u8) {
        const out = _.decryptU64(readBeU64(block));
        writeBeU64(out, block);
    }

    /// Encrypt a single 8-byte block from `input` into `output`.
    pub fn encryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        const out = _.encryptU64(readBeU64(input[0..8]));
        writeBeU64(out, output[0..8]);
        return true;
    }

    /// Decrypt a single 8-byte block from `input` into `output`.
    pub fn decryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        const out = _.decryptU64(readBeU64(input[0..8]));
        writeBeU64(out, output[0..8]);
        return true;
    }

    /// Zeroize expanded round subkeys in memory.
    pub fn zeroize(*_) {
        for (i of 0..16) _.keys[i] = 0;
    }

    /// Algorithm display name.
    pub static fn algName(): []const u8 {
        return "Des";
    }
}
