// CBC (Cipher Block Chaining) mode mixin for DES and 3DES-EDE.
// Ported from indutny/des.js/lib/des/cbc.js.

const std = @import("std");
import { BLOCK_SIZE, CipherType, CipherError, CipherOptions, StreamCipher } from "./cipher.cp";
import { DesCore } from "./des.cp";
import { EdeCore } from "./ede.cp";

pub const CBCState = struct {
    pub iv: [BLOCK_SIZE]u8 = std.mem.zeroes([BLOCK_SIZE]u8),

    pub static fn init(iv_slice: []const u8): CipherError!CBCState {
        if (iv_slice.len != BLOCK_SIZE) {
            return CipherError.InvalidIvLength;
        }
        let st = CBCState {};
        for (i of 0..BLOCK_SIZE) {
            st.iv[i] = iv_slice[i];
        }
        return st;
    }
};

pub fn CbcCore(comptime BaseCore: type): type {
    return struct {
        pub base: BaseCore,
        pub state: CBCState,
        pub cipher_type: CipherType,

        pub static fn init(options: CipherOptions): CipherError!@This() {
            const iv_slice = options.iv ?? return CipherError.InvalidIvLength;
            const st = try CBCState.init(iv_slice);
            const b = try BaseCore.init(options.cipher_type, options.key);
            return .{
                base: b,
                state: st,
                cipher_type: options.cipher_type,
            };
        }

        pub fn transformBlock(*_, inp: []const u8, out: []u8) {
            if (_.cipher_type == CipherType.encrypt) {
                for (i of 0..BLOCK_SIZE) {
                    _.state.iv[i] ^= inp[i];
                }
                _.base.transformBlock(_.state.iv[0..BLOCK_SIZE], out);
                for (i of 0..BLOCK_SIZE) {
                    _.state.iv[i] = out[i];
                }
            } else {
                let prev_ct: [BLOCK_SIZE]u8 = std.mem.zeroes([BLOCK_SIZE]u8);
                for (i of 0..BLOCK_SIZE) {
                    prev_ct[i] = inp[i];
                }
                _.base.transformBlock(inp, out);
                for (i of 0..BLOCK_SIZE) {
                    out[i] ^= _.state.iv[i];
                }
                for (i of 0..BLOCK_SIZE) {
                    _.state.iv[i] = prev_ct[i];
                }
            }
        }

        pub fn zeroize(*_) {
            _.base.zeroize();
            for (i of 0..BLOCK_SIZE) {
                _.state.iv[i] = 0;
            }
        }
    };
}

/// Instantiate a CBC-mode streaming cipher over a block core (`DesCore` or `EdeCore`).
pub fn instantiate(comptime BaseCore: type): type {
    return struct {
        pub stream: StreamCipher(CbcCore(BaseCore)),

        pub static fn create(options: CipherOptions): CipherError!@This() {
            const core = try CbcCore(BaseCore).init(options);
            return .{
                stream: StreamCipher(CbcCore(BaseCore)).fromImpl(options.cipher_type, options.padding, core),
            };
        }

        pub fn update(*_, alloc: std.mem.Allocator, data: []const u8): ![]u8 {
            return _.stream.update(alloc, data);
        }

        pub fn final(*_, alloc: std.mem.Allocator, extra: ([]const u8)?): ![]u8 {
            return _.stream.final(alloc, extra);
        }

        pub fn zeroize(*_) {
            _.stream.core.zeroize();
        }
    };
}

pub const DesCbc = instantiate(DesCore);
pub const EdeCbc = instantiate(EdeCore);
