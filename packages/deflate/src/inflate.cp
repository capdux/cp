// Pure-CP RFC 1951 DEFLATE / RFC 1950 Zlib / RFC 1952 Gzip decoder for self-contained roundtrip verification.

import {
    LENGTH_BASE,
    LENGTH_EXTRA_BITS,
    DISTANCE_BASE,
    DISTANCE_EXTRA_BITS,
    fixedLitLenLengths,
    FIXED_CODE_LENGTHS_DISTANCE,
    MAX_CODE_LENGTH,
} from "./huffman_table.cp";
import { CODE_LENGTH_ORDER, NUM_CODE_LENGTH_CODES } from "./huffman_lengths.cp";
import { Adler32Checksum, Crc32Checksum, isValidZlibHeader } from "./checksum.cp";

const std = @import("std");

/// LSB-first bitstream reader for RFC 1951 decoding.
pub struct LsbReader {
    pub data: []const u8,
    pub byte_pos: usize,
    pub bit_buf: u64,
    pub bit_count: u8,

    pub static fn init(data: []const u8): LsbReader {
        return LsbReader {
            data: data,
            byte_pos: 0,
            bit_buf: 0,
            bit_count: 0,
        };
    }

    pub fn ensureBits(*_, n: u8): !void {
        while (_.bit_count < n) {
            if (_.byte_pos >= _.data.len) return error.UnexpectedEof;
            _.bit_buf |= @as(u64, _.data[_.byte_pos]) << @as(u6, @intCast(_.bit_count));
            _.byte_pos += 1;
            _.bit_count += 8;
        }
    }

    pub fn readBits(*_, n: u8): !u32 {
        if (n == 0) return 0;
        try _.ensureBits(n);
        const mask: u64 = (@as(u64, 1) << @as(u6, @intCast(n))) - 1;
        const val: u32 = @truncate(_.bit_buf & mask);
        _.bit_buf >>= @as(u6, @intCast(n));
        _.bit_count -= n;
        return val;
    }

    pub fn alignToByte(*_) {
        const drop: u8 = _.bit_count & 7;
        if (drop > 0) {
            _.bit_buf >>= @as(u6, @intCast(drop));
            _.bit_count -= drop;
        }
    }

    pub fn readAlignedByte(*_): !u8 {
        _.alignToByte();
        if (_.bit_count >= 8) {
            const b: u8 = @truncate(_.bit_buf & 0xff);
            _.bit_buf >>= 8;
            _.bit_count -= 8;
            return b;
        }
        if (_.byte_pos >= _.data.len) return error.UnexpectedEof;
        const b = _.data[_.byte_pos];
        _.byte_pos += 1;
        return b;
    }

    pub fn readU16Le(*_): !u16 {
        const lo = try _.readAlignedByte();
        const hi = try _.readAlignedByte();
        return @as(u16, lo) | (@as(u16, hi) << 8);
    }

    pub fn readU32Le(*_): !u32 {
        const b0 = try _.readAlignedByte();
        const b1 = try _.readAlignedByte();
        const b2 = try _.readAlignedByte();
        const b3 = try _.readAlignedByte();
        return @as(u32, b0) | (@as(u32, b1) << 8) | (@as(u32, b2) << 16) | (@as(u32, b3) << 24);
    }

    pub fn readU32Be(*_): !u32 {
        const b0 = try _.readAlignedByte();
        const b1 = try _.readAlignedByte();
        const b2 = try _.readAlignedByte();
        const b3 = try _.readAlignedByte();
        return (@as(u32, b0) << 24) | (@as(u32, b1) << 16) | (@as(u32, b2) << 8) | @as(u32, b3);
    }
}

/// Canonical Huffman decoder supporting up to 288 symbols and 15-bit codes.
pub struct HuffmanDecoder {
    pub count: [MAX_CODE_LENGTH + 1]u16,
    pub symbols: [288]u16,
    pub max_bits: u8,

    pub static fn build(lengths: []const u8): !HuffmanDecoder {
        let hd = HuffmanDecoder {
            count: unsafe { std.mem.zeroes([MAX_CODE_LENGTH + 1]u16) },
            symbols: unsafe { std.mem.zeroes([288]u16) },
            max_bits: 0,
        };
        for (len of lengths) {
            if (@as(usize, len) > MAX_CODE_LENGTH) return error.InvalidHuffmanLength;
            if (len > 0) {
                hd.count[@as(usize, len)] += 1;
                if (len > hd.max_bits) hd.max_bits = len;
            }
        }
        let offsets: [MAX_CODE_LENGTH + 1]u16 = unsafe { std.mem.zeroes([MAX_CODE_LENGTH + 1]u16) };
        let acc: u16 = 0;
        let b: usize = 1;
        while (b <= MAX_CODE_LENGTH) {
            offsets[b] = acc;
            acc += hd.count[b];
            b += 1;
        }
        let sym: usize = 0;
        while (sym < lengths.len and sym < 288) {
            const len = lengths[sym];
            if (len > 0) {
                const idx = offsets[@as(usize, len)];
                offsets[@as(usize, len)] += 1;
                hd.symbols[@as(usize, idx)] = @intCast(sym);
            }
            sym += 1;
        }
        return hd;
    }

    pub fn decode(reader: *LsbReader): !u16 {
        let code: i32 = 0;
        let first: i32 = 0;
        let index: i32 = 0;
        let len: u8 = 1;
        while (len <= _.max_bits) {
            const bit: i32 = @intCast(try reader.readBits(1));
            code |= bit;
            const cnt: i32 = @intCast(_.count[@as(usize, len)]);
            if (code - cnt < first) {
                const pos: usize = @intCast(index + (code - first));
                return _.symbols[pos];
            }
            index += cnt;
            first = (first + cnt) << 1;
            code <<= 1;
            len += 1;
        }
        return error.InvalidHuffmanCode;
    }
}

fn decodeHuffmanBlock(
    allocator: std.mem.Allocator,
    reader: *LsbReader,
    lit_dec: *const HuffmanDecoder,
    dist_dec: *const HuffmanDecoder,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    while (true) {
        const sym = try lit_dec.decode(reader);
        if (sym < 256) {
            try out.append(allocator, @truncate(sym));
        } else if (sym == 256) {
            break;
        } else if (sym <= 285) {
            const lidx: usize = @as(usize, sym) - 257;
            const extra_l = LENGTH_EXTRA_BITS[lidx];
            const length: usize = @as(usize, LENGTH_BASE[lidx]) + @as(usize, @intCast(try reader.readBits(extra_l)));

            const dsym = try dist_dec.decode(reader);
            if (dsym >= 30) return error.InvalidDistanceCode;
            const didx: usize = @as(usize, dsym);
            const extra_d = DISTANCE_EXTRA_BITS[didx];
            const dist: usize = @as(usize, DISTANCE_BASE[didx]) + @as(usize, @intCast(try reader.readBits(extra_d)));
            if (dist == 0 or dist > out.items.len) return error.InvalidBackreferenceDistance;

            let k: usize = 0;
            while (k < length) {
                const byte = out.items[out.items.len - dist];
                try out.append(allocator, byte);
                k += 1;
            }
        } else {
            return error.InvalidLiteralLengthSymbol;
        }
    }
}

/// Decompress raw RFC 1951 DEFLATE bytes into a freshly allocated buffer.
pub fn inflateBytes(allocator: std.mem.Allocator, compressed: []const u8): ![]u8 {
    let reader = LsbReader.init(compressed);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let bfinal: u32 = 0;
    while (bfinal == 0) {
        bfinal = try reader.readBits(1);
        const btype = try reader.readBits(2);
        if (btype == 0) {
            const len16 = try reader.readU16Le();
            const nlen16 = try reader.readU16Le();
            if (len16 != ~nlen16) return error.InvalidStoredBlockLength;
            let k: usize = 0;
            while (k < @as(usize, len16)) {
                try out.append(allocator, try reader.readAlignedByte());
                k += 1;
            }
        } else if (btype == 1) {
            const flit = fixedLitLenLengths();
            const lit_dec = try HuffmanDecoder.build(flit[0..]);
            const dist_dec = try HuffmanDecoder.build(FIXED_CODE_LENGTHS_DISTANCE[0..]);
            try decodeHuffmanBlock(allocator, &reader, &lit_dec, &dist_dec, &out);
        } else if (btype == 2) {
            const hlit: usize = @as(usize, @intCast(try reader.readBits(5))) + 257;
            const hdist: usize = @as(usize, @intCast(try reader.readBits(5))) + 1;
            const hclen: usize = @as(usize, @intCast(try reader.readBits(4))) + 4;
            if (hlit > 286 or hdist > 30) return error.InvalidDynamicHeader;

            let cl_lens: [NUM_CODE_LENGTH_CODES]u8 = unsafe { std.mem.zeroes([NUM_CODE_LENGTH_CODES]u8) };
            let ci: usize = 0;
            while (ci < hclen) {
                cl_lens[@as(usize, CODE_LENGTH_ORDER[ci])] = @truncate(try reader.readBits(3));
                ci += 1;
            }
            const cl_dec = try HuffmanDecoder.build(cl_lens[0..]);

            let all_lens: [286 + 32]u8 = unsafe { std.mem.zeroes([286 + 32]u8) };
            const total = hlit + hdist;
            let idx: usize = 0;
            while (idx < total) {
                const sym = try cl_dec.decode(&reader);
                if (sym <= 15) {
                    all_lens[idx] = @truncate(sym);
                    idx += 1;
                } else if (sym == 16) {
                    if (idx == 0) return error.InvalidDynamicRepeat;
                    const rep: usize = @as(usize, @intCast(try reader.readBits(2))) + 3;
                    const prev = all_lens[idx - 1];
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = prev;
                        idx += 1;
                        r += 1;
                    }
                } else if (sym == 17) {
                    const rep: usize = @as(usize, @intCast(try reader.readBits(3))) + 3;
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = 0;
                        idx += 1;
                        r += 1;
                    }
                } else if (sym == 18) {
                    const rep: usize = @as(usize, @intCast(try reader.readBits(7))) + 11;
                    let r: usize = 0;
                    while (r < rep and idx < total) {
                        all_lens[idx] = 0;
                        idx += 1;
                        r += 1;
                    }
                } else {
                    return error.InvalidCodeLengthSymbol;
                }
            }

            const lit_dec = try HuffmanDecoder.build(all_lens[0..hlit]);
            const dist_dec = try HuffmanDecoder.build(all_lens[hlit .. hlit + hdist]);
            try decodeHuffmanBlock(allocator, &reader, &lit_dec, &dist_dec, &out);
        } else {
            return error.ReservedBlockType;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Decompress RFC 1950 Zlib stream and verify the 4-byte Adler-32 trailer.
pub fn inflateBytesZlib(allocator: std.mem.Allocator, compressed: []const u8): ![]u8 {
    if (compressed.len < 6) return error.TruncatedZlibStream;
    if (!isValidZlibHeader(compressed[0], compressed[1])) return error.InvalidZlibHeader;
    if ((compressed[1] & 0x20) != 0) return error.UnsupportedPresetDictionary;

    const payload = compressed[2 .. compressed.len - 4];
    const out = try inflateBytes(allocator, payload);
    errdefer { unsafe { allocator.free(out); } }

    const expected: u32 = (@as(u32, compressed[compressed.len - 4]) << 24) |
        (@as(u32, compressed[compressed.len - 3]) << 16) |
        (@as(u32, compressed[compressed.len - 2]) << 8) |
        @as(u32, compressed[compressed.len - 1]);
    let chk = Adler32Checksum.init();
    chk.update(out);
    if (chk.currentHash() != expected) return error.Adler32Mismatch;
    return out;
}

/// Decompress RFC 1952 Gzip stream and verify the CRC-32 and ISIZE trailers.
pub fn inflateBytesGzip(allocator: std.mem.Allocator, compressed: []const u8): ![]u8 {
    if (compressed.len < 18) return error.TruncatedGzipStream;
    if (compressed[0] != 0x1f or compressed[1] != 0x8b or compressed[2] != 8) return error.InvalidGzipHeader;
    const flg = compressed[3];
    let pos: usize = 10;
    if ((flg & 0x04) != 0) {
        if (pos + 2 > compressed.len) return error.TruncatedGzipStream;
        const xlen: usize = @as(usize, compressed[pos]) | (@as(usize, compressed[pos + 1]) << 8);
        pos += 2 + xlen;
    }
    if ((flg & 0x08) != 0) {
        while (pos < compressed.len and compressed[pos] != 0) { pos += 1; }
        pos += 1;
    }
    if ((flg & 0x10) != 0) {
        while (pos < compressed.len and compressed[pos] != 0) { pos += 1; }
        pos += 1;
    }
    if ((flg & 0x02) != 0) {
        pos += 2;
    }
    if (pos + 8 > compressed.len) return error.TruncatedGzipStream;

    const payload = compressed[pos .. compressed.len - 8];
    const out = try inflateBytes(allocator, payload);
    errdefer { unsafe { allocator.free(out); } }

    const t = compressed[compressed.len - 8 ..];
    const expected_crc: u32 = @as(u32, t[0]) | (@as(u32, t[1]) << 8) | (@as(u32, t[2]) << 16) | (@as(u32, t[3]) << 24);
    const expected_isize: u32 = @as(u32, t[4]) | (@as(u32, t[5]) << 8) | (@as(u32, t[6]) << 16) | (@as(u32, t[7]) << 24);

    let crc = Crc32Checksum.init();
    crc.update(out);
    if (crc.currentHash() != expected_crc) return error.Crc32Mismatch;
    if (crc.isizeMod32() != expected_isize) return error.IsizeMismatch;
    return out;
}
