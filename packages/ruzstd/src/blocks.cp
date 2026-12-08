// RFC 8878 block headers, literals/sequences section headers, and lookup tables.
// Mirrors crates.io/ruzstd/src/blocks/{block.rs,literals_section.rs,sequence_section.rs} and common/mod.rs.

const std = @import("std");

/// Zstandard standard frame magic number (RFC 8878 Section 3.1.1).
pub const ZSTD_MAGIC_NUMBER: u32 = 0xFD2F_B528;
/// Skippable frame magic range: 0x184D2A50 ..= 0x184D2A5F.
pub const SKIPPABLE_MAGIC_LOW: u32 = 0x184D_2A50;
pub const SKIPPABLE_MAGIC_HIGH: u32 = 0x184D_2A5F;
/// Zstandard dictionary magic number (RFC 8878 Section 5).
pub const DICT_MAGIC_NUMBER: u32 = 0xEC30_A437;
/// Maximum uncompressed size of any Zstandard block (128 KiB).
pub const MAX_BLOCK_SIZE: usize = 128 * 1024;
/// Maximum supported window size for safe decoding (128 MiB default cap).
pub const MAX_WINDOW_SIZE: u64 = 128 * 1024 * 1024;

// ============================================================================
// Block Header (3 bytes LE)
// ============================================================================

/// Zstandard block type (RFC 8878 Section 3.1.1.2).
pub enum BlockType: u8 {
    raw = 0,
    rle = 1,
    compressed = 2,
    reserved = 3,

    pub static fn fromU8(v: u8): !BlockType {
        return switch (v) {
            0 => BlockType.raw,
            1 => BlockType.rle,
            2 => BlockType.compressed,
            3 => return error.ReservedBlockType,
            else => return error.ReservedBlockType,
        };
    }
}

/// Decoded 3-byte block header.
pub struct BlockHeader {
    last_block: bool,
    block_type: BlockType,
    content_size: u32,

    pub static fn parse(bytes: []const u8): !BlockHeader {
        if (bytes.len < 3) {
            return error.NotEnoughBytes;
        }
        const raw: u32 = @as(u32, bytes[0]) | (@as(u32, bytes[1]) << 8) | (@as(u32, bytes[2]) << 16);
        const last = (raw & 1) != 0;
        const btype = try BlockType.fromU8(@intCast((raw >> 1) & 3));
        const size = raw >> 3;
        if (size > MAX_BLOCK_SIZE) {
            return error.BlockSizeExceedsMaximum;
        }
        return BlockHeader {
            last_block: last,
            block_type: btype,
            content_size: size,
        };
    }

    pub fn encode(): [3]u8 {
        const last_bit: u32 = if (_.last_block) 1 else 0;
        const raw: u32 = last_bit |
            (@as(u32, @intFromEnum(_.block_type)) << 1) |
            (_.content_size << 3);
        let out: [3]u8 = undefined;
        out[0] = @intCast(raw & 0xff);
        out[1] = @intCast((raw >> 8) & 0xff);
        out[2] = @intCast((raw >> 16) & 0xff);
        return out;
    }

    /// Number of bytes of payload that follow this header in the compressed stream.
    pub fn compressedPayloadSize(): usize {
        return switch (_.block_type) {
            BlockType.raw => @as(usize, _.content_size),
            BlockType.rle => 1,
            BlockType.compressed => @as(usize, _.content_size),
            BlockType.reserved => 0,
        };
    }
}

// ============================================================================
// Literals Section Header (RFC 8878 Section 3.1.1.3.1)
// ============================================================================

pub enum LiteralsBlockType: u8 {
    raw = 0,
    rle = 1,
    compressed = 2,
    treeless = 3,

    pub static fn fromU8(v: u8): LiteralsBlockType {
        return switch (v & 3) {
            0 => LiteralsBlockType.raw,
            1 => LiteralsBlockType.rle,
            2 => LiteralsBlockType.compressed,
            else => LiteralsBlockType.treeless,
        };
    }
}

/// Decoded header of a Compressed Block's Literals Section.
pub struct LiteralsSectionHeader {
    block_type: LiteralsBlockType,
    regenerated_size: u32,
    compressed_size: u32?,
    num_streams: u8,
    header_bytes: u8,

    pub static fn parse(src: []const u8): !LiteralsSectionHeader {
        if (src.len == 0) {
            return error.NotEnoughBytes;
        }
        const b0 = src[0];
        const ltype = LiteralsBlockType.fromU8(b0 & 3);
        const size_fmt = (b0 >> 2) & 3;

        if (ltype == LiteralsBlockType.raw or ltype == LiteralsBlockType.rle) {
            switch (size_fmt) {
                0, 2 => {
                    return LiteralsSectionHeader {
                        block_type: ltype,
                        regenerated_size: @as(u32, b0 >> 3),
                        compressed_size: null,
                        num_streams: 1,
                        header_bytes: 1,
                    };
                },
                1 => {
                    if (src.len < 2) { return error.NotEnoughBytes; }
                    const reg = (@as(u32, b0 >> 4)) | (@as(u32, src[1]) << 4);
                    return LiteralsSectionHeader {
                        block_type: ltype,
                        regenerated_size: reg,
                        compressed_size: null,
                        num_streams: 1,
                        header_bytes: 2,
                    };
                },
                3 => {
                    if (src.len < 3) { return error.NotEnoughBytes; }
                    const reg = (@as(u32, b0 >> 4)) | (@as(u32, src[1]) << 4) | (@as(u32, src[2]) << 12);
                    return LiteralsSectionHeader {
                        block_type: ltype,
                        regenerated_size: reg,
                        compressed_size: null,
                        num_streams: 1,
                        header_bytes: 3,
                    };
                },
                else => return error.InvalidHeader,
            }
        }

        // Compressed or Treeless literals
        switch (size_fmt) {
            0, 1 => {
                if (src.len < 3) { return error.NotEnoughBytes; }
                const v: u32 = @as(u32, b0) | (@as(u32, src[1]) << 8) | (@as(u32, src[2]) << 16);
                const reg = (v >> 4) & 0x3ff;
                const comp = (v >> 14) & 0x3ff;
                return LiteralsSectionHeader {
                    block_type: ltype,
                    regenerated_size: reg,
                    compressed_size: comp,
                    num_streams: if (size_fmt == 0) 1 else 4,
                    header_bytes: 3,
                };
            },
            2 => {
                if (src.len < 4) { return error.NotEnoughBytes; }
                const v: u32 = @as(u32, b0) | (@as(u32, src[1]) << 8) | (@as(u32, src[2]) << 16) | (@as(u32, src[3]) << 24);
                const reg = (v >> 4) & 0x3fff;
                const comp = (v >> 18) & 0x3fff;
                return LiteralsSectionHeader {
                    block_type: ltype,
                    regenerated_size: reg,
                    compressed_size: comp,
                    num_streams: 4,
                    header_bytes: 4,
                };
            },
            3 => {
                if (src.len < 5) { return error.NotEnoughBytes; }
                const v: u64 = @as(u64, b0) |
                    (@as(u64, src[1]) << 8) |
                    (@as(u64, src[2]) << 16) |
                    (@as(u64, src[3]) << 24) |
                    (@as(u64, src[4]) << 32);
                const reg: u32 = @intCast((v >> 4) & 0x3ffff);
                const comp: u32 = @intCast((v >> 22) & 0x3ffff);
                return LiteralsSectionHeader {
                    block_type: ltype,
                    regenerated_size: reg,
                    compressed_size: comp,
                    num_streams: 4,
                    header_bytes: 5,
                };
            },
            else => return error.InvalidHeader,
        }
    }

    /// Encode a Raw or RLE literals section header into `out`.
    pub static fn writeRawOrRleHeader(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ltype: LiteralsBlockType, size: u32): !void {
        const lt: u8 = @intFromEnum(ltype);
        if (size < 32) {
            try out.append(alloc, lt | (@as(u8, @intCast(size)) << 3));
        } else if (size < 4096) {
            const b0: u8 = lt | (1 << 2) | (@as(u8, @intCast(size & 0x0f)) << 4);
            const b1: u8 = @intCast((size >> 4) & 0xff);
            try out.append(alloc, b0);
            try out.append(alloc, b1);
        } else {
            const b0: u8 = lt | (3 << 2) | (@as(u8, @intCast(size & 0x0f)) << 4);
            const b1: u8 = @intCast((size >> 4) & 0xff);
            const b2: u8 = @intCast((size >> 12) & 0xff);
            try out.append(alloc, b0);
            try out.append(alloc, b1);
            try out.append(alloc, b2);
        }
    }

    /// Encode a Compressed or Treeless literals section header into `out`.
    pub static fn writeCompressedHeader(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        ltype: LiteralsBlockType,
        regen_size: u32,
        comp_size: u32,
        four_streams: bool,
    ): !void {
        const lt: u64 = @intFromEnum(ltype);
        if (regen_size < 1024 and comp_size < 1024) {
            const fmt: u64 = if (four_streams) 1 else 0;
            const v: u64 = lt | (fmt << 2) | (@as(u64, regen_size) << 4) | (@as(u64, comp_size) << 14);
            try out.append(alloc, @intCast(v & 0xff));
            try out.append(alloc, @intCast((v >> 8) & 0xff));
            try out.append(alloc, @intCast((v >> 16) & 0xff));
        } else if (regen_size < 16384 and comp_size < 16384) {
            const v: u64 = lt | (2 << 2) | (@as(u64, regen_size) << 4) | (@as(u64, comp_size) << 18);
            try out.append(alloc, @intCast(v & 0xff));
            try out.append(alloc, @intCast((v >> 8) & 0xff));
            try out.append(alloc, @intCast((v >> 16) & 0xff));
            try out.append(alloc, @intCast((v >> 24) & 0xff));
        } else {
            const v: u64 = lt | (3 << 2) | (@as(u64, regen_size) << 4) | (@as(u64, comp_size) << 22);
            try out.append(alloc, @intCast(v & 0xff));
            try out.append(alloc, @intCast((v >> 8) & 0xff));
            try out.append(alloc, @intCast((v >> 16) & 0xff));
            try out.append(alloc, @intCast((v >> 24) & 0xff));
            try out.append(alloc, @intCast((v >> 32) & 0xff));
        }
    }
}

// ============================================================================
// Sequences Section Header (RFC 8878 Section 3.1.1.3.2)
// ============================================================================

pub enum SymbolCompressionMode: u8 {
    predefined = 0,
    rle = 1,
    fse_compressed = 2,
    repeat = 3,

    pub static fn fromU8(v: u8): SymbolCompressionMode {
        return switch (v & 3) {
            0 => SymbolCompressionMode.predefined,
            1 => SymbolCompressionMode.rle,
            2 => SymbolCompressionMode.fse_compressed,
            else => SymbolCompressionMode.repeat,
        };
    }
}

pub struct SequencesHeader {
    num_sequences: u32,
    ll_mode: SymbolCompressionMode,
    of_mode: SymbolCompressionMode,
    ml_mode: SymbolCompressionMode,
    header_bytes: usize,

    pub static fn parse(src: []const u8): !SequencesHeader {
        if (src.len == 0) {
            return error.NotEnoughBytes;
        }
        const b0 = src[0];
        if (b0 == 0) {
            return SequencesHeader {
                num_sequences: 0,
                ll_mode: SymbolCompressionMode.predefined,
                of_mode: SymbolCompressionMode.predefined,
                ml_mode: SymbolCompressionMode.predefined,
                header_bytes: 1,
            };
        }
        let num_seq: u32 = 0;
        let pos: usize = 0;
        if (b0 < 128) {
            num_seq = @as(u32, b0);
            pos = 1;
        } else if (b0 < 255) {
            if (src.len < 2) { return error.NotEnoughBytes; }
            num_seq = ((@as(u32, b0) - 128) << 8) + @as(u32, src[1]);
            pos = 2;
        } else {
            if (src.len < 3) { return error.NotEnoughBytes; }
            num_seq = @as(u32, src[1]) + (@as(u32, src[2]) << 8) + 0x7f00;
            pos = 3;
        }

        if (pos >= src.len) {
            return error.NotEnoughBytes;
        }
        const modes = src[pos];
        if ((modes & 0x03) != 0) {
            return error.ReservedCompressionMode;
        }
        return SequencesHeader {
            num_sequences: num_seq,
            ll_mode: SymbolCompressionMode.fromU8((modes >> 6) & 3),
            of_mode: SymbolCompressionMode.fromU8((modes >> 4) & 3),
            ml_mode: SymbolCompressionMode.fromU8((modes >> 2) & 3),
            header_bytes: pos + 1,
        };
    }

    pub static fn writeHeader(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        num_seq: u32,
        ll_mode: SymbolCompressionMode,
        of_mode: SymbolCompressionMode,
        ml_mode: SymbolCompressionMode,
    ): !void {
        if (num_seq == 0) {
            try out.append(alloc, 0);
            return;
        }
        if (num_seq < 128) {
            try out.append(alloc, @intCast(num_seq));
        } else if (num_seq < 0x7f00) {
            try out.append(alloc, @intCast((num_seq >> 8) + 128));
            try out.append(alloc, @intCast(num_seq & 0xff));
        } else {
            const adj = num_seq - 0x7f00;
            try out.append(alloc, 255);
            try out.append(alloc, @intCast(adj & 0xff));
            try out.append(alloc, @intCast((adj >> 8) & 0xff));
        }
        const modes: u8 = (@as(u8, @intFromEnum(ll_mode)) << 6) |
            (@as(u8, @intFromEnum(of_mode)) << 4) |
            (@as(u8, @intFromEnum(ml_mode)) << 2);
        try out.append(alloc, modes);
    }
}

/// A decoded LZ77 sequence (literals copy + match copy).
pub struct Sequence {
    ll: u32,
    ml: u32,
    of: u32,
}

// ============================================================================
// RFC 8878 Sequence Code Tables (Literals Length & Match Length)
// ============================================================================

pub const LL_BASELINES: [36]u32 = [
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512,
    1024, 2048, 4096, 8192, 16384, 32768, 65536,
];

pub const LL_EXTRA_BITS: [36]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 15, 16,
];

pub const ML_BASELINES: [53]u32 = [
    3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34,
    35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027,
    2051, 4099, 8195, 16387, 32771, 65539,
];

pub const ML_EXTRA_BITS: [53]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10,
    11, 12, 13, 14, 15, 16,
];

/// Map a literal length value to its RFC 8878 symbol code (0..35).
pub fn llToCode(ll: u32): u8 {
    if (ll < 16) {
        return @intCast(ll);
    }
    let i: usize = 35;
    while (i >= 16) {
        if (ll >= LL_BASELINES[i]) {
            return @intCast(i);
        }
        i -= 1;
    }
    return 16;
}

/// Map a match length value (>= 3) to its RFC 8878 symbol code (0..52).
pub fn mlToCode(ml: u32): u8 {
    if (ml < 35) {
        return if (ml >= 3) @intCast(ml - 3) else 0;
    }
    let i: usize = 52;
    while (i >= 32) {
        if (ml >= ML_BASELINES[i]) {
            return @intCast(i);
        }
        i -= 1;
    }
    return 32;
}

/// Map a raw offset value (>= 1) to its RFC 8878 offset code (`floor(log2(offset))`).
pub fn ofToCode(offset_val: u32): u8 {
    if (offset_val == 0) { return 0; }
    return @intCast(31 - @clz(offset_val));
}
