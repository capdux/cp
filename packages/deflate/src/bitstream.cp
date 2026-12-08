// Bit reversal and LSB-first RFC 1951 bitstream writer.
// Ported 1:1 from crates.io/deflate@1.0.0 src/bit_reverse.rs and src/bitstream.rs.

const std = @import("std");

/// Reverse the lowest `length` bits of `n` (used to convert canonical MSB-first Huffman codes to DEFLATE LSB-first).
pub fn reverseBits(n_in: u16, length: u8): u16 {
    if (length == 0) return 0;
    let n = n_in;
    let rev: u16 = 0;
    let i: u8 = 0;
    while (i < length) {
        rev = (rev << 1) | (n & 1);
        n >>= 1;
        i += 1;
    }
    return rev;
}

/// Fast 8-bit bit-reversal lookup table.
const BIT_REV_TABLE: [256]u8 = [
    0x00, 0x80, 0x40, 0xc0, 0x20, 0xa0, 0x60, 0xe0, 0x10, 0x90, 0x50, 0xd0, 0x30, 0xb0, 0x70, 0xf0,
    0x08, 0x88, 0x48, 0xc8, 0x28, 0xa8, 0x68, 0xe8, 0x18, 0x98, 0x58, 0xd8, 0x38, 0xb8, 0x78, 0xf8,
    0x04, 0x84, 0x44, 0xc4, 0x24, 0xa4, 0x64, 0xe4, 0x14, 0x94, 0x54, 0xd4, 0x34, 0xb4, 0x74, 0xf4,
    0x0c, 0x8c, 0x4c, 0xcc, 0x2c, 0xac, 0x6c, 0xec, 0x1c, 0x9c, 0x5c, 0xdc, 0x3c, 0xbc, 0x7c, 0xfc,
    0x02, 0x82, 0x42, 0xc2, 0x22, 0xa2, 0x62, 0xe2, 0x12, 0x92, 0x52, 0xd2, 0x32, 0xb2, 0x72, 0xf2,
    0x0a, 0x8a, 0x4a, 0xca, 0x2a, 0xaa, 0x6a, 0xea, 0x1a, 0x9a, 0x5a, 0xda, 0x3a, 0xba, 0x7a, 0xfa,
    0x06, 0x86, 0x46, 0xc6, 0x26, 0xa6, 0x66, 0xe6, 0x16, 0x96, 0x56, 0xd6, 0x36, 0xb6, 0x76, 0xf6,
    0x0e, 0x8e, 0x4e, 0xce, 0x2e, 0xae, 0x6e, 0xee, 0x1e, 0x9e, 0x5e, 0xde, 0x3e, 0xbe, 0x7e, 0xfe,
    0x01, 0x81, 0x41, 0xc1, 0x21, 0xa1, 0x61, 0xe1, 0x11, 0x91, 0x51, 0xd1, 0x31, 0xb1, 0x71, 0xf1,
    0x09, 0x89, 0x49, 0xc9, 0x29, 0xa9, 0x69, 0xe9, 0x19, 0x99, 0x59, 0xd9, 0x39, 0xb9, 0x79, 0xf9,
    0x05, 0x85, 0x45, 0xc5, 0x25, 0xa5, 0x65, 0xe5, 0x15, 0x95, 0x55, 0xd5, 0x35, 0xb5, 0x75, 0xf5,
    0x0d, 0x8d, 0x4d, 0xcd, 0x2d, 0xad, 0x6d, 0xed, 0x1d, 0x9d, 0x5d, 0xdd, 0x3d, 0xbd, 0x7d, 0xfd,
    0x03, 0x83, 0x43, 0xc3, 0x23, 0xa3, 0x63, 0xe3, 0x13, 0x93, 0x53, 0xd3, 0x33, 0xb3, 0x73, 0xf3,
    0x0b, 0x8b, 0x4b, 0xcb, 0x2b, 0xab, 0x6b, 0xeb, 0x1b, 0x9b, 0x5b, 0xdb, 0x3b, 0xbb, 0x7b, 0xfb,
    0x07, 0x87, 0x47, 0xc7, 0x27, 0xa7, 0x67, 0xe7, 0x17, 0x97, 0x57, 0xd7, 0x37, 0xb7, 0x77, 0xf7,
    0x0f, 0x8f, 0x4f, 0xcf, 0x2f, 0xaf, 0x6f, 0xef, 0x1f, 0x9f, 0x5f, 0xdf, 0x3f, 0xbf, 0x7f, 0xff,
];

/// Table-accelerated 16-bit bit reversal for `length` in `1..=16`.
pub fn reverseBitsFast(n: u16, length: u8): u16 {
    if (length == 0) return 0;
    const lo: u8 = @truncate(n & 0xff);
    const hi: u8 = @truncate(n >> 8);
    const rev16: u16 = (@as(u16, BIT_REV_TABLE[lo]) << 8) | @as(u16, BIT_REV_TABLE[hi]);
    const shift: u4 = @intCast(16 - length);
    return rev16 >> shift;
}

/// LSB-first bit writer accumulating bits into a 64-bit staging register before flushing to a byte buffer.
/// Ported from `deflate::bitstream::LsbWriter`.
pub struct LsbWriter {
    pub allocator: std.mem.Allocator,
    pub buffer: std.ArrayListUnmanaged(u8),
    pub pending_bits: u64,
    pub num_bits: u8,

    pub static fn init(allocator: std.mem.Allocator): LsbWriter {
        return LsbWriter {
            allocator: allocator,
            buffer: std.ArrayListUnmanaged(u8).empty,
            pending_bits: 0,
            num_bits: 0,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): !LsbWriter {
        let w = LsbWriter.init(allocator);
        try w.buffer.ensureTotalCapacity(allocator, cap);
        return w;
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
        _.pending_bits = 0;
        _.num_bits = 0;
    }

    pub fn pendingBitCount(): u8 {
        return _.num_bits;
    }

    pub fn byteLen(): usize {
        return _.buffer.items.len;
    }

    pub fn totalBitLen(): usize {
        return _.buffer.items.len * 8 + @as(usize, _.num_bits);
    }

    pub fn bytes(): []const u8 {
        return _.buffer.items;
    }

    /// Write the lowest `length` bits (0..=16) of `bits` in LSB-first order.
    pub fn writeBits(*_, bits: u16, length: u8): !void {
        if (length == 0) return;
        const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(length))) - 1;
        _.pending_bits |= (@as(u64, bits) & mask) << @as(u6, @intCast(_.num_bits));
        _.num_bits += length;
        while (_.num_bits >= 8) {
            try _.buffer.append(_.allocator, @truncate(_.pending_bits & 0xff));
            _.pending_bits >>= 8;
            _.num_bits -= 8;
        }
    }

    /// Write up to 32 bits in LSB-first order.
    pub fn writeBitsU32(*_, bits: u32, length: u8): !void {
        if (length == 0) return;
        if (length <= 16) {
            try _.writeBits(@truncate(bits), length);
            return;
        }
        try _.writeBits(@truncate(bits & 0xffff), 16);
        try _.writeBits(@truncate(bits >> 16), length - 16);
    }

    /// Flush any remaining partial byte (padding upper bits with 0) so the stream is byte-aligned.
    pub fn flushRaw(*_): !void {
        if (_.num_bits > 0) {
            try _.buffer.append(_.allocator, @truncate(_.pending_bits & 0xff));
            _.pending_bits = 0;
            _.num_bits = 0;
        }
    }

    /// Write a raw byte slice directly after byte-aligning (used for Stored blocks and headers/trailers).
    pub fn writeRawSlice(*_, data: []const u8): !void {
        try _.flushRaw();
        try _.buffer.appendSlice(_.allocator, data);
    }

    /// Write a single raw byte after byte-aligning.
    pub fn writeRawByte(*_, b: u8): !void {
        try _.flushRaw();
        try _.buffer.append(_.allocator, b);
    }

    /// Write a 16-bit little-endian integer after byte-aligning.
    pub fn writeU16Le(*_, val: u16): !void {
        try _.flushRaw();
        const bytes_le: [2]u8 = [
            @truncate(val & 0xff),
            @truncate((val >> 8) & 0xff),
        ];
        try _.buffer.appendSlice(_.allocator, bytes_le[0..]);
    }

    /// Write a 32-bit little-endian integer after byte-aligning (Gzip CRC32 / ISIZE).
    pub fn writeU32Le(*_, val: u32): !void {
        try _.flushRaw();
        const bytes_le: [4]u8 = [
            @truncate(val & 0xff),
            @truncate((val >> 8) & 0xff),
            @truncate((val >> 16) & 0xff),
            @truncate((val >> 24) & 0xff),
        ];
        try _.buffer.appendSlice(_.allocator, bytes_le[0..]);
    }

    /// Write a 32-bit big-endian integer after byte-aligning (Zlib Adler-32 trailer).
    pub fn writeU32Be(*_, val: u32): !void {
        try _.flushRaw();
        const bytes_be: [4]u8 = [
            @truncate((val >> 24) & 0xff),
            @truncate((val >> 16) & 0xff),
            @truncate((val >> 8) & 0xff),
            @truncate(val & 0xff),
        ];
        try _.buffer.appendSlice(_.allocator, bytes_be[0..]);
    }

    /// Transfer ownership of the accumulated byte slice to the caller and reset the writer.
    pub fn toOwnedSlice(*_): ![]u8 {
        try _.flushRaw();
        return try _.buffer.toOwnedSlice(_.allocator);
    }
}
