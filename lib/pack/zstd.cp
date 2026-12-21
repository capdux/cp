// Source: Absorbed from /data/dev/bun/src/zstd/zstd.cp | Synced: 2026-11-23T01:34:34Z
// ============================================================================
// lib/pack/zstd.cp — Zstandard (RFC 8478) 压缩/解压缩与帧解析引擎
// 吸收自 Bun src/zstd/zstd.cp，适配 CP 现代强类型与原生内存生命周期
// ============================================================================

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { ZSTD_compress, ZSTD_decompress, ZSTD_compressBound, ZSTD_findDecompressedSize, CompressBoundEstimator } from "./_codecs.cp";
import {
    ZSTD_DEC_MAGIC,
    ZSTD_DICT_MAGIC,
    ZSTD_MAX_BLOCK_BYTES,
    ZstdParsedDict,
    zstdParseFormattedDict,
    xxhash64Zstd,
} from "./zstdDecode.cp";

/// Zstandard 帧魔数 (RFC 8478 Section 3.1.1: 0xFD2FB528, 小端序: 28 B5 2F FD)
pub const ZSTD_MAGIC: u32 = 0xFD2FB528;

/// Zstandard 可跳过帧魔数前缀 (0x184D2A50 ~ 0x184D2A5F)
pub const ZSTD_SKIPPABLE_MAGIC_MIN: u32 = 0x184D2A50;
pub const ZSTD_SKIPPABLE_MAGIC_MAX: u32 = 0x184D2A5F;

pub const ZSTD_DEFAULT_CLEVEL: i32 = 3;
pub const ZSTD_MAX_CLEVEL: i32 = 22;
pub const ZSTD_MIN_CLEVEL: i32 = 1;

/// Zstd 帧头元数据解析视图
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ZstdFrameHeader {
    magic: u32 = ZSTD_MAGIC,
    single_segment: bool = false,
    content_checksum: bool = false,
    dictionary_id: u32 = 0,
    window_size: u64 = 0,
    content_size: u64 = 0,
    header_size: usize = 0,

    /// 校验切片是否以合法的 Zstandard 帧头起始
    pub static fn isZstdHeader(src: []const u8): bool {
        if (src.len < 4) { return false; }
        const magic = (src[0] as u32) | ((src[1] as u32) << 8) | ((src[2] as u32) << 16) | ((src[3] as u32) << 24);
        return magic == ZSTD_MAGIC;
    }

    /// 校验是否为可跳过帧 (Skippable Frame)
    pub static fn isSkippableHeader(src: []const u8): bool {
        if (src.len < 4) { return false; }
        const magic = (src[0] as u32) | ((src[1] as u32) << 8) | ((src[2] as u32) << 16) | ((src[3] as u32) << 24);
        return magic >= ZSTD_SKIPPABLE_MAGIC_MIN && magic <= ZSTD_SKIPPABLE_MAGIC_MAX;
    }

    /// 从原始字节流中快速解析 Zstandard 帧描述符 (RFC 8478 Section 3.1.1.1)
    pub static fn parse(src: []const u8): ZstdFrameHeader? {
        if (src.len < 5) { return null; }
        const magic = (src[0] as u32) | ((src[1] as u32) << 8) | ((src[2] as u32) << 16) | ((src[3] as u32) << 24);
        if (magic != ZSTD_MAGIC) { return null; }

        const fhd = src[4];
        // Reserved bit (bit 3) and unused bit (bit 4) must be 0 per RFC 8478
        const single_segment = (fhd & 0x20) != 0;
        const content_checksum = (fhd & 0x04) != 0;
        const dict_id_flag = fhd & 0x03;
        const fcs_flag = (fhd >> 6) & 0x03;

        let pos: usize = 5;
        let window_size: u64 = 0;
        if (!single_segment) {
            if (pos >= src.len) { return null; }
            const win_desc = src[pos];
            pos += 1;
            const exp = (win_desc >> 3) & 0x1F;
            const mantissa = win_desc & 0x07;
            let base: u64 = 1024;
            let e: u8 = 0;
            while (e < exp) {
                base = base << 1;
                e += 1;
            }
            window_size = base + (base >> 3) * (mantissa as u64);
        }

        let dict_id: u32 = 0;
        if (dict_id_flag == 1) {
            if (pos + 1 > src.len) { return null; }
            dict_id = src[pos] as u32;
            pos += 1;
        } else if (dict_id_flag == 2) {
            if (pos + 2 > src.len) { return null; }
            dict_id = (src[pos] as u32) | ((src[pos + 1] as u32) << 8);
            pos += 2;
        } else if (dict_id_flag == 3) {
            if (pos + 4 > src.len) { return null; }
            dict_id = (src[pos] as u32)
                | ((src[pos + 1] as u32) << 8)
                | ((src[pos + 2] as u32) << 16)
                | ((src[pos + 3] as u32) << 24);
            pos += 4;
        }

        let content_size: u64 = 0;
        if (fcs_flag == 0) {
            if (single_segment) {
                if (pos >= src.len) { return null; }
                content_size = src[pos] as u64;
                pos += 1;
            }
        } else if (fcs_flag == 1) {
            if (pos + 2 > src.len) { return null; }
            content_size = ((src[pos] as u64) | ((src[pos + 1] as u64) << 8)) + 256;
            pos += 2;
        } else if (fcs_flag == 2) {
            if (pos + 4 > src.len) { return null; }
            content_size = (src[pos] as u64)
                | ((src[pos + 1] as u64) << 8)
                | ((src[pos + 2] as u64) << 16)
                | ((src[pos + 3] as u64) << 24);
            pos += 4;
        } else if (fcs_flag == 3) {
            if (pos + 8 > src.len) { return null; }
            const low32: u64 = ((src[pos] as u32)
                | ((src[pos + 1] as u32) << 8)
                | ((src[pos + 2] as u32) << 16)
                | ((src[pos + 3] as u32) << 24)) as u64;
            const high32: u64 = ((src[pos + 4] as u32)
                | ((src[pos + 5] as u32) << 8)
                | ((src[pos + 6] as u32) << 16)
                | ((src[pos + 7] as u32) << 24)) as u64;
            content_size = low32 | (high32 << 32);
            pos += 8;
        }

        if (single_segment) {
            window_size = content_size;
        }

        return ZstdFrameHeader {
            magic: magic,
            single_segment: single_segment,
            content_checksum: content_checksum,
            dictionary_id: dict_id,
            window_size: window_size,
            content_size: content_size,
            header_size: pos,
        };
    }
}

/// Zstandard 面向对象门面与核心算法容器
pub struct Zstd {
    /// 纯算术预估最大压缩输出大小（零 C 依赖）
    pub static fn bound(source_len: usize): usize {
        return CompressBoundEstimator.zstdBound(source_len);
    }

    /// 查询 C-FFI 官方推荐分配大小
    pub static fn compressBound(source_len: usize): usize {
        return CompressBoundEstimator.zstdBound(source_len);
    }

    /// 解析 Zstd 压缩包内的原始解压后体积
    pub static fn findDecompressedSize(src: []const u8): u64? {
        const hdr = ZstdFrameHeader.parse(src);
        if (hdr != null && (hdr.?.content_size > 0 || hdr.?.single_segment)) {
            return hdr.?.content_size;
        }
        return null;
    }

    /// 单次执行 Zstd 压缩至预分配目标切片
    pub static fn compress(dest: []u8, src: []const u8, level: i32 = ZSTD_DEFAULT_CLEVEL): usize? {
        if (dest.len < Zstd.bound(src.len)) {
            return null;
        }
        const out_size = ZSTD_compress(dest.ptr, dest.len, src.ptr, src.len, level);
        if (out_size == 0) {
            return null;
        }
        return out_size;
    }

    /// 单次执行 Zstd 解压至预分配目标切片
    pub static fn decompress(dest: []u8, src: []const u8): usize? {
        if (!ZstdFrameHeader.isZstdHeader(src)) {
            return null;
        }
        const out_size = ZSTD_decompress(dest.ptr, dest.len, src.ptr, src.len);
        if (out_size == 0) {
            return null;
        }
        return out_size;
    }

    /// 自动分配缓冲区并完成解压
    pub static fn decompressAlloc(src: []const u8): ([]u8)? {
        const expected_size = Zstd.findDecompressedSize(src);
        const target_size: usize = if (expected_size != null && expected_size.? > 0) (expected_size.? as usize) else 65536;

        let raw_buf: [*]u8 = @alloc(target_size);
        let out_buf = unsafe { raw_buf[0..target_size] };

        const actual_size = Zstd.decompress(out_buf, src);
        if (actual_size == null) {
            return null;
        }
        return out_buf[0 .. actual_size.?];
    }
}

// ============================================================================
// Pure-CP RFC 8878 Zstandard Encoder (Levels 1..=6, LZ77 + Predefined FSE +
// Canonical Huffman Literals + Raw & Formatted Dictionary Support)
// ============================================================================

/// Error set returned by the pure-CP RFC 8878 Zstandard encoder.
pub err ZstdEncodeError {
    OutOfMemory,
    InvalidDictionary,
    EncodingFailed,
}

const ENC_MAX_DICT_WINDOW: usize = 131072; // 128 KiB
const ENC_HUFF_MAX_BITS: usize = 11;

const ENC_LL_BASE: [36]u32 = [
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512, 1024, 2048, 4096,
    8192, 16384, 32768, 65536,
];
const ENC_LL_BITS: [36]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12,
    13, 14, 15, 16,
];

const ENC_ML_BASE: [53]u32 = [
    3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18,
    19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34,
    35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027, 2051,
    4099, 8195, 16387, 32771, 65539,
];
const ENC_ML_BITS: [53]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11,
    12, 13, 14, 15, 16,
];

const ENC_PREDEF_LL_DIST: [36]i16 = [
    4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1,
    -1, -1, -1, -1,
];
const ENC_PREDEF_ML_DIST: [53]i16 = [
    1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1,
    -1, -1, -1, -1, -1,
];
const ENC_PREDEF_OF_DIST: [29]i16 = [
    1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1,
];

fn encHighestBitU32(val: u32): usize {
    let v: u32 = val;
    let b: usize = 0;
    while (v > 1) {
        v >>= 1;
        b += 1;
    }
    return b;
}

fn encReadU32Le(src: []const u8, off: usize): u32 {
    return @as(u32, src[off]) |
        (@as(u32, src[off + 1]) << 8) |
        (@as(u32, src[off + 2]) << 16) |
        (@as(u32, src[off + 3]) << 24);
}

fn encAppendU8(out: *OwnedBytes, alloc: std.mem.Allocator, v: u8): void ! ZstdEncodeError {
    if (alloc.ptr == out.alloc.ptr) {}
    out.appendByte(v) catch return ZstdEncodeError.OutOfMemory;
}

fn encAppendU16LE(out: *OwnedBytes, alloc: std.mem.Allocator, v: u16): void ! ZstdEncodeError {
    if (alloc.ptr == out.alloc.ptr) {}
    const buf: [2]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return ZstdEncodeError.OutOfMemory;
}

fn encAppendU24LE(out: *OwnedBytes, alloc: std.mem.Allocator, v: u32): void ! ZstdEncodeError {
    if (alloc.ptr == out.alloc.ptr) {}
    const buf: [3]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
        @as(u8, @truncate((v >> 16) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return ZstdEncodeError.OutOfMemory;
}

fn encAppendU32LE(out: *OwnedBytes, alloc: std.mem.Allocator, v: u32): void ! ZstdEncodeError {
    if (alloc.ptr == out.alloc.ptr) {}
    const buf: [4]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
        @as(u8, @truncate((v >> 16) & 0xFF)),
        @as(u8, @truncate((v >> 24) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return ZstdEncodeError.OutOfMemory;
}

fn encAppendU64LE(out: *OwnedBytes, alloc: std.mem.Allocator, v: u64): void ! ZstdEncodeError {
    if (alloc.ptr == out.alloc.ptr) {}
    const buf: [8]u8 = [
        @as(u8, @truncate(v & 0xFF)),
        @as(u8, @truncate((v >> 8) & 0xFF)),
        @as(u8, @truncate((v >> 16) & 0xFF)),
        @as(u8, @truncate((v >> 24) & 0xFF)),
        @as(u8, @truncate((v >> 32) & 0xFF)),
        @as(u8, @truncate((v >> 40) & 0xFF)),
        @as(u8, @truncate((v >> 48) & 0xFF)),
        @as(u8, @truncate((v >> 56) & 0xFF)),
    ];
    out.appendSlice(buf[0..]) catch return ZstdEncodeError.OutOfMemory;
}

fn encEmitBlockHeader(
    out: *OwnedBytes,
    alloc: std.mem.Allocator,
    last: bool,
    block_type: u32,
    block_size: usize,
): void ! ZstdEncodeError {
    const last_bit: u32 = if (last) 1 else 0;
    const header: u32 = last_bit | ((block_type & 3) << 1) | (@as(u32, @intCast(block_size)) << 3);
    encAppendU24LE(out, alloc, header)?;
}

/// Forward LSB-first bit writer producing RFC 8878 reverse bitstreams (ending with sentinel `1` bit).
struct RevBitWriter {
    buf: OwnedBytes,
    bit_buf: u64 = 0,
    bit_cnt: usize = 0,

    static fn init(alloc: std.mem.Allocator): RevBitWriter {
        return RevBitWriter{
            buf: OwnedBytes.init(alloc),
            bit_buf: 0,
            bit_cnt: 0,
        };
    }

    ~init() {
        _.buf.deinit();
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (alloc.ptr == _.buf.alloc.ptr) {}
        _.buf.deinit();
    }

    fn writeBits(*_, alloc: std.mem.Allocator, val: u32, nbits: usize): void ! ZstdEncodeError {
        if (nbits == 0) return;
        const mask: u64 = if (nbits >= 32) 0xFFFFFFFF else ((@as(u64, 1) << @as(u6, @intCast(nbits))) - 1);
        _.bit_buf |= (@as(u64, val) & mask) << @as(u6, @intCast(_.bit_cnt));
        _.bit_cnt += nbits;
        while (_.bit_cnt >= 8) {
            encAppendU8(*_.buf, alloc, @as(u8, @truncate(_.bit_buf & 0xFF)))?;
            _.bit_buf >>= 8;
            _.bit_cnt -= 8;
        }
    }

    fn finishWithSentinel(*_, alloc: std.mem.Allocator): void ! ZstdEncodeError {
        _.writeBits(alloc, 1, 1)?;
        if (_.bit_cnt > 0) {
            encAppendU8(*_.buf, alloc, @as(u8, @truncate(_.bit_buf & 0xFF)))?;
            _.bit_buf = 0;
            _.bit_cnt = 0;
        }
    }
}

// ============================================================================
// Predefined FSE Encoder Tables (Exact Bijective Inverse of RFC 8878 Decoder)
// ============================================================================

struct EncFseSlot {
    state: u8 = 0,
    num_bits: u8 = 0,
    baseline: u16 = 0,
}

struct EncFseTable {
    accuracy_log: usize = 0,
    sym_count: [64]u8 = [0; 64],
    sym_slots: [256]EncFseSlot = undefined, // 64 symbols * 4 slots max

    fn build(*_, norm: []const i16, max_sym: usize, acc_log: usize) {
        const table_size: usize = @as(usize, 1) << @as(u6, @intCast(acc_log));
        const table_mask: usize = table_size - 1;
        const step: usize = (table_size >> 1) + (table_size >> 3) + 3;

        let symbols: [64]u8 = [0; 64];
        let sym_next: [64]u16 = [0; 64];
        let high_thresh: usize = table_size - 1;

        let s: usize = 0;
        while (s <= max_sym) : (s += 1) {
            _.sym_count[s] = 0;
            if (norm[s] == -1) {
                symbols[high_thresh] = @as(u8, @intCast(s));
                if (high_thresh > 0) high_thresh -= 1;
                sym_next[s] = 1;
            } else if (norm[s] > 0) {
                sym_next[s] = @as(u16, @intCast(norm[s]));
            }
        }

        let pos: usize = 0;
        s = 0;
        while (s <= max_sym) : (s += 1) {
            if (norm[s] <= 0) continue;
            const cnt: usize = @as(usize, @intCast(norm[s]));
            let k: usize = 0;
            while (k < cnt) : (k += 1) {
                symbols[pos] = @as(u8, @intCast(s));
                pos = (pos + step) & table_mask;
                while (pos > high_thresh) {
                    pos = (pos + step) & table_mask;
                }
            }
        }

        let i: usize = 0;
        while (i < table_size) : (i += 1) {
            const sym: usize = @as(usize, symbols[i]);
            const next_st: u32 = @as(u32, sym_next[sym]);
            sym_next[sym] += 1;
            const hb: usize = encHighestBitU32(next_st);
            const nb: usize = acc_log - hb;
            const base: u16 = @as(u16, @intCast((next_st << @as(u5, @intCast(nb))) - @as(u32, @intCast(table_size))));

            const slot_idx: usize = @as(usize, _.sym_count[sym]);
            _.sym_slots[sym * 4 + slot_idx] = EncFseSlot{
                state: @as(u8, @intCast(i)),
                num_bits: @as(u8, @intCast(nb)),
                baseline: base,
            };
            _.sym_count[sym] += 1;
        }

        _.accuracy_log = acc_log;
    }

    fn firstState(sym: usize): usize {
        return @as(usize, _.sym_slots[sym * 4].state);
    }

    fn findPrev(sym: usize, next_st: usize): EncFseSlot {
        const cnt: usize = @as(usize, _.sym_count[sym]);
        let k: usize = 0;
        while (k < cnt) : (k += 1) {
            const sl: EncFseSlot = _.sym_slots[sym * 4 + k];
            const base: usize = @as(usize, sl.baseline);
            const span: usize = @as(usize, 1) << @as(u6, @intCast(sl.num_bits));
            if (next_st >= base && next_st < base + span) {
                return sl;
            }
        }
        return _.sym_slots[sym * 4];
    }
}

fn encodeLLCode(lit_len: u32): usize {
    if (lit_len <= 15) return @as(usize, lit_len);
    let c: usize = 35;
    while (c > 15) : (c -= 1) {
        if (lit_len >= ENC_LL_BASE[c]) return c;
    }
    return 15;
}

fn encodeMLCode(match_len: u32): usize {
    if (match_len <= 34) return @as(usize, match_len - 3);
    let c: usize = 52;
    while (c > 31) : (c -= 1) {
        if (match_len >= ENC_ML_BASE[c]) return c;
    }
    return 31;
}

// ============================================================================
// Canonical Huffman Literal Compressor (RFC 8878 §4.2, Direct 4-Bit Weights)
// ============================================================================

fn encodeHuffmanSingleStream(
    alloc: std.mem.Allocator,
    data: []const u8,
    codes: []const u16,
    nbits: []const u8,
): []u8 ! ZstdEncodeError {
    let bw = RevBitWriter.init(alloc);

    let i: usize = data.len;
    while (i > 0) {
        i -= 1;
        const sym: usize = @as(usize, data[i]);
        bw.writeBits(alloc, @as(u32, codes[sym]), @as(usize, nbits[sym]))?;
    }
    bw.finishWithSentinel(alloc)?;
    return bw.buf.toOwnedSlice() catch return ZstdEncodeError.OutOfMemory;
}

fn tryEncodeHuffmanLiterals(
    alloc: std.mem.Allocator,
    lits: []const u8,
    raw_section_len: usize,
    out: *OwnedBytes,
): bool ! ZstdEncodeError {
    if (lits.len < 32) return false;

    let freq: [256]u32 = [0; 256];
    let i: usize = 0;
    while (i < lits.len) : (i += 1) {
        freq[@as(usize, lits[i])] += 1;
    }

    let max_sym: usize = 0;
    let distinct: usize = 0;
    let s: usize = 0;
    while (s < 256) : (s += 1) {
        if (freq[s] > 0) {
            distinct += 1;
            max_sym = s;
        }
    }
    // Direct 4-bit weights supports num_weights = max_sym <= 128 (covers all ASCII/JSON)
    if (distinct < 2 || max_sym > 128) return false;

    // Build Huffman tree (at most 129 leaves -> 257 nodes)
    let node_freq: [260]u32 = [0; 260];
    let node_left: [260]i16 = [-1; 260];
    let node_right: [260]i16 = [-1; 260];
    let node_active: [260]bool = [false; 260];
    let leaf_sym: [260]u8 = [0; 260];

    let num_nodes: usize = 0;
    s = 0;
    while (s <= max_sym) : (s += 1) {
        if (freq[s] > 0) {
            node_freq[num_nodes] = freq[s];
            node_left[num_nodes] = -1;
            node_right[num_nodes] = -1;
            node_active[num_nodes] = true;
            leaf_sym[num_nodes] = @as(u8, @intCast(s));
            num_nodes += 1;
        }
    }

    let active_cnt: usize = num_nodes;
    while (active_cnt > 1) {
        let min1: usize = 259;
        let min2: usize = 259;
        let f1: u32 = 0xFFFFFFFF;
        let f2: u32 = 0xFFFFFFFF;
        let n: usize = 0;
        while (n < num_nodes) : (n += 1) {
            if (!node_active[n]) continue;
            const nf: u32 = node_freq[n];
            if (nf < f1) {
                f2 = f1;
                min2 = min1;
                f1 = nf;
                min1 = n;
            } else if (nf < f2) {
                f2 = nf;
                min2 = n;
            }
        }
        node_active[min1] = false;
        node_active[min2] = false;
        node_freq[num_nodes] = f1 + f2;
        node_left[num_nodes] = @as(i16, @intCast(min1));
        node_right[num_nodes] = @as(i16, @intCast(min2));
        node_active[num_nodes] = true;
        num_nodes += 1;
        active_cnt -= 1;
    }

    // Compute leaf depths via iterative stack
    let lengths: [256]u8 = [0; 256];
    let stk_node: [260]usize = [0; 260];
    let stk_depth: [260]u8 = [0; 260];
    let sp: usize = 1;
    stk_node[0] = num_nodes - 1;
    stk_depth[0] = 0;

    let max_b: usize = 0;
    while (sp > 0) {
        sp -= 1;
        const cur: usize = stk_node[sp];
        const d: u8 = stk_depth[sp];
        if (node_left[cur] < 0) {
            const sym: usize = @as(usize, leaf_sym[cur]);
            const clamped_d: u8 = if (d > ENC_HUFF_MAX_BITS) @as(u8, ENC_HUFF_MAX_BITS) else d;
            lengths[sym] = clamped_d;
            if (@as(usize, clamped_d) > max_b) max_b = @as(usize, clamped_d);
        } else {
            stk_node[sp] = @as(usize, @intCast(node_left[cur]));
            stk_depth[sp] = d + 1;
            sp += 1;
            stk_node[sp] = @as(usize, @intCast(node_right[cur]));
            stk_depth[sp] = d + 1;
            sp += 1;
        }
    }
    if (max_b == 0 || max_b > ENC_HUFF_MAX_BITS) return false;

    // Enforce exact Kraft sum == (1 << max_b) after any length clamping
    const target_kraft: u32 = @as(u32, 1) << @as(u5, @intCast(max_b));
    let kraft: u32 = 0;
    s = 0;
    while (s <= max_sym) : (s += 1) {
        if (lengths[s] > 0) {
            kraft += @as(u32, 1) << @as(u5, @intCast(max_b - @as(usize, lengths[s])));
        }
    }

    while (kraft > target_kraft) {
        // Lengthen a symbol with length < max_b (prefer lowest frequency among longest < max_b)
        let best_s: usize = 256;
        let best_l: u8 = 0;
        let best_f: u32 = 0xFFFFFFFF;
        s = 0;
        while (s <= max_sym) : (s += 1) {
            if (lengths[s] > 0 && @as(usize, lengths[s]) < max_b) {
                if (lengths[s] > best_l || (lengths[s] == best_l && freq[s] < best_f)) {
                    best_l = lengths[s];
                    best_f = freq[s];
                    best_s = s;
                }
            }
        }
        if (best_s == 256) return false;
        lengths[best_s] += 1;
        kraft -= @as(u32, 1) << @as(u5, @intCast(max_b - @as(usize, lengths[best_s])));
    }

    while (kraft < target_kraft) {
        const deficit: u32 = target_kraft - kraft;
        let best_s: usize = 256;
        let best_f: u32 = 0;
        s = 0;
        while (s <= max_sym) : (s += 1) {
            if (lengths[s] > 1) {
                const add: u32 = @as(u32, 1) << @as(u5, @intCast(max_b - @as(usize, lengths[s])));
                if (add <= deficit && freq[s] > best_f) {
                    best_f = freq[s];
                    best_s = s;
                }
            }
        }
        if (best_s == 256) return false;
        const add: u32 = @as(u32, 1) << @as(u5, @intCast(max_b - @as(usize, lengths[best_s])));
        lengths[best_s] -= 1;
        kraft += add;
    }

    // Convert lengths -> RFC 8878 weights & canonical codes (matching HuffTable.buildFromWeights)
    let weights: [256]u8 = [0; 256];
    let rank_count: [ENC_HUFF_MAX_BITS + 2]u32 = [0; ENC_HUFF_MAX_BITS + 2];
    s = 0;
    while (s <= max_sym) : (s += 1) {
        if (lengths[s] > 0) {
            const w: u8 = @as(u8, @intCast(max_b + 1 - @as(usize, lengths[s])));
            weights[s] = w;
            rank_count[@as(usize, w)] += 1;
        }
    }

    let rank_idx: [ENC_HUFF_MAX_BITS + 2]usize = [0; ENC_HUFF_MAX_BITS + 2];
    let next_idx: usize = 0;
    let w: usize = 1;
    while (w <= max_b) : (w += 1) {
        rank_idx[w] = next_idx;
        const span: usize = @as(usize, 1) << @as(u6, @intCast(w - 1));
        next_idx += @as(usize, rank_count[w]) * span;
    }
    if (next_idx != @as(usize, target_kraft)) return false;

    let codes: [256]u16 = [0; 256];
    let nbits: [256]u8 = [0; 256];
    s = 0;
    while (s <= max_sym) : (s += 1) {
        const wi: usize = @as(usize, weights[s]);
        if (wi == 0) continue;
        const nb: u8 = @as(u8, @intCast(max_b + 1 - wi));
        const span: usize = @as(usize, 1) << @as(u6, @intCast(wi - 1));
        const base: usize = rank_idx[wi];
        rank_idx[wi] += span;
        codes[s] = @as(u16, @intCast(base >> @as(u6, @intCast(wi - 1))));
        nbits[s] = nb;
    }

    // Direct 4-bit weights header: hbyte = 127 + num_w (num_w = max_sym)
    const num_w: usize = max_sym;
    const tree_bytes: usize = 1 + (num_w + 1) / 2;

    if (lits.len < 1024) {
        // 1-stream Compressed Literals (size_fmt = 0, 3-byte header)
        const s1 = encodeHuffmanSingleStream(alloc, lits, codes[0..], nbits[0..])?;
        defer { unsafe { alloc.free(s1); } }
        const comp_size: usize = tree_bytes + s1.len;
        if (comp_size >= 1024 || 3 + comp_size >= raw_section_len) return false;

        const hdr: u32 = 2 | (0 << 2) | (@as(u32, @intCast(lits.len)) << 4) | (@as(u32, @intCast(comp_size)) << 14);
        encAppendU24LE(out, alloc, hdr)?;
        encAppendU8(out, alloc, @as(u8, @intCast(127 + num_w)))?;
        let k: usize = 0;
        while (k < num_w) : (k += 2) {
            const hi: u8 = weights[k] & 0x0F;
            const lo: u8 = if (k + 1 < num_w) (weights[k + 1] & 0x0F) else 0;
            encAppendU8(out, alloc, (hi << 4) | lo)?;
        }
        out.appendSlice(s1) catch return ZstdEncodeError.OutOfMemory;
        return true;
    }

    // 4-stream Compressed Literals
    const seg: usize = (lits.len + 3) / 4;
    if (seg == 0 || seg * 3 >= lits.len) return false;
    const s1 = encodeHuffmanSingleStream(alloc, lits[0..seg], codes[0..], nbits[0..])?;
    defer { unsafe { alloc.free(s1); } }
    const s2 = encodeHuffmanSingleStream(alloc, lits[seg..seg * 2], codes[0..], nbits[0..])?;
    defer { unsafe { alloc.free(s2); } }
    const s3 = encodeHuffmanSingleStream(alloc, lits[seg * 2..seg * 3], codes[0..], nbits[0..])?;
    defer { unsafe { alloc.free(s3); } }
    const s4 = encodeHuffmanSingleStream(alloc, lits[seg * 3..lits.len], codes[0..], nbits[0..])?;
    defer { unsafe { alloc.free(s4); } }

    if (s1.len == 0 || s2.len == 0 || s3.len == 0 || s4.len == 0) return false;
    if (s1.len > 65535 || s2.len > 65535 || s3.len > 65535) return false;

    const comp_size: usize = tree_bytes + 6 + s1.len + s2.len + s3.len + s4.len;
    let hdr_len: usize = 5;
    let size_fmt: u8 = 3;
    if (lits.len < 16384 && comp_size < 16384) {
        hdr_len = 4;
        size_fmt = 2;
    }
    if (hdr_len + comp_size >= raw_section_len) return false;

    if (size_fmt == 2) {
        const hdr: u32 = 2 | (2 << 2) | (@as(u32, @intCast(lits.len)) << 4) | (@as(u32, @intCast(comp_size)) << 18);
        encAppendU32LE(out, alloc, hdr)?;
    } else {
        const hdr: u64 = 2 | (3 << 2) | (@as(u64, @intCast(lits.len)) << 4) | (@as(u64, @intCast(comp_size)) << 22);
        encAppendU32LE(out, alloc, @as(u32, @truncate(hdr & 0xFFFFFFFF)))?;
        encAppendU8(out, alloc, @as(u8, @truncate((hdr >> 32) & 0xFF)))?;
    }

    encAppendU8(out, alloc, @as(u8, @intCast(127 + num_w)))?;
    let k: usize = 0;
    while (k < num_w) : (k += 2) {
        const hi: u8 = weights[k] & 0x0F;
        const lo: u8 = if (k + 1 < num_w) (weights[k + 1] & 0x0F) else 0;
        encAppendU8(out, alloc, (hi << 4) | lo)?;
    }
    encAppendU16LE(out, alloc, @as(u16, @intCast(s1.len)))?;
    encAppendU16LE(out, alloc, @as(u16, @intCast(s2.len)))?;
    encAppendU16LE(out, alloc, @as(u16, @intCast(s3.len)))?;
    out.appendSlice(s1) catch return ZstdEncodeError.OutOfMemory;
    out.appendSlice(s2) catch return ZstdEncodeError.OutOfMemory;
    out.appendSlice(s3) catch return ZstdEncodeError.OutOfMemory;
    out.appendSlice(s4) catch return ZstdEncodeError.OutOfMemory;
    return true;
}

// ============================================================================
// LZ77 Match Finder + Level Parameters + Block Compressor
// ============================================================================

struct EncSeq {
    lit_len: u32 = 0,
    match_len: u32 = 0,
    raw_offset: u32 = 0,
}

struct EncLevelParams {
    min_match: usize = 4,
    hash_len: usize = 4,
    max_chain: usize = 1,
    lazy_depth: usize = 0,
    miss_step: usize = 1,
    use_huffman: bool = true,
}

fn encParamsForLevel(level: i32): EncLevelParams {
    let lv: i32 = level;
    if (lv < 1) lv = 1;
    if (lv > 6) lv = 6;
    if (lv == 1) {
        return EncLevelParams{ min_match: 4, hash_len: 4, max_chain: 1, lazy_depth: 0, miss_step: 2, use_huffman: false };
    } else if (lv == 2) {
        return EncLevelParams{ min_match: 4, hash_len: 4, max_chain: 2, lazy_depth: 0, miss_step: 1, use_huffman: true };
    } else if (lv == 3) {
        return EncLevelParams{ min_match: 3, hash_len: 3, max_chain: 6, lazy_depth: 0, miss_step: 1, use_huffman: true };
    } else if (lv == 4) {
        return EncLevelParams{ min_match: 3, hash_len: 3, max_chain: 12, lazy_depth: 1, miss_step: 1, use_huffman: true };
    } else if (lv == 5) {
        return EncLevelParams{ min_match: 3, hash_len: 3, max_chain: 24, lazy_depth: 1, miss_step: 1, use_huffman: true };
    }
    return EncLevelParams{ min_match: 3, hash_len: 3, max_chain: 64, lazy_depth: 2, miss_step: 1, use_huffman: true };
}

fn encVByte(dict_tail: []const u8, src: []const u8, vpos: usize): u8 {
    if (vpos < dict_tail.len) return dict_tail[vpos];
    return src[vpos - dict_tail.len];
}

fn encVHash(dict_tail: []const u8, src: []const u8, vpos: usize, hash_log: u5, hash_len: usize): usize {
    const b0: u32 = @as(u32, encVByte(dict_tail, src, vpos));
    const b1: u32 = @as(u32, encVByte(dict_tail, src, vpos + 1));
    const b2: u32 = @as(u32, encVByte(dict_tail, src, vpos + 2));
    const b3: u32 = if (hash_len >= 4) @as(u32, encVByte(dict_tail, src, vpos + 3)) else 0;
    const v: u32 = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    const shift: u5 = @as(u5, @intCast(32 - @as(usize, hash_log)));
    return @as(usize, (v *% 2654435761) >> shift);
}

fn encMatchLen(
    dict_tail: []const u8,
    src: []const u8,
    cand_vpos: usize,
    cur_vpos: usize,
    max_len: usize,
): usize {
    let m: usize = 0;
    while (m < max_len) : (m += 1) {
        if (encVByte(dict_tail, src, cand_vpos + m) != encVByte(dict_tail, src, cur_vpos + m)) {
            break;
        }
    }
    return m;
}

fn encInsertPos(
    dict_tail: []const u8,
    src: []const u8,
    vpos: usize,
    head: *[]u32,
    chain: *[]u32,
    chain_mask: usize,
    hash_log: u5,
    hash_len: usize,
) {
    const h: usize = encVHash(dict_tail, src, vpos, hash_log, hash_len);
    const prev: u32 = head[h];
    head[h] = @as(u32, @intCast(vpos + 1));
    if (chain.len > 0) {
        chain[vpos & chain_mask] = prev;
    }
}

struct MatchCandidate {
    len: usize = 0,
    offset: usize = 0,
}

fn encFindBestMatch(
    dict_tail: []const u8,
    src: []const u8,
    cur_vpos: usize,
    block_end_vpos: usize,
    head: []const u32,
    chain: []const u32,
    chain_mask: usize,
    hash_log: u5,
    params: EncLevelParams,
    rep_offsets: [3]u32,
    has_lits: bool,
): MatchCandidate {
    if (cur_vpos + params.hash_len > block_end_vpos) {
        return MatchCandidate{};
    }
    const max_len: usize = block_end_vpos - cur_vpos;
    let best_len: usize = params.min_match - 1;
    let best_off: usize = 0;

    // 1. Check Repeat_Offset candidates first (RFC 8878 §3.1.1.5)
    let r: usize = 0;
    while (r < 3) : (r += 1) {
        let roff: usize = @as(usize, rep_offsets[r]);
        if (!has_lits && r == 0) {
            if (rep_offsets[0] > 1) {
                roff = @as(usize, rep_offsets[0] - 1);
            } else {
                continue;
            }
        }
        if (roff > 0 && roff <= cur_vpos) {
            const m: usize = encMatchLen(dict_tail, src, cur_vpos - roff, cur_vpos, max_len);
            if (m > best_len) {
                best_len = m;
                best_off = roff;
                if (best_len >= 128 || best_len >= max_len) {
                    return MatchCandidate{ len: best_len, offset: best_off };
                }
            }
        }
    }

    // 2. Hash chain probe
    const h: usize = encVHash(dict_tail, src, cur_vpos, hash_log, params.hash_len);
    let cand_plus1: u32 = head[h];
    let steps: usize = 0;
    const max_dist: usize = 1 << 20; // 1 MiB search window cap
    while (cand_plus1 != 0 && steps < params.max_chain && best_len < max_len) : (steps += 1) {
        const cand: usize = @as(usize, cand_plus1 - 1);
        if (cand >= cur_vpos) break;
        const off: usize = cur_vpos - cand;
        if (off > max_dist) break;

        // Quick rejection on boundary byte
        if (encVByte(dict_tail, src, cand + best_len) == encVByte(dict_tail, src, cur_vpos + best_len)) {
            const m: usize = encMatchLen(dict_tail, src, cand, cur_vpos, max_len);
            if (m > best_len) {
                best_len = m;
                best_off = off;
                if (best_len >= 128 || best_len >= max_len) break;
            }
        }

        if (chain.len == 0) break;
        const next_plus1: u32 = chain[cand & chain_mask];
        if (next_plus1 >= cand_plus1) break;
        cand_plus1 = next_plus1;
    }

    if (best_len < params.min_match) {
        return MatchCandidate{};
    }
    return MatchCandidate{ len: best_len, offset: best_off };
}

fn encEncodeOffsetAndUpdateRep(
    offset: usize,
    lit_len: u32,
    rep: *[3]u32,
): u32 {
    const off_u32: u32 = @as(u32, @intCast(offset));
    if (lit_len > 0) {
        if (off_u32 == rep.*[0]) {
            return 1;
        } else if (off_u32 == rep.*[1]) {
            const tmp: u32 = rep.*[1];
            rep.*[1] = rep.*[0];
            rep.*[0] = tmp;
            return 2;
        } else if (off_u32 == rep.*[2]) {
            const tmp: u32 = rep.*[2];
            rep.*[2] = rep.*[1];
            rep.*[1] = rep.*[0];
            rep.*[0] = tmp;
            return 3;
        }
    } else {
        if (off_u32 == rep.*[1]) {
            const tmp: u32 = rep.*[1];
            rep.*[1] = rep.*[0];
            rep.*[0] = tmp;
            return 1;
        } else if (off_u32 == rep.*[2]) {
            const tmp: u32 = rep.*[2];
            rep.*[2] = rep.*[1];
            rep.*[1] = rep.*[0];
            rep.*[0] = tmp;
            return 2;
        } else if (rep.*[0] > 1 && off_u32 == rep.*[0] - 1) {
            rep.*[2] = rep.*[1];
            rep.*[1] = rep.*[0];
            rep.*[0] = off_u32;
            return 3;
        }
    }
    rep.*[2] = rep.*[1];
    rep.*[1] = rep.*[0];
    rep.*[0] = off_u32;
    return off_u32 + 3;
}

fn encEmitRawLiterals(
    out: *OwnedBytes,
    alloc: std.mem.Allocator,
    lits: []const u8,
): void ! ZstdEncodeError {
    if (lits.len < 32) {
        encAppendU8(out, alloc, @as(u8, @intCast(lits.len << 3)))?;
    } else if (lits.len < 4096) {
        const hdr: u16 = (1 << 2) | @as(u16, @intCast(lits.len << 4));
        encAppendU16LE(out, alloc, hdr)?;
    } else {
        const hdr: u32 = (3 << 2) | @as(u32, @intCast(lits.len << 4));
        encAppendU24LE(out, alloc, hdr)?;
    }
    if (lits.len > 0) {
        out.appendSlice(lits) catch return ZstdEncodeError.OutOfMemory;
    }
}

fn encEmitLiteralsSection(
    out: *OwnedBytes,
    alloc: std.mem.Allocator,
    lits: []const u8,
    use_huffman: bool,
): void ! ZstdEncodeError {
    // Check RLE literals first (all identical bytes, len >= 4)
    if (lits.len >= 4) {
        const b0: u8 = lits[0];
        let all_same: bool = true;
        let i: usize = 1;
        while (i < lits.len) : (i += 1) {
            if (lits[i] != b0) {
                all_same = false;
                break;
            }
        }
        if (all_same) {
            if (lits.len < 32) {
                encAppendU8(out, alloc, 1 | @as(u8, @intCast(lits.len << 3)))?;
            } else if (lits.len < 4096) {
                const hdr: u16 = 1 | (1 << 2) | @as(u16, @intCast(lits.len << 4));
                encAppendU16LE(out, alloc, hdr)?;
            } else {
                const hdr: u32 = 1 | (3 << 2) | @as(u32, @intCast(lits.len << 4));
                encAppendU24LE(out, alloc, hdr)?;
            }
            encAppendU8(out, alloc, b0)?;
            return;
        }
    }

    const raw_hdr_len: usize = if (lits.len < 32) 1 else if (lits.len < 4096) 2 else 3;
    if (use_huffman) {
        const used_huff: bool = tryEncodeHuffmanLiterals(alloc, lits, raw_hdr_len + lits.len, out)?;
        if (used_huff) return;
    }

    encEmitRawLiterals(out, alloc, lits)?;
}

fn encEmitSequencesSection(
    out: *OwnedBytes,
    alloc: std.mem.Allocator,
    seqs: []const EncSeq,
    ll_tbl: EncFseTable,
    of_tbl: EncFseTable,
    ml_tbl: EncFseTable,
): void ! ZstdEncodeError {
    const n: usize = seqs.len;
    if (n == 0) {
        encAppendU8(out, alloc, 0)?;
        return;
    } else if (n < 128) {
        encAppendU8(out, alloc, @as(u8, @intCast(n)))?;
    } else if (n < 0x7F00) {
        encAppendU8(out, alloc, @as(u8, @intCast((n >> 8) + 128)))?;
        encAppendU8(out, alloc, @as(u8, @intCast(n & 0xFF)))?;
    } else {
        encAppendU8(out, alloc, 255)?;
        const rem: usize = n - 0x7F00;
        encAppendU8(out, alloc, @as(u8, @intCast(rem & 0xFF)))?;
        encAppendU8(out, alloc, @as(u8, @intCast((rem >> 8) & 0xFF)))?;
    }

    // Symbol Compression Modes: LL=Predefined(0), OF=Predefined(0), ML=Predefined(0)
    encAppendU8(out, alloc, 0x00)?;

    let bw = RevBitWriter.init(alloc);

    // Encode last sequence (index n - 1)
    const last_seq: EncSeq = seqs[n - 1];
    const last_ll_code: usize = encodeLLCode(last_seq.lit_len);
    const last_ml_code: usize = encodeMLCode(last_seq.match_len);
    const last_of_code: usize = encHighestBitU32(last_seq.raw_offset);

    let ll_st: usize = ll_tbl.firstState(last_ll_code);
    let ml_st: usize = ml_tbl.firstState(last_ml_code);
    let of_st: usize = of_tbl.firstState(last_of_code);

    bw.writeBits(alloc, last_seq.lit_len - ENC_LL_BASE[last_ll_code], @as(usize, ENC_LL_BITS[last_ll_code]))?;
    bw.writeBits(alloc, last_seq.match_len - ENC_ML_BASE[last_ml_code], @as(usize, ENC_ML_BITS[last_ml_code]))?;
    bw.writeBits(alloc, last_seq.raw_offset - (@as(u32, 1) << @as(u5, @intCast(last_of_code))), last_of_code)?;

    // Encode remaining sequences in reverse order (n - 2 down to 0)
    let idx: usize = n - 1;
    while (idx > 0) {
        idx -= 1;
        const sq: EncSeq = seqs[idx];
        const ll_code: usize = encodeLLCode(sq.lit_len);
        const ml_code: usize = encodeMLCode(sq.match_len);
        const of_code: usize = encHighestBitU32(sq.raw_offset);

        const ll_prev: EncFseSlot = ll_tbl.findPrev(ll_code, ll_st);
        const ml_prev: EncFseSlot = ml_tbl.findPrev(ml_code, ml_st);
        const of_prev: EncFseSlot = of_tbl.findPrev(of_code, of_st);

        const ll_bits_val: u32 = @as(u32, @intCast(ll_st - @as(usize, ll_prev.baseline)));
        const ml_bits_val: u32 = @as(u32, @intCast(ml_st - @as(usize, ml_prev.baseline)));
        const of_bits_val: u32 = @as(u32, @intCast(of_st - @as(usize, of_prev.baseline)));

        // Reverse of decoder state update order (LL -> ML -> OF) => write OF -> ML -> LL
        bw.writeBits(alloc, of_bits_val, @as(usize, of_prev.num_bits))?;
        bw.writeBits(alloc, ml_bits_val, @as(usize, ml_prev.num_bits))?;
        bw.writeBits(alloc, ll_bits_val, @as(usize, ll_prev.num_bits))?;

        // Reverse of decoder extra bits order (OF -> ML -> LL) => write LL -> ML -> OF
        bw.writeBits(alloc, sq.lit_len - ENC_LL_BASE[ll_code], @as(usize, ENC_LL_BITS[ll_code]))?;
        bw.writeBits(alloc, sq.match_len - ENC_ML_BASE[ml_code], @as(usize, ENC_ML_BITS[ml_code]))?;
        bw.writeBits(alloc, sq.raw_offset - (@as(u32, 1) << @as(u5, @intCast(of_code))), of_code)?;

        ll_st = @as(usize, ll_prev.state);
        ml_st = @as(usize, ml_prev.state);
        of_st = @as(usize, of_prev.state);
    }

    // Reverse of decoder initial state order (LL -> OF -> ML) => write ML -> OF -> LL
    bw.writeBits(alloc, @as(u32, @intCast(ml_st)), ml_tbl.accuracy_log)?;
    bw.writeBits(alloc, @as(u32, @intCast(of_st)), of_tbl.accuracy_log)?;
    bw.writeBits(alloc, @as(u32, @intCast(ll_st)), ll_tbl.accuracy_log)?;
    bw.finishWithSentinel(alloc)?;

    out.appendSlice(bw.buf.items) catch return ZstdEncodeError.OutOfMemory;
}

/// Pure-CP RFC 8878 Zstandard frame compressor with configurable compression level (`1..=6`)
/// and optional Raw Content or Formatted (`0xEC30A437`) dictionary `dict`.
/// Caller owns returned slice (`alloc.free`).
pub fn zstdCompressWithDict(
    alloc: std.mem.Allocator,
    src: []const u8,
    dict: []const u8,
    level: i32,
    write_checksum: bool,
): []u8 ! ZstdEncodeError {
    const params: EncLevelParams = encParamsForLevel(level);

    // 1. Resolve dictionary (empty, Raw Content, or Formatted 0xEC30A437)
    let dict_id: u32 = 0;
    let dict_content: []const u8 = "";
    let rep_offsets: [3]u32 = [1, 4, 8];

    if (dict.len >= 4 && encReadU32Le(dict, 0) == ZSTD_DICT_MAGIC) {
        const parsed: ZstdParsedDict = zstdParseFormattedDict(dict) catch {
            return ZstdEncodeError.InvalidDictionary;
        };
        dict_id = parsed.dict_id;
        dict_content = parsed.content;
        rep_offsets = parsed.rep_offsets;
    } else if (dict.len > 0) {
        dict_content = dict;
    }

    const dict_tail: []const u8 = if (dict_content.len > ENC_MAX_DICT_WINDOW)
        dict_content[dict_content.len - ENC_MAX_DICT_WINDOW .. dict_content.len]
    else
        dict_content;

    let out = OwnedBytes.init(alloc);

    // 2. Frame Magic Number (0xFD2FB528)
    encAppendU32LE(*out, alloc, ZSTD_DEC_MAGIC)?;

    // 3. Frame Header Descriptor (Single_Segment = 1, optional 4-byte Dict_ID, optional Checksum)
    let fcs_flag: u8 = 0;
    if (src.len < 256) {
        fcs_flag = 0;
    } else if (src.len <= 65791) {
        fcs_flag = 1;
    } else if (src.len <= 0xFFFFFFFF) {
        fcs_flag = 2;
    } else {
        fcs_flag = 3;
    }
    const cksum_bit: u8 = if (write_checksum) 0x04 else 0x00;
    const dict_id_flag: u8 = if (dict_id != 0) 0x03 else 0x00;
    const fhd: u8 = (fcs_flag << 6) | 0x20 | cksum_bit | dict_id_flag;
    encAppendU8(*out, alloc, fhd)?;

    if (dict_id != 0) {
        encAppendU32LE(*out, alloc, dict_id)?;
    }

    if (fcs_flag == 0) {
        encAppendU8(*out, alloc, @as(u8, @intCast(src.len)))?;
    } else if (fcs_flag == 1) {
        encAppendU16LE(*out, alloc, @as(u16, @intCast(src.len - 256)))?;
    } else if (fcs_flag == 2) {
        encAppendU32LE(*out, alloc, @as(u32, @intCast(src.len)))?;
    } else {
        encAppendU64LE(*out, alloc, @as(u64, @intCast(src.len)))?;
    }

    // 4. Empty input fast path
    if (src.len == 0) {
        encEmitBlockHeader(*out, alloc, true, 0, 0)?;
        if (write_checksum) {
            const hash = xxhash64Zstd(src);
            encAppendU32LE(*out, alloc, @as(u32, @truncate(hash & 0xFFFFFFFF)))?;
        }
        return out.toOwnedSlice() catch return ZstdEncodeError.OutOfMemory;
    }

    // 5. Build predefined FSE encoder tables
    let ll_tbl = EncFseTable{};
    let ml_tbl = EncFseTable{};
    let of_tbl = EncFseTable{};
    ll_tbl.build(ENC_PREDEF_LL_DIST[0..], 35, 6);
    ml_tbl.build(ENC_PREDEF_ML_DIST[0..], 52, 6);
    of_tbl.build(ENC_PREDEF_OF_DIST[0..], 28, 5);

    // 6. Allocate dynamically-sized hash table & chain for match finder
    const total_vlen: usize = dict_tail.len + src.len;
    let hash_log: u5 = 15;
    if (total_vlen <= 4096) {
        hash_log = 11;
    } else if (total_vlen <= 16384) {
        hash_log = 13;
    }
    const hash_size: usize = @as(usize, 1) << hash_log;
    let head: []u32 = unsafe { alloc.alloc(u32, hash_size) } catch return ZstdEncodeError.OutOfMemory;
    defer { unsafe { alloc.free(head); } }
    let hi: usize = 0;
    while (hi < hash_size) : (hi += 1) {
        head[hi] = 0;
    }

    let chain_size: usize = 0;
    let chain_mask: usize = 0;
    if (params.max_chain > 1) {
        let cs: usize = 4096;
        while (cs < total_vlen && cs < 131072) {
            cs <<= 1;
        }
        chain_size = cs;
        chain_mask = cs - 1;
    }
    let chain: []u32 = if (chain_size > 0)
        (unsafe { alloc.alloc(u32, chain_size) } catch return ZstdEncodeError.OutOfMemory)
    else
        [];
    defer {
        if (chain.len > 0) { unsafe { alloc.free(chain); } }
    }
    if (chain.len > 0) {
        let ci: usize = 0;
        while (ci < chain.len) : (ci += 1) {
            chain[ci] = 0;
        }
    }

    // Pre-seed match finder with dictionary tail
    if (dict_tail.len >= params.hash_len) {
        let dp: usize = 0;
        const dp_end: usize = dict_tail.len - params.hash_len + 1;
        while (dp < dp_end) : (dp += 1) {
            encInsertPos(dict_tail, src, dp, head, chain, chain_mask, hash_log, params.hash_len);
        }
    }

    // Reusable per-block buffers
    let lits = OwnedBytes.init(alloc);
    let seqs = ManagedVec<EncSeq>.init(alloc);
    let comp_blk = OwnedBytes.init(alloc);

    // 7. Process input in blocks up to ZSTD_MAX_BLOCK_BYTES (128 KiB)
    let src_pos: usize = 0;
    while (src_pos < src.len) {
        let blk_len: usize = src.len - src_pos;
        if (blk_len > ZSTD_MAX_BLOCK_BYTES) {
            blk_len = ZSTD_MAX_BLOCK_BYTES;
        }
        const blk_end: usize = src_pos + blk_len;
        const is_last: bool = (blk_end == src.len);
        const blk_slice: []const u8 = src[src_pos..blk_end];

        // 7a. Fast check for full-block RLE (type = 1)
        if (blk_len >= 4) {
            const b0: u8 = blk_slice[0];
            let all_same: bool = true;
            let k: usize = 1;
            while (k < blk_len) : (k += 1) {
                if (blk_slice[k] != b0) {
                    all_same = false;
                    break;
                }
            }
            if (all_same) {
                encEmitBlockHeader(*out, alloc, is_last, 1, blk_len)?;
                encAppendU8(*out, alloc, b0)?;
                // Still index a few positions if more blocks follow
                if (!is_last && blk_len >= params.hash_len) {
                    let ip: usize = dict_tail.len + src_pos;
                    const ip_limit: usize = dict_tail.len + blk_end - params.hash_len + 1;
                    let step_cnt: usize = 0;
                    while (ip < ip_limit && step_cnt < 16) : (step_cnt += 1) {
                        encInsertPos(dict_tail, src, ip, head, chain, chain_mask, hash_log, params.hash_len);
                        ip += 1;
                    }
                }
                src_pos = blk_end;
                continue;
            }
        }

        // 7b. Tiny block without dict -> Raw_Block
        if (blk_len < params.min_match && dict_tail.len == 0) {
            encEmitBlockHeader(*out, alloc, is_last, 0, blk_len)?;
            out.appendSlice(blk_slice) catch return ZstdEncodeError.OutOfMemory;
            src_pos = blk_end;
            continue;
        }

        // 7c. LZ77 parse into literals + sequences
        const saved_rep: [3]u32 = rep_offsets;
        lits.clearRetainingCapacity();
        seqs.clearRetainingCapacity();
        comp_blk.clearRetainingCapacity();

        const blk_end_vpos: usize = dict_tail.len + blk_end;
        let cur: usize = src_pos;
        let anchor: usize = src_pos;

        while (cur < blk_end) {
            const cur_vpos: usize = dict_tail.len + cur;
            const has_lits: bool = (cur > anchor);
            let best: MatchCandidate = encFindBestMatch(
                dict_tail,
                src,
                cur_vpos,
                blk_end_vpos,
                head,
                chain,
                chain_mask,
                hash_log,
                params,
                rep_offsets,
                has_lits,
            );

            if (cur_vpos + params.hash_len <= blk_end_vpos) {
                encInsertPos(dict_tail, src, cur_vpos, head, chain, chain_mask, hash_log, params.hash_len);
            }

            if (best.len >= params.min_match) {
                // Lazy matching for levels 4..=6
                let lazy_step: usize = 0;
                while (lazy_step < params.lazy_depth && cur + 1 < blk_end) : (lazy_step += 1) {
                    const next_vpos: usize = dict_tail.len + cur + 1;
                    const next_m: MatchCandidate = encFindBestMatch(
                        dict_tail,
                        src,
                        next_vpos,
                        blk_end_vpos,
                        head,
                        chain,
                        chain_mask,
                        hash_log,
                        params,
                        rep_offsets,
                        true,
                    );
                    if (next_vpos + params.hash_len <= blk_end_vpos) {
                        encInsertPos(dict_tail, src, next_vpos, head, chain, chain_mask, hash_log, params.hash_len);
                    }
                    if (next_m.len > best.len + 1) {
                        cur += 1;
                        best = next_m;
                    } else {
                        break;
                    }
                }

                const lit_len_usize: usize = cur - anchor;
                if (lit_len_usize > 0) {
                    lits.appendSlice(src[anchor..cur]) catch return ZstdEncodeError.OutOfMemory;
                }
                const lit_len_u32: u32 = @as(u32, @intCast(lit_len_usize));
                const raw_off: u32 = encEncodeOffsetAndUpdateRep(best.offset, lit_len_u32, *rep_offsets);

                seqs.push(EncSeq{
                    lit_len: lit_len_u32,
                    match_len: @as(u32, @intCast(best.len)),
                    raw_offset: raw_off,
                }) catch return ZstdEncodeError.OutOfMemory;

                // Index skipped match positions for better subsequent matches (levels >= 2)
                if (params.max_chain > 1) {
                    let s_i: usize = 1;
                    const max_idx_step: usize = if (best.len > 64) 32 else best.len;
                    while (s_i < max_idx_step) : (s_i += 1) {
                        const vp: usize = dict_tail.len + cur + s_i;
                        if (vp + params.hash_len <= blk_end_vpos) {
                            encInsertPos(dict_tail, src, vp, head, chain, chain_mask, hash_log, params.hash_len);
                        }
                    }
                }

                cur += best.len;
                anchor = cur;
            } else {
                cur += params.miss_step;
                if (cur > blk_end) cur = blk_end;
            }
        }

        // Append trailing literals
        if (anchor < blk_end) {
            lits.appendSlice(src[anchor..blk_end]) catch return ZstdEncodeError.OutOfMemory;
        }

        // 7d. Emit Compressed_Block if smaller than Raw_Block, else fall back to Raw_Block
        if (seqs.items.len > 0 || (params.use_huffman && lits.items.len >= 32)) {
            encEmitLiteralsSection(*comp_blk, alloc, lits.items, params.use_huffman)?;
            encEmitSequencesSection(*comp_blk, alloc, seqs.items, ll_tbl, of_tbl, ml_tbl)?;
        }

        if (comp_blk.items.len > 0 && comp_blk.items.len < blk_len) {
            encEmitBlockHeader(*out, alloc, is_last, 2, comp_blk.items.len)?;
            out.appendSlice(comp_blk.items) catch return ZstdEncodeError.OutOfMemory;
        } else {
            // Raw_Block does not modify repeat offsets in RFC 8878 decoder
            rep_offsets = saved_rep;
            encEmitBlockHeader(*out, alloc, is_last, 0, blk_len)?;
            out.appendSlice(blk_slice) catch return ZstdEncodeError.OutOfMemory;
        }

        src_pos = blk_end;
    }

    // 8. Optional 32-bit XXH64 Content Checksum
    if (write_checksum) {
        const hash = xxhash64Zstd(src);
        encAppendU32LE(*out, alloc, @as(u32, @truncate(hash & 0xFFFFFFFF)))?;
    }

    return out.toOwnedSlice() catch return ZstdEncodeError.OutOfMemory;
}

/// Pure-CP RFC 8878 Zstandard frame compressor with configurable compression level (`1..=6`, clamped).
/// Level 1 = fast single-probe hash; Level 3 = balanced default; Level 6 = deep hash-chain + lazy match + Huffman.
/// Caller owns returned slice (`alloc.free`).
pub fn zstdCompressWithLevel(
    alloc: std.mem.Allocator,
    src: []const u8,
    level: i32,
    write_checksum: bool,
): []u8 ! ZstdEncodeError {
    const empty_dict: []const u8 = "";
    return zstdCompressWithDict(alloc, src, empty_dict, level, write_checksum);
}

/// Pure-CP RFC 8878 Zstandard frame compressor (default level 3 + optional XXH64 checksum).
/// 100% backward-compatible with the previous `zstdCompress` signature.
/// Caller owns returned slice (`allocator.free`).
pub fn zstdCompress(
    allocator: std.mem.Allocator,
    input: []const u8,
    write_checksum: bool,
): []u8 ! ZstdEncodeError {
    return zstdCompressWithLevel(allocator, input, ZSTD_DEFAULT_CLEVEL, write_checksum);
}
