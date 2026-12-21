// BlockHash framing, metadata, and Merkle-Damgard padding helpers.

const std = @import("std");
import { Endian } from "./utils.cp";

pub const BlockHashMeta = struct {
    pub block_size_bits: usize,
    pub out_size_bits: usize,
    pub hmac_strength: usize,
    pub pad_length_bits: usize,
    pub endian: Endian = Endian.big,

    pub fn blockBytes(): usize {
        return _.block_size_bits / 8;
    }

    pub fn blockWords32(): usize {
        return _.block_size_bits / 32;
    }

    pub fn digestBytes(): usize {
        return _.out_size_bits / 8;
    }

    pub fn padBytes(): usize {
        return _.pad_length_bits / 8;
    }
};

/// Compute Merkle-Damgard padding bytes for a message of `total_bytes` length.
pub fn buildPadding(alloc: std.mem.Allocator, meta: BlockHashMeta, total_bytes: u64): ![]u8 {
    const block_bytes = meta.blockBytes();
    const pad_len = meta.padBytes();
    const rem: usize = @intCast((total_bytes + @as(u64, pad_len)) % @as(u64, block_bytes));
    const k = block_bytes - rem;
    let res = try unsafe { alloc.alloc(u8, k + pad_len) };
    res[0] = 0x80;
    for (i of 1..k) {
        res[i] = 0;
    }

    const bit_len: u64 = total_bytes *% 8;
    let pos: usize = k;
    if (meta.endian == Endian.big) {
        let extra: usize = 8;
        while (extra < pad_len) : (extra += 1) {
            res[pos] = 0;
            pos += 1;
        }
        res[pos] = @intCast((bit_len >> 56) & 0xff);
        res[pos + 1] = @intCast((bit_len >> 48) & 0xff);
        res[pos + 2] = @intCast((bit_len >> 40) & 0xff);
        res[pos + 3] = @intCast((bit_len >> 32) & 0xff);
        res[pos + 4] = @intCast((bit_len >> 24) & 0xff);
        res[pos + 5] = @intCast((bit_len >> 16) & 0xff);
        res[pos + 6] = @intCast((bit_len >> 8) & 0xff);
        res[pos + 7] = @intCast(bit_len & 0xff);
    } else {
        res[pos] = @intCast(bit_len & 0xff);
        res[pos + 1] = @intCast((bit_len >> 8) & 0xff);
        res[pos + 2] = @intCast((bit_len >> 16) & 0xff);
        res[pos + 3] = @intCast((bit_len >> 24) & 0xff);
        res[pos + 4] = @intCast((bit_len >> 32) & 0xff);
        res[pos + 5] = @intCast((bit_len >> 40) & 0xff);
        res[pos + 6] = @intCast((bit_len >> 48) & 0xff);
        res[pos + 7] = @intCast((bit_len >> 56) & 0xff);
        pos += 8;
        let extra: usize = 8;
        while (extra < pad_len) : (extra += 1) {
            res[pos] = 0;
            pos += 1;
        }
    }
    return res;
}

/// Stateful pending-block accumulator matching `BlockHash` framing semantics.
pub const BlockHashAccumulator = struct {
    pub meta: BlockHashMeta,
    pub pending: [128]u8 = std.mem.zeroes([128]u8),
    pub pending_len: usize = 0,
    pub total_bytes: u64 = 0,

    pub static fn init(meta: BlockHashMeta): BlockHashAccumulator {
        return BlockHashAccumulator {
            meta: meta,
            pending: std.mem.zeroes([128]u8),
            pending_len: 0,
            total_bytes: 0,
        };
    }

    pub fn blockSize(): usize {
        return _.meta.block_size_bits;
    }

    pub fn outSize(): usize {
        return _.meta.out_size_bits;
    }

    pub fn hmacStrength(): usize {
        return _.meta.hmac_strength;
    }

    pub fn padLength(): usize {
        return _.meta.padBytes();
    }

    pub fn recordBytes(*_, data: []const u8) {
        const blk = _.meta.blockBytes();
        _.total_bytes += @as(u64, data.len);
        const total_pending = _.pending_len + data.len;
        const rem = total_pending % blk;
        if (rem == 0) {
            _.pending_len = 0;
        } else if (data.len >= rem) {
            @memcpy(_.pending[0..rem], data[data.len - rem .. data.len]);
            _.pending_len = rem;
        } else {
            @memcpy(_.pending[_.pending_len .. _.pending_len + data.len], data);
            _.pending_len = rem;
        }
    }

    pub fn pad(alloc: std.mem.Allocator): ![]u8 {
        return buildPadding(alloc, _.meta, _.total_bytes);
    }

    pub fn reset(*_) {
        _.pending_len = 0;
        _.total_bytes = 0;
    }
};
