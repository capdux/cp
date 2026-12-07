// Triple DES (3DES) block ciphers: TdesEde3, TdesEee3, TdesEde2, TdesEee2.
// 1:1 port of `des/src/tdes.rs`.

import { Des, DES_BLOCK_SIZE } from "./des.cp";
import { genKeys, readBeU64, writeBeU64 } from "./utils.cp";

pub const TDES3_KEY_SIZE: usize = 24;
pub const TDES2_KEY_SIZE: usize = 16;

/// Triple DES (3-key EDE mode: Encrypt(K1) -> Decrypt(K2) -> Encrypt(K3)).
pub struct TdesEde3 {
    pub d1: Des = Des {},
    pub d2: Des = Des {},
    pub d3: Des = Des {},

    pub static fn new(key: [24]u8): TdesEde3 {
        return TdesEde3 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
            d3: Des { keys: genKeys(readBeU64(key[16..24])) },
        };
    }

    pub static fn newFromSlice(key: []const u8): TdesEde3? {
        if (key.len != TDES3_KEY_SIZE) return null;
        return TdesEde3 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
            d3: Des { keys: genKeys(readBeU64(key[16..24])) },
        };
    }

    pub fn encryptU64(data_in: u64): u64 {
        let data = _.d1.encryptU64(data_in);
        data = _.d2.decryptU64(data);
        return _.d3.encryptU64(data);
    }

    pub fn decryptU64(data_in: u64): u64 {
        let data = _.d3.decryptU64(data_in);
        data = _.d2.encryptU64(data);
        return _.d1.decryptU64(data);
    }

    pub fn encryptBlock(block: *[8]u8) {
        writeBeU64(_.encryptU64(readBeU64(block)), block);
    }

    pub fn decryptBlock(block: *[8]u8) {
        writeBeU64(_.decryptU64(readBeU64(block)), block);
    }

    pub fn encryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.encryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn decryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.decryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn zeroize(*_) {
        _.d1.zeroize();
        _.d2.zeroize();
        _.d3.zeroize();
    }

    pub static fn algName(): []const u8 {
        return "TdesEde3";
    }
}

/// Triple DES (3-key EEE mode: Encrypt(K1) -> Encrypt(K2) -> Encrypt(K3)).
pub struct TdesEee3 {
    pub d1: Des = Des {},
    pub d2: Des = Des {},
    pub d3: Des = Des {},

    pub static fn new(key: [24]u8): TdesEee3 {
        return TdesEee3 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
            d3: Des { keys: genKeys(readBeU64(key[16..24])) },
        };
    }

    pub static fn newFromSlice(key: []const u8): TdesEee3? {
        if (key.len != TDES3_KEY_SIZE) return null;
        return TdesEee3 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
            d3: Des { keys: genKeys(readBeU64(key[16..24])) },
        };
    }

    pub fn encryptU64(data_in: u64): u64 {
        let data = _.d1.encryptU64(data_in);
        data = _.d2.encryptU64(data);
        return _.d3.encryptU64(data);
    }

    pub fn decryptU64(data_in: u64): u64 {
        let data = _.d3.decryptU64(data_in);
        data = _.d2.decryptU64(data);
        return _.d1.decryptU64(data);
    }

    pub fn encryptBlock(block: *[8]u8) {
        writeBeU64(_.encryptU64(readBeU64(block)), block);
    }

    pub fn decryptBlock(block: *[8]u8) {
        writeBeU64(_.decryptU64(readBeU64(block)), block);
    }

    pub fn encryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.encryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn decryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.decryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn zeroize(*_) {
        _.d1.zeroize();
        _.d2.zeroize();
        _.d3.zeroize();
    }

    pub static fn algName(): []const u8 {
        return "TdesEee3";
    }
}

/// Triple DES (2-key EDE mode: Encrypt(K1) -> Decrypt(K2) -> Encrypt(K1)).
pub struct TdesEde2 {
    pub d1: Des = Des {},
    pub d2: Des = Des {},

    pub static fn new(key: [16]u8): TdesEde2 {
        return TdesEde2 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
        };
    }

    pub static fn newFromSlice(key: []const u8): TdesEde2? {
        if (key.len != TDES2_KEY_SIZE) return null;
        return TdesEde2 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
        };
    }

    pub fn encryptU64(data_in: u64): u64 {
        let data = _.d1.encryptU64(data_in);
        data = _.d2.decryptU64(data);
        return _.d1.encryptU64(data);
    }

    pub fn decryptU64(data_in: u64): u64 {
        let data = _.d1.decryptU64(data_in);
        data = _.d2.encryptU64(data);
        return _.d1.decryptU64(data);
    }

    pub fn encryptBlock(block: *[8]u8) {
        writeBeU64(_.encryptU64(readBeU64(block)), block);
    }

    pub fn decryptBlock(block: *[8]u8) {
        writeBeU64(_.decryptU64(readBeU64(block)), block);
    }

    pub fn encryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.encryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn decryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.decryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn zeroize(*_) {
        _.d1.zeroize();
        _.d2.zeroize();
    }

    pub static fn algName(): []const u8 {
        return "TdesEde2";
    }
}

/// Triple DES (2-key EEE mode: Encrypt(K1) -> Encrypt(K2) -> Encrypt(K1)).
pub struct TdesEee2 {
    pub d1: Des = Des {},
    pub d2: Des = Des {},

    pub static fn new(key: [16]u8): TdesEee2 {
        return TdesEee2 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
        };
    }

    pub static fn newFromSlice(key: []const u8): TdesEee2? {
        if (key.len != TDES2_KEY_SIZE) return null;
        return TdesEee2 {
            d1: Des { keys: genKeys(readBeU64(key[0..8])) },
            d2: Des { keys: genKeys(readBeU64(key[8..16])) },
        };
    }

    pub fn encryptU64(data_in: u64): u64 {
        let data = _.d1.encryptU64(data_in);
        data = _.d2.encryptU64(data);
        return _.d1.encryptU64(data);
    }

    pub fn decryptU64(data_in: u64): u64 {
        let data = _.d1.decryptU64(data_in);
        data = _.d2.decryptU64(data);
        return _.d1.decryptU64(data);
    }

    pub fn encryptBlock(block: *[8]u8) {
        writeBeU64(_.encryptU64(readBeU64(block)), block);
    }

    pub fn decryptBlock(block: *[8]u8) {
        writeBeU64(_.decryptU64(readBeU64(block)), block);
    }

    pub fn encryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.encryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn decryptBlockCopy(input: []const u8, output: []u8): bool {
        if (input.len < DES_BLOCK_SIZE || output.len < DES_BLOCK_SIZE) return false;
        writeBeU64(_.decryptU64(readBeU64(input[0..8])), output[0..8]);
        return true;
    }

    pub fn zeroize(*_) {
        _.d1.zeroize();
        _.d2.zeroize();
    }

    pub static fn algName(): []const u8 {
        return "TdesEee2";
    }
}
