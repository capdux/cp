// Forward and reverse LSB bitstreams, bit writer, and slice byte reader.
// Mirrors crates.io/ruzstd/src/bit_io/{bit_reader.rs,bit_reader_reverse.rs,bit_writer.rs} and io_nostd.rs.

const std = @import("std");

/// Forward LSB-first bit reader over a byte slice (used for FSE NCount headers).
pub struct BitReader {
    source: []const u8,
    byte_idx: usize,
    bit_container: u64,
    bits_in_container: u8,

    pub static fn init(source: []const u8): BitReader {
        return BitReader {
            source: source,
            byte_idx: 0,
            bit_container: 0,
            bits_in_container: 0,
        };
    }

    /// Total number of unread bits remaining in the source.
    pub fn bitsRemaining(): usize {
        const rem_bytes = if (_.source.len > _.byte_idx) _.source.len - _.byte_idx else 0;
        return rem_bytes * 8 + @as(usize, _.bits_in_container);
    }

    /// Refill the 64-bit container with as many bytes as will fit (up to 56..64 bits).
    pub fn refill(*_) {
        while (_.bits_in_container <= 56 and _.byte_idx < _.source.len) {
            const b: u64 = @as(u64, _.source[_.byte_idx]);
            _.bit_container |= (b << @as(u6, @intCast(_.bits_in_container)));
            _.bits_in_container += 8;
            _.byte_idx += 1;
        }
    }

    /// Peek up to 56 bits without consuming them.
    pub fn peekBits(*_, num_bits: u8): !u64 {
        if (num_bits == 0) { return 0; }
        if (num_bits > 56) { return error.BitCountTooLarge; }
        if (_.bits_in_container < num_bits) {
            _.refill();
        }
        if (_.bits_in_container < num_bits) {
            return error.NotEnoughBits;
        }
        const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(num_bits))) - 1;
        return _.bit_container & mask;
    }

    /// Consume `num_bits` previously peeked bits.
    pub fn consume(*_, num_bits: u8) {
        if (num_bits == 0) { return; }
        if (num_bits >= _.bits_in_container) {
            _.bit_container = 0;
            _.bits_in_container = 0;
        } else {
            _.bit_container >>= @as(u6, @intCast(num_bits));
            _.bits_in_container -= num_bits;
        }
    }

    /// Read and consume `num_bits` (0..56) LSB-first.
    pub fn getBits(*_, num_bits: u8): !u64 {
        const val = try _.peekBits(num_bits);
        _.consume(num_bits);
        return val;
    }

    /// Read up to 32 bits as u32.
    pub fn getBitsU32(*_, num_bits: u8): !u32 {
        return @intCast(try _.getBits(num_bits));
    }

    /// Number of whole bytes consumed (rounded up to next byte boundary).
    pub fn bytesConsumed(): usize {
        const unused_full_bytes: usize = @as(usize, _.bits_in_container) / 8;
        if (_.byte_idx >= unused_full_bytes) {
            return _.byte_idx - unused_full_bytes;
        }
        return 0;
    }
}

/// Reverse bitstream reader used by RFC 8878 for FSE sequence streams and Huff0 literal streams.
/// Reads bits from the highest bit below the sentinel 1-bit in the last byte, moving backward toward byte 0.
pub struct BitReaderReversed {
    source: []const u8,
    /// Current byte index (points one past the next byte to load from the right).
    idx: usize,
    bit_container: u64,
    bits_in_container: u8,

    /// Initialize a reverse bitstream reader, locating and skipping the mandatory sentinel 1-bit
    /// in the final byte of `source`.
    pub static fn init(source: []const u8): !BitReaderReversed {
        if (source.len == 0) {
            return error.InvalidPaddingByte;
        }
        const last_byte = source[source.len - 1];
        if (last_byte == 0) {
            return error.InvalidPaddingByte;
        }
        // Highest set bit in last_byte is the sentinel; bits below it are valid payload bits.
        const leading_zeros: u8 = @clz(last_byte);
        const valid_bits: u8 = 7 - leading_zeros;
        const mask: u8 = if (valid_bits == 0) 0 else (@as(u8, 1) << @as(u3, @intCast(valid_bits))) - 1;

        let r = BitReaderReversed {
            source: source,
            idx: source.len - 1,
            bit_container: @as(u64, last_byte & mask),
            bits_in_container: valid_bits,
        };
        r.refill();
        return r;
    }

    /// Total unread bits remaining in the reverse stream.
    pub fn bitsRemaining(): usize {
        return _.idx * 8 + @as(usize, _.bits_in_container);
    }

    /// Refill the container by shifting existing bits left and appending earlier bytes at the LSB.
    pub fn refill(*_) {
        while (_.bits_in_container <= 56 and _.idx > 0) {
            _.idx -= 1;
            _.bit_container = (_.bit_container << 8) | @as(u64, _.source[_.idx]);
            _.bits_in_container += 8;
        }
    }

    /// Read `num_bits` (0..56) from the MSB side of the reverse bitstream.
    pub fn getBits(*_, num_bits: u8): !u64 {
        if (num_bits == 0) { return 0; }
        if (num_bits > 56) { return error.BitCountTooLarge; }
        if (_.bits_in_container < num_bits) {
            _.refill();
        }
        if (_.bits_in_container < num_bits) {
            return error.NotEnoughBits;
        }
        const shift: u6 = @intCast(_.bits_in_container - num_bits);
        const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(num_bits))) - 1;
        const val = (_.bit_container >> shift) & mask;
        _.bits_in_container -= num_bits;
        if (_.bits_in_container == 0) {
            _.bit_container = 0;
        } else {
            const rem_mask: u64 = (@as(u64, 1) << @as(u6, @intCast(_.bits_in_container))) - 1;
            _.bit_container &= rem_mask;
        }
        return val;
    }

    /// Read `num_bits` (0..56), zero-padding with trailing 0s if fewer bits remain (used by Huff0 peek).
    pub fn peekBitsZeroPadded(*_, num_bits: u8): u64 {
        if (num_bits == 0) { return 0; }
        if (_.bits_in_container < num_bits) {
            _.refill();
        }
        if (_.bits_in_container >= num_bits) {
            const shift: u6 = @intCast(_.bits_in_container - num_bits);
            const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(num_bits))) - 1;
            return (_.bit_container >> shift) & mask;
        }
        const missing: u6 = @intCast(num_bits - _.bits_in_container);
        return _.bit_container << missing;
    }

    /// Consume `num_bits` after a `peekBitsZeroPadded` call.
    pub fn consumeBits(*_, num_bits: u8): !void {
        if (num_bits == 0) { return; }
        if (_.bits_in_container < num_bits) {
            _.refill();
        }
        if (_.bits_in_container < num_bits) {
            return error.NotEnoughBits;
        }
        _.bits_in_container -= num_bits;
        if (_.bits_in_container == 0) {
            _.bit_container = 0;
        } else {
            const rem_mask: u64 = (@as(u64, 1) << @as(u6, @intCast(_.bits_in_container))) - 1;
            _.bit_container &= rem_mask;
        }
    }

    pub fn getBitsU32(*_, num_bits: u8): !u32 {
        return @intCast(try _.getBits(num_bits));
    }
}

/// LSB-first bit writer that appends packed bits to a growable byte buffer.
/// Used for FSE NCount headers, FSE sequence streams, and Huff0 compressed streams.
pub struct BitWriter {
    buf: std.ArrayListUnmanaged(u8),
    bit_container: u64,
    bits_in_container: u8,

    pub static fn init(): BitWriter {
        return BitWriter {
            buf: std.ArrayListUnmanaged(u8).empty,
            bit_container: 0,
            bits_in_container: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    /// Write the lowest `num_bits` (0..56) of `value` in LSB-first order.
    pub fn writeBits(*_, alloc: std.mem.Allocator, value: u64, num_bits: u8): !void {
        if (num_bits == 0) { return; }
        if (num_bits > 56) { return error.BitCountTooLarge; }
        const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(num_bits))) - 1;
        const masked = value & mask;
        if (@as(u16, _.bits_in_container) + @as(u16, num_bits) > 64) {
            try _.flushFullBytes(alloc);
        }
        _.bit_container |= (masked << @as(u6, @intCast(_.bits_in_container)));
        _.bits_in_container += num_bits;
        try _.flushFullBytes(alloc);
    }

    /// Flush all complete 8-bit bytes from the container into `buf`.
    pub fn flushFullBytes(*_, alloc: std.mem.Allocator): !void {
        while (_.bits_in_container >= 8) {
            try _.buf.append(alloc, @intCast(_.bit_container & 0xff));
            _.bit_container >>= 8;
            _.bits_in_container -= 8;
        }
    }

    /// Finish a reverse-read Zstd bitstream by appending the mandatory sentinel `1` bit
    /// and zero-padding to the next byte boundary.
    pub fn finishWithSentinel(*_, alloc: std.mem.Allocator): !void {
        try _.writeBits(alloc, 1, 1);
        if (_.bits_in_container > 0) {
            try _.buf.append(alloc, @intCast(_.bit_container & 0xff));
            _.bit_container = 0;
            _.bits_in_container = 0;
        }
    }

    /// Finish a forward-read bitstream by zero-padding any partial byte.
    pub fn finishAligned(*_, alloc: std.mem.Allocator): !void {
        try _.flushFullBytes(alloc);
        if (_.bits_in_container > 0) {
            try _.buf.append(alloc, @intCast(_.bit_container & 0xff));
            _.bit_container = 0;
            _.bits_in_container = 0;
        }
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(alloc);
    }
}

/// Simple cursor over a read-only byte slice (mirrors `io_nostd::Read` slice cursor).
pub struct ByteCursor {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): ByteCursor {
        return ByteCursor { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.data.len > _.pos) _.data.len - _.pos else 0;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readByte(*_): !u8 {
        if (_.pos >= _.data.len) { return error.UnexpectedEof; }
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readSlice(*_, n: usize): ![]const u8 {
        if (_.pos + n > _.data.len) { return error.UnexpectedEof; }
        const s = _.data[_.pos.._.pos + n];
        _.pos += n;
        return s;
    }

    pub fn readU16Le(*_): !u16 {
        const s = try _.readSlice(2);
        return @as(u16, s[0]) | (@as(u16, s[1]) << 8);
    }

    pub fn readU24Le(*_): !u32 {
        const s = try _.readSlice(3);
        return @as(u32, s[0]) | (@as(u32, s[1]) << 8) | (@as(u32, s[2]) << 16);
    }

    pub fn readU32Le(*_): !u32 {
        const s = try _.readSlice(4);
        return @as(u32, s[0]) |
            (@as(u32, s[1]) << 8) |
            (@as(u32, s[2]) << 16) |
            (@as(u32, s[3]) << 24);
    }

    pub fn readU64Le(*_): !u64 {
        const s = try _.readSlice(8);
        return @as(u64, s[0]) |
            (@as(u64, s[1]) << 8) |
            (@as(u64, s[2]) << 16) |
            (@as(u64, s[3]) << 24) |
            (@as(u64, s[4]) << 32) |
            (@as(u64, s[5]) << 40) |
            (@as(u64, s[6]) << 48) |
            (@as(u64, s[7]) << 56);
    }
}

/// Helper: highest set bit index (floor(log2(v))), returns 0 for v == 0.
pub fn highBit32(v: u32): u8 {
    if (v == 0) { return 0; }
    return @intCast(31 - @clz(v));
}

/// Helper: highest set bit index for u64.
pub fn highBit64(v: u64): u8 {
    if (v == 0) { return 0; }
    return @intCast(63 - @clz(v));
}
