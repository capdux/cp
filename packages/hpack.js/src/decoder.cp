// RFC 7541 HPACK Bit, Integer, and String Decoder (ported from hpack.js/lib/hpack/decoder.js)
const std = @import("std");
import { HpackError } from "./utils.cp";
import { decodeHuffman } from "./huffman.cp";

pub struct Decoder {
    pub allocator: std.mem.Allocator,
    pub buffer: std.ArrayList(u8) = .empty,
    pub offset: usize = 0,
    pub bit_offset: usize = 0,

    pub static fn init(allocator: std.mem.Allocator): Decoder {
        return Decoder{
            allocator: allocator,
            buffer: .empty,
            offset: 0,
            bit_offset: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    /// Returns true if all buffered bytes have been consumed.
    pub fn isEmpty(): bool {
        return _.offset >= _.buffer.items.len;
    }

    /// Returns remaining unread byte count.
    pub fn remaining(): usize {
        if (_.offset >= _.buffer.items.len) return 0;
        return _.buffer.items.len - _.offset;
    }

    /// Append incoming bytes to the decoder input buffer.
    pub fn push(*_, chunk: []const u8): HpackError!void {
        _.buffer.appendSlice(_.allocator, chunk) catch return HpackError.OutOfMemory;
    }

    /// Compact consumed prefix to reclaim memory when buffer is drained.
    pub fn compact(*_) {
        if (_.offset == 0) return;
        if (_.offset >= _.buffer.items.len) {
            _.buffer.clearRetainingCapacity();
            _.offset = 0;
            return;
        }
        const rem = _.buffer.items.len - _.offset;
        std.mem.copyForwards(u8, _.buffer.items[0..rem], _.buffer.items[_.offset..]);
        _.buffer.items.len = rem;
        _.offset = 0;
    }

    fn has(n: usize): bool {
        return _.remaining() >= n;
    }

    fn readU8(*_): HpackError!u8 {
        if (!_.has(1)) return HpackError.BufferTooSmallForInt;
        const b = _.buffer.items[_.offset];
        _.offset += 1;
        return b;
    }

    fn peekU8(): HpackError!u8 {
        if (!_.has(1)) return HpackError.BufferTooSmallForInt;
        return _.buffer.items[_.offset];
    }

    /// Decode a single bit (MSB first).
    pub fn decodeBit(*_): HpackError!u8 {
        if (!_.has(1)) return HpackError.BufferTooSmallForInt;
        const bit_pos = _.bit_offset;
        _.bit_offset += 1;
        let octet: u8 = 0;
        if (_.bit_offset == 8) {
            octet = try _.readU8();
            _.bit_offset = 0;
        } else {
            octet = try _.peekU8();
        }
        const shift: u3 = (7 - bit_pos) as u3;
        return (octet >> shift) & 1;
    }

    /// Skip `n` bits (mirrors hpack.js skipBits).
    pub fn skipBits(*_, n: usize): HpackError!void {
        const total = _.bit_offset + n;
        const skip_bytes = total >> 3;
        if (!_.has(skip_bytes)) return HpackError.BufferTooSmallForInt;
        _.offset += skip_bytes;
        _.bit_offset = total & 0x7;
    }

    /// Decode an RFC 7541 §5.1 N-bit prefix integer (where N = 8 - bit_offset).
    pub fn decodeInt(*_): HpackError!usize {
        if (!_.has(1)) return HpackError.BufferTooSmallForInt;

        const prefix = 8 - _.bit_offset;
        _.bit_offset = 0;

        const pshift: u5 = prefix as u5;
        const max: usize = (@as(usize, 1) << pshift) - 1;
        const first = try _.readU8();
        const octet: usize = (first as usize) & max;

        if (octet != max) return octet;

        let res: usize = max;
        let shift: usize = 0;
        let cont_bytes: usize = 0;
        while (true) {
            if (!_.has(1)) return HpackError.IncompleteInteger;
            const b = try _.readU8();
            cont_bytes += 1;
            if (cont_bytes > 4) return HpackError.IntegerOverflow;
            const val: usize = (b & 0x7f) as usize;
            const sh: u6 = shift as u6;
            res += val << sh;
            shift += 7;
            if ((b & 0x80) == 0) break;
        }
        return res;
    }

    /// Decode an RFC 7541 §5.2 string literal (raw or Huffman-encoded).
    pub fn decodeStr(*_, allocator: std.mem.Allocator): HpackError![]u8 {
        const is_huffman = (try _.decodeBit()) != 0;
        const len = try _.decodeInt();
        if (!_.has(len)) return HpackError.NotEnoughOctetsForString;

        const raw = _.buffer.items[_.offset .. _.offset + len];
        _.offset += len;

        if (!is_huffman) {
            return unsafe { allocator.dupe(u8, raw) } catch return HpackError.OutOfMemory;
        }
        return decodeHuffman(allocator, raw);
    }
}
