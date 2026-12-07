// Triple-DES EDE (24-byte 3-key) streaming ECB block cipher wrapping `packages/des`.
// Ported from indutny/des.js/lib/des/ede.js.

const std = @import("std");
import { TdesEde3, TDES3_KEY_SIZE, DES_BLOCK_SIZE } from "des";
import { CipherType, CipherError, CipherOptions, StreamCipher } from "./cipher.cp";

pub const EdeCore = struct {
    pub cipher: TdesEde3 = TdesEde3 {},
    pub cipher_type: CipherType = CipherType.encrypt,

    pub static fn init(cipher_type: CipherType, key: []const u8): CipherError!EdeCore {
        if (key.len != TDES3_KEY_SIZE) {
            return CipherError.InvalidKeyLength;
        }
        const c = TdesEde3.newFromSlice(key) ?? return CipherError.InvalidKeyLength;
        return EdeCore {
            cipher: c,
            cipher_type: cipher_type,
        };
    }

    pub fn transformBlock(*_, inp: []const u8, out: []u8) {
        if (_.cipher_type == CipherType.encrypt) {
            * = _.cipher.encryptBlockCopy(inp, out);
        } else {
            * = _.cipher.decryptBlockCopy(inp, out);
        }
    }

    pub fn zeroize(*_) {
        _.cipher.zeroize();
    }
};

pub const EDE = struct {
    pub stream: StreamCipher(EdeCore),

    pub static fn create(options: CipherOptions): CipherError!EDE {
        const core = try EdeCore.init(options.cipher_type, options.key);
        return EDE {
            stream: StreamCipher(EdeCore).fromImpl(options.cipher_type, options.padding, core),
        };
    }

    pub static fn blockSize(): usize {
        return DES_BLOCK_SIZE;
    }

    pub fn update(*_, alloc: std.mem.Allocator, data: []const u8): ![]u8 {
        return _.stream.update(alloc, data);
    }

    pub fn final(*_, alloc: std.mem.Allocator, extra: ([]const u8)?): ![]u8 {
        return _.stream.final(alloc, extra);
    }

    pub fn transformBlock(*_, inp: []const u8, out: []u8) {
        _.stream.core.transformBlock(inp, out);
    }

    pub fn zeroize(*_) {
        _.stream.core.zeroize();
    }
};
