// Core bit-level types, readers, writers, and transition tracker for `fax`.
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Pixel color in a bi-level fax image.
pub enum Color {
    Black,
    White,

    /// Logical negation (`!color`), switching between Black and White.
    pub fn invert(): Color {
        return switch (_) {
            .Black => Color.White,
            .White => Color.Black,
        };
    }
}

/// A variable-width bit pattern (up to 16 bits, stored in the lowest `len` bits).
pub struct Bits {
    pub data: u16,
    pub len: u8,

    pub static fn new(data: u16, len: u8): Bits {
        return Bits { data: data, len: len };
    }

    pub fn eql(other: Bits): bool {
        return _.data == other.data and _.len == other.len;
    }

    pub fn masked(): u16 {
        if (_.len >= 16) {
            return _.data;
        }
        const mask: u16 = (@as(u16, 1) << @intCast(_.len)) - 1;
        return _.data & mask;
    }
}

/// CCITT Group 4 2D coding modes.
pub union(enum) Mode {
    Pass: void,
    Horizontal: void,
    Vertical: i8,
    Extension: void,
    EOF: void,

    pub fn eql(other: Mode): bool {
        return switch (_) {
            .Pass => switch (other) { .Pass => true, else => false },
            .Horizontal => switch (other) { .Horizontal => true, else => false },
            .Vertical => |a| switch (other) { .Vertical => |b| a == b, else => false },
            .Extension => switch (other) { .Extension => true, else => false },
            .EOF => switch (other) { .EOF => true, else => false },
        };
    }
}

pub const EDFB_HALF: Bits = Bits { data: 1, len: 12 };
pub const EOL: Bits = Bits { data: 1, len: 12 };

/// Bitwise writer backed by a growable byte buffer, mirroring `fax::VecWriter`.
pub struct VecWriter {
    pub alloc: std.mem.Allocator,
    pub data: std.ArrayList(u8),
    pub partial: u32,
    pub bit_len: u8,

    /// Creates a new empty `VecWriter`.
    pub static fn new(alloc: std.mem.Allocator): VecWriter {
        return VecWriter {
            alloc: alloc,
            data: std.ArrayList(u8).empty,
            partial: 0,
            bit_len: 0,
        };
    }

    /// Creates a `VecWriter` pre-allocated for `n` bits.
    pub static fn withCapacity(alloc: std.mem.Allocator, n_bits: usize): !VecWriter {
        let data = OwnedBytes.init(alloc);
        try data.reserve((n_bits + 7) / 8);
        return VecWriter {
            alloc: alloc,
            data: data,
            partial: 0,
            bit_len: 0,
        };
    }

    /// Releases buffer memory.
    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
    }

    /// Writes `bits.len` bits from `bits.data` MSB-first.
    pub fn write(*_, bits: Bits): !void {
        const shift: u5 = @intCast(32 - @as(u32, _.bit_len) - @as(u32, bits.len));
        _.partial |= @as(u32, bits.data) << shift;
        _.bit_len += bits.len;
        while (_.bit_len >= 8) {
            const b: u8 = @intCast((_.partial >> 24) & 0xFF);
            try _.data.append(_.alloc, b);
            _.partial = _.partial << 8;
            _.bit_len -= 8;
        }
    }

    /// Pads the output with `0` bits until it is at a byte boundary.
    pub fn pad(*_): !void {
        if (_.bit_len > 0) {
            const b: u8 = @intCast((_.partial >> 24) & 0xFF);
            try _.data.append(_.alloc, b);
            _.partial = 0;
            _.bit_len = 0;
        }
    }

    /// Pads and returns an owned slice of the accumulated bytes.
    pub fn finish(*_): ![]u8 {
        try _.pad();
        return _.data.toOwnedSlice(_.alloc);
    }

    /// Returns a slice view of currently flushed bytes.
    pub fn bytes(): []const u8 {
        return _.data.items;
    }
}

/// Bitwise reader over a byte slice, mirroring `fax::ByteReader`.
pub struct ByteReader {
    pub input: []const u8,
    pub pos: usize,
    pub partial: u32,
    pub valid: u8,

    /// Constructs a new `ByteReader` over `input` and pre-fills the bit buffer.
    pub static fn new(input: []const u8): ByteReader {
        let r = ByteReader {
            input: input,
            pos: 0,
            partial: 0,
            valid: 0,
        };
        r.fill();
        return r;
    }

    fn fill(*_) {
        while (_.valid < 16 and _.pos < _.input.len) {
            const byte = _.input[_.pos];
            _.pos += 1;
            _.partial = (_.partial << 8) | @as(u32, byte);
            _.valid += 8;
        }
    }

    /// Look at the next (up to 16) bits in the lower bits of a `u16`.
    pub fn peek(bits: u8): u16? {
        if (bits > 16) {
            return null;
        }
        if (_.valid >= bits) {
            const shift: u5 = @intCast(_.valid - bits);
            const mask: u16 = if (bits >= 16)
                0xFFFF
            else
                (@as(u16, 1) << @intCast(bits)) - 1;
            const out: u16 = @intCast((_.partial >> shift) & @as(u32, mask));
            return out;
        }
        return null;
    }

    /// Consume `bits` from the input (saturating at 0 if fewer remain).
    pub fn consume(*_, bits: u8) {
        let rem = bits;
        while (rem > 0) {
            if (rem >= _.valid) {
                rem -= _.valid;
                _.valid = 0;
                _.fill();
                if (_.valid == 0) break;
            } else {
                _.valid -= rem;
                rem = 0;
                _.fill();
            }
        }
    }

    /// Assert that the next `bits.len` bits match `bits.data`.
    pub fn expect(*_, bits: Bits): bool {
        if (val := _.peek(bits.len)) {
            return val == bits.data;
        }
        return false;
    }

    /// Number of bits remaining before the next byte boundary.
    pub fn bitsToByteBoundary(): u8 {
        return _.valid & 7;
    }
}

/// Convenience constructor mirroring `fax::slice_reader`.
pub fn sliceReader(slice: []const u8): ByteReader {
    return ByteReader.new(slice);
}

/// Iterator over individual bits (MSB-first) of a byte slice, mirroring `fax::slice_bits`.
pub struct SliceBits {
    pub slice: []const u8,
    pub byte_idx: usize,
    pub bit_idx: u8,

    pub static fn new(slice: []const u8): SliceBits {
        return SliceBits {
            slice: slice,
            byte_idx: 0,
            bit_idx: 0,
        };
    }

    pub fn next(*_): bool? {
        if (_.byte_idx >= _.slice.len) {
            return null;
        }
        const b = _.slice[_.byte_idx];
        const shift: u3 = @intCast(7 - _.bit_idx);
        const bit = ((b >> shift) & 1) != 0;
        _.bit_idx += 1;
        if (_.bit_idx == 8) {
            _.bit_idx = 0;
            _.byte_idx += 1;
        }
        return bit;
    }
}

/// Convenience constructor mirroring `fax::slice_bits`.
pub fn sliceBits(slice: []const u8): SliceBits {
    return SliceBits.new(slice);
}

/// Reference-line color transition cursor used by Group 4 encoder and decoder.
pub struct Transitions {
    pub edges: []const u32,
    pub pos: usize,

    pub static fn new(edges: []const u32): Transitions {
        return Transitions {
            edges: edges,
            pos: 0,
        };
    }

    pub fn seekBack(*_, start: u32) {
        const max_pos: usize = if (_.edges.len > 0) _.edges.len - 1 else 0;
        if (_.pos > max_pos) {
            _.pos = max_pos;
        }
        while (_.pos > 0) {
            if (start < _.edges[_.pos - 1]) {
                _.pos -= 1;
            } else {
                break;
            }
        }
    }

    pub fn nextColor(*_, start: u32, color: Color, start_of_row: bool): u32? {
        if (start_of_row) {
            if (color == Color.Black) {
                _.pos = 1;
                if (_.edges.len > 0) {
                    return _.edges[0];
                }
                return null;
            } else {
                _.pos = 2;
                if (_.edges.len > 1) {
                    return _.edges[1];
                }
                return null;
            }
        }
        while (_.pos < _.edges.len) {
            if (_.edges[_.pos] <= start) {
                _.pos += 1;
                continue;
            }
            if ((_.pos % 2 == 0) != (color == Color.Black)) {
                _.pos += 1;
            }
            break;
        }
        if (_.pos < _.edges.len) {
            const val = _.edges[_.pos];
            _.pos += 1;
            return val;
        }
        return null;
    }

    pub fn next(*_): u32? {
        if (_.pos < _.edges.len) {
            const val = _.edges[_.pos];
            _.pos += 1;
            return val;
        }
        return null;
    }

    pub fn peek(): u32? {
        if (_.pos < _.edges.len) {
            return _.edges[_.pos];
        }
        return null;
    }

    pub fn skip(*_, n: usize) {
        _.pos += n;
    }
}
