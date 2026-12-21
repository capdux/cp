// Streaming block cipher base state machine with PKCS#7 / zero padding support.
// Ported from indutny/des.js/lib/des/cipher.js.

const std = @import("std");

pub const BLOCK_SIZE: usize = 8;

pub const CipherType = enum {
    encrypt,
    decrypt,
};

pub const CipherError = error{
    InvalidKeyLength,
    InvalidIvLength,
    NotEnoughDataToDecrypt,
    InvalidPadding,
    OutOfMemory,
};

pub const CipherOptions = struct {
    pub cipher_type: CipherType = CipherType.encrypt,
    pub key: []const u8 = "",
    pub iv: ([]const u8)? = null,
    pub padding: bool = true,
};

/// Generic streaming block buffer driver parameterized by a block-transform implementation
/// `Impl` providing `fn transformBlock(*Impl, inp: []const u8, out: []u8) void`.
pub fn StreamCipher(comptime Impl: type): type {
    return struct {
        pub cipher_type: CipherType = CipherType.encrypt,
        pub padding: bool = true,
        pub buf: [BLOCK_SIZE]u8 = std.mem.zeroes([BLOCK_SIZE]u8),
        pub buf_off: usize = 0,
        pub core: Impl = undefined,

        pub static fn fromImpl(cipher_type: CipherType, padding: bool, core: Impl): @This() {
            return .{
                cipher_type: cipher_type,
                padding: padding,
                buf: std.mem.zeroes([BLOCK_SIZE]u8),
                buf_off: 0,
                core: core,
            };
        }

        fn bufferBytes(*_, data: []const u8, off: usize): usize {
            const avail = BLOCK_SIZE - _.buf_off;
            const rem = data.len - off;
            const n = if (avail < rem) { avail } else { rem };
            for (i of 0..n) {
                const iu: usize = @intCast(i);
                _.buf[_.buf_off + iu] = data[off + iu];
            }
            _.buf_off += n;
            return n;
        }

        fn flushBuffer(*_, out: []u8, off: usize): usize {
            _.core.transformBlock(_.buf[0..BLOCK_SIZE], out[off .. off + BLOCK_SIZE]);
            _.buf_off = 0;
            return BLOCK_SIZE;
        }

        pub fn update(*_, alloc: std.mem.Allocator, data: []const u8): ![]u8 {
            if (data.len == 0) {
                return unsafe { alloc.alloc(u8, 0) };
            }
            if (_.cipher_type == CipherType.decrypt) {
                return _.updateDecrypt(alloc, data);
            }
            return _.updateEncrypt(alloc, data);
        }

        fn updateEncrypt(*_, alloc: std.mem.Allocator, data: []const u8): ![]u8 {
            let input_off: usize = 0;
            let output_off: usize = 0;
            const count = (_.buf_off + data.len) / BLOCK_SIZE;
            let out = try unsafe { alloc.alloc(u8, count * BLOCK_SIZE) };

            if (_.buf_off != 0) {
                input_off += _.bufferBytes(data, input_off);
                if (_.buf_off == BLOCK_SIZE) {
                    output_off += _.flushBuffer(out, output_off);
                }
            }

            const max_off = data.len - ((data.len - input_off) % BLOCK_SIZE);
            while (input_off < max_off) : (input_off += BLOCK_SIZE) {
                _.core.transformBlock(data[input_off .. input_off + BLOCK_SIZE], out[output_off .. output_off + BLOCK_SIZE]);
                output_off += BLOCK_SIZE;
            }

            while (input_off < data.len) : (input_off += 1) {
                _.buf[_.buf_off] = data[input_off];
                _.buf_off += 1;
            }
            return out;
        }

        fn updateDecrypt(*_, alloc: std.mem.Allocator, data: []const u8): ![]u8 {
            let input_off: usize = 0;
            let output_off: usize = 0;
            const total = _.buf_off + data.len;
            const blocks = (total + BLOCK_SIZE - 1) / BLOCK_SIZE;
            const count: usize = if (blocks > 0) { blocks - 1 } else { 0 };
            let out = try unsafe { alloc.alloc(u8, count * BLOCK_SIZE) };

            let rem = count;
            while (rem > 0) : (rem -= 1) {
                input_off += _.bufferBytes(data, input_off);
                output_off += _.flushBuffer(out, output_off);
            }
            * = _.bufferBytes(data, input_off);
            return out;
        }

        fn padBlock(*_): bool {
            if (!_.padding) {
                return false;
            }
            const pad_val: u8 = @intCast(BLOCK_SIZE - _.buf_off);
            let i = _.buf_off;
            while (i < BLOCK_SIZE) : (i += 1) {
                _.buf[i] = pad_val;
            }
            return true;
        }

        fn finalEncrypt(*_, alloc: std.mem.Allocator): ![]u8 {
            if (!_.padBlock()) {
                return unsafe { alloc.alloc(u8, 0) };
            }
            let out = try unsafe { alloc.alloc(u8, BLOCK_SIZE) };
            _.core.transformBlock(_.buf[0..BLOCK_SIZE], out[0..BLOCK_SIZE]);
            _.buf_off = 0;
            return out;
        }

        fn finalDecrypt(*_, alloc: std.mem.Allocator): ![]u8 {
            if (_.buf_off != BLOCK_SIZE) {
                return CipherError.NotEnoughDataToDecrypt;
            }
            let block: [BLOCK_SIZE]u8 = std.mem.zeroes([BLOCK_SIZE]u8);
            * = _.flushBuffer(block[0..BLOCK_SIZE], 0);
            if (!_.padding) {
                return unsafe { alloc.dupe(u8, block[0..BLOCK_SIZE]) };
            }
            const pad: usize = block[BLOCK_SIZE - 1];
            if (pad == 0 || pad > BLOCK_SIZE) {
                return CipherError.InvalidPadding;
            }
            const start = BLOCK_SIZE - pad;
            for (i of start..BLOCK_SIZE) {
                if (block[i] != @as(u8, @intCast(pad))) {
                    return CipherError.InvalidPadding;
                }
            }
            return unsafe { alloc.dupe(u8, block[0..start]) };
        }

        pub fn final(*_, alloc: std.mem.Allocator, extra: ([]const u8)?): ![]u8 {
            if (extra != null && extra.?.len > 0) {
                const first = try _.update(alloc, extra.?);
                defer { unsafe { alloc.free(first); } }
                const last = if (_.cipher_type == CipherType.encrypt) {
                    try _.finalEncrypt(alloc)
                } else {
                    try _.finalDecrypt(alloc)
                };
                defer { unsafe { alloc.free(last); } }
                let combined = try unsafe { alloc.alloc(u8, first.len + last.len) };
                @memcpy(combined[0..first.len], first);
                @memcpy(combined[first.len..], last);
                return combined;
            }
            if (_.cipher_type == CipherType.encrypt) {
                return _.finalEncrypt(alloc);
            }
            return _.finalDecrypt(alloc);
        }
    };
}
