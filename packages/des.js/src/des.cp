// Single-DES streaming ECB block cipher wrapping `packages/des`.
// Ported from indutny/des.js/lib/des/des.js.

const std = @import("std");
import { Des, DES_KEY_SIZE, DES_BLOCK_SIZE } from "des";
import { CipherType, CipherError, CipherOptions, StreamCipher } from "./cipher.cp";

pub const DesCore = struct {
    pub cipher: Des = Des {},
    pub cipher_type: CipherType = CipherType.encrypt,

    pub static fn init(cipher_type: CipherType, key: []const u8): CipherError!DesCore {
        if (key.len != DES_KEY_SIZE) {
            return CipherError.InvalidKeyLength;
        }
        const c = Des.newFromSlice(key) ?? return CipherError.InvalidKeyLength;
        return DesCore {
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

pub const DES = struct {
    pub stream: StreamCipher(DesCore),

    pub static fn create(options: CipherOptions): CipherError!DES {
        const core = try DesCore.init(options.cipher_type, options.key);
        return DES {
            stream: StreamCipher(DesCore).fromImpl(options.cipher_type, options.padding, core),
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
