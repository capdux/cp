// RFC 7932 Brotli Decompressor matching brotli.js `dec/decode.js`.

const std = @import("std");
import { BrotliInput, BrotliOutput, BrotliDynamicOutput, BrotliJsError } from "./streams.cp";
import { SliceBitReader } from "./bit_reader.cp";
import {
    kBlockLengthPrefixCode,
    kInsertLengthPrefixCode,
    kCopyLengthPrefixCode,
    kInsertRangeLut,
    kCopyRangeLut,
} from "./prefix.cp";
import {
    HuffmanCode,
    HuffmanTreeGroup,
    HUFFMAN_MAX_TABLE_SIZE,
    HUFFMAN_TABLE_BITS,
    buildHuffmanTable,
} from "./huffman.cp";
import { computeLiteralContext, computeDistanceContext } from "./context.cp";
import {
    MIN_DICTIONARY_WORD_LENGTH,
    MAX_DICTIONARY_WORD_LENGTH,
    NUM_TRANSFORMS,
    transformDictionaryWord,
    getDictionaryWord,
    dictionarySizeBits,
} from "./transform.cp";

pub const kDefaultCodeLength: u8 = 8;
pub const kCodeLengthRepeatCode: usize = 16;
pub const kCodeLengthCodes: usize = 18;
pub const kNumLiteralCodes: usize = 256;
pub const kNumInsertAndCopyCodes: usize = 704;
pub const kNumBlockLengthCodes: usize = 26;
pub const kLiteralContextBits: usize = 6;
pub const kDistanceContextBits: usize = 2;
pub const kNumDistanceShortCodes: usize = 16;

pub const kCodeLengthCodeOrder: [18]u8 = [
    1, 2, 3, 4, 0, 5, 17, 6, 16, 7, 8, 9, 10, 11, 12, 13, 14, 15,
];

pub const kDistanceShortCodeIndexOffset: [16]u8 = [
    3, 2, 1, 0, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2,
];

pub const kDistanceShortCodeValueOffset: [16]i8 = [
    0, 0, 0, 0, -1, 1, -2, 2, -3, 3, -1, 1, -2, 2, -3, 3,
];

const kFixedCodeLengthTableBits: [16]u8 = [
    2, 2, 2, 3, 2, 2, 2, 4, 2, 2, 2, 3, 2, 2, 2, 4,
];
const kFixedCodeLengthTableValues: [16]u8 = [
    0, 4, 3, 2, 0, 4, 3, 1, 0, 4, 3, 2, 0, 4, 3, 5,
];

pub fn decodeWindowBits(br: *SliceBitReader): u8 ! BrotliJsError {
    if ((try br.readBits(1)) == 0) return 16;
    const n = try br.readBits(3);
    if (n != 0) return @intCast(17 + n);
    const m = try br.readBits(3);
    if (m != 0) return @intCast(8 + m);
    return 17;
}

pub fn decodeVarLenUint8(br: *SliceBitReader): u32 ! BrotliJsError {
    if ((try br.readBits(1)) != 0) {
        const nbits = try br.readBits(3);
        if (nbits == 0) return 1;
        return (try br.readBits(@intCast(nbits))) + (@as(u32, 1) << @as(u5, @intCast(nbits)));
    }
    return 0;
}

pub struct MetaBlockHeader {
    meta_block_length: usize = 0,
    input_end: bool = false,
    is_uncompressed: bool = false,
    is_metadata: bool = false,
}

pub fn decodeMetaBlockLength(br: *SliceBitReader): MetaBlockHeader ! BrotliJsError {
    let out = MetaBlockHeader{};
    out.input_end = (try br.readBits(1)) != 0;
    if (out.input_end and (try br.readBits(1)) != 0) {
        return out;
    }
    const size_nibbles = (try br.readBits(2)) + 4;
    if (size_nibbles == 7) {
        out.is_metadata = true;
        if ((try br.readBits(1)) != 0) return BrotliJsError.InvalidMetaBlock;
        const size_bytes = try br.readBits(2);
        if (size_bytes == 0) return out;
        let len: usize = 0;
        let i: u32 = 0;
        while (i < size_bytes) {
            const next_byte = try br.readBits(8);
            if (i + 1 == size_bytes and size_bytes > 1 and next_byte == 0) {
                return BrotliJsError.InvalidMetaBlock;
            }
            len |= @as(usize, next_byte) << @as(u6, @intCast(i * 8));
            i += 1;
        }
        out.meta_block_length = len + 1;
        return out;
    }

    let len: usize = 0;
    let i: u32 = 0;
    while (i < size_nibbles) {
        const next_nibble = try br.readBits(4);
        if (i + 1 == size_nibbles and size_nibbles > 4 and next_nibble == 0) {
            return BrotliJsError.InvalidMetaBlock;
        }
        len |= @as(usize, next_nibble) << @as(u6, @intCast(i * 4));
        i += 1;
    }
    out.meta_block_length = len + 1;
    if (!out.input_end) {
        out.is_uncompressed = (try br.readBits(1)) != 0;
    }
    return out;
}

pub fn readSymbol(table: []const HuffmanCode, table_offset: usize, br: *SliceBitReader): u16 ! BrotliJsError {
    let idx = table_offset + @as(usize, br.peekBits(HUFFMAN_TABLE_BITS));
    let nbits: i32 = @as(i32, table[idx].bits) - @as(i32, HUFFMAN_TABLE_BITS);
    if (nbits > 0) {
        try br.dropBits(HUFFMAN_TABLE_BITS);
        idx += @as(usize, table[idx].value);
        idx += @as(usize, br.peekBits(@intCast(nbits)));
    }
    try br.dropBits(@as(u32, table[idx].bits));
    return table[idx].value;
}

pub fn readHuffmanCodeLengths(
    code_length_code_lengths: *const [kCodeLengthCodes]u8,
    num_symbols: usize,
    code_lengths: []u8,
    br: *SliceBitReader,
): void ! BrotliJsError {
    let table: [32]HuffmanCode = undefined;
    const tsize = buildHuffmanTable(&table, 0, 5, code_length_code_lengths, kCodeLengthCodes);
    if (tsize == 0) return BrotliJsError.InvalidCodeLengths;

    let symbol: usize = 0;
    let prev_code_len: u8 = kDefaultCodeLength;
    let repeat: usize = 0;
    let repeat_code_len: u8 = 0;
    let space: i32 = 32768;

    while (symbol < num_symbols and space > 0) {
        const p = @as(usize, br.peekBits(5));
        try br.dropBits(@as(u32, table[p].bits));
        const code_len: u8 = @intCast(table[p].value);
        if (code_len < kCodeLengthRepeatCode) {
            repeat = 0;
            code_lengths[symbol] = code_len;
            symbol += 1;
            if (code_len != 0) {
                prev_code_len = code_len;
                space -= @as(i32, 32768) >> @as(u5, @intCast(code_len));
            }
        } else {
            const extra_bits: u5 = @intCast(code_len - 14);
            let new_len: u8 = 0;
            if (code_len == kCodeLengthRepeatCode) new_len = prev_code_len;
            if (repeat_code_len != new_len) {
                repeat = 0;
                repeat_code_len = new_len;
            }
            const old_repeat = repeat;
            if (repeat > 0) {
                repeat -= 2;
                repeat <<= extra_bits;
            }
            repeat += @as(usize, try br.readBits(extra_bits)) + 3;
            const repeat_delta = repeat - old_repeat;
            if (symbol + repeat_delta > num_symbols) return BrotliJsError.InvalidCodeLengths;
            let k: usize = 0;
            while (k < repeat_delta) {
                code_lengths[symbol] = repeat_code_len;
                symbol += 1;
                k += 1;
            }
            if (repeat_code_len != 0) {
                space -= @as(i32, @intCast(repeat_delta)) << @as(u5, @intCast(15 - repeat_code_len));
            }
        }
    }
    if (space != 0) return BrotliJsError.InvalidCodeLengths;
    while (symbol < num_symbols) {
        code_lengths[symbol] = 0;
        symbol += 1;
    }
}

pub fn readHuffmanCode(
    alphabet_size: usize,
    tables: []HuffmanCode,
    table_offset: usize,
    br: *SliceBitReader,
): usize ! BrotliJsError {
    let code_lengths: [704]u8 = [0; 704];
    if (alphabet_size > code_lengths.len) return BrotliJsError.InvalidHuffmanTable;

    const simple_code_or_skip = try br.readBits(2);
    if (simple_code_or_skip == 1) {
        let max_bits_counter = alphabet_size - 1;
        let max_bits: u5 = 0;
        while (max_bits_counter > 0) {
            max_bits_counter >>= 1;
            max_bits += 1;
        }
        let symbols: [4]usize = [0, 0, 0, 0];
        const num_symbols = (try br.readBits(2)) + 1;
        let i: usize = 0;
        while (i < num_symbols) {
            symbols[i] = @as(usize, try br.readBits(max_bits)) % alphabet_size;
            code_lengths[symbols[i]] = 2;
            i += 1;
        }
        code_lengths[symbols[0]] = 1;
        if (num_symbols == 1) {
            code_lengths[symbols[0]] = 1;
        } else if (num_symbols == 2) {
            if (symbols[0] == symbols[1]) return BrotliJsError.InvalidHuffmanTable;
            code_lengths[symbols[1]] = 1;
        } else if (num_symbols == 3) {
            if (symbols[0] == symbols[1] or symbols[0] == symbols[2] or symbols[1] == symbols[2]) {
                return BrotliJsError.InvalidHuffmanTable;
            }
        } else if (num_symbols == 4) {
            if (symbols[0] == symbols[1] or symbols[0] == symbols[2] or symbols[0] == symbols[3] or
                symbols[1] == symbols[2] or symbols[1] == symbols[3] or symbols[2] == symbols[3])
            {
                return BrotliJsError.InvalidHuffmanTable;
            }
            if ((try br.readBits(1)) != 0) {
                code_lengths[symbols[2]] = 3;
                code_lengths[symbols[3]] = 3;
            } else {
                code_lengths[symbols[0]] = 2;
            }
        }
    } else {
        let cl_code_lengths: [kCodeLengthCodes]u8 = [0; kCodeLengthCodes];
        let space: i32 = 32;
        let num_codes: usize = 0;
        let i: usize = @as(usize, simple_code_or_skip);
        while (i < kCodeLengthCodes and space > 0) {
            const code_len_idx = @as(usize, kCodeLengthCodeOrder[i]);
            const p = @as(usize, br.peekBits(4));
            try br.dropBits(@as(u32, kFixedCodeLengthTableBits[p]));
            const v = kFixedCodeLengthTableValues[p];
            cl_code_lengths[code_len_idx] = v;
            if (v != 0) {
                space -= @as(i32, 32) >> @as(u5, @intCast(v));
                num_codes += 1;
            }
            i += 1;
        }
        if (num_codes != 1 and space != 0) return BrotliJsError.InvalidCodeLengths;
        try readHuffmanCodeLengths(&cl_code_lengths, alphabet_size, &code_lengths, br);
    }

    const table_size = buildHuffmanTable(tables, table_offset, HUFFMAN_TABLE_BITS, &code_lengths, alphabet_size);
    if (table_size == 0) return BrotliJsError.InvalidHuffmanTable;
    return table_size;
}

pub fn readBlockLength(table: []const HuffmanCode, table_offset: usize, br: *SliceBitReader): u32 ! BrotliJsError {
    const code = try readSymbol(table, table_offset, br);
    if (code >= kBlockLengthPrefixCode.len) return BrotliJsError.InvalidMetaBlock;
    const range = kBlockLengthPrefixCode[code];
    const extra = if (range.nbits > 0) try br.readBits(@intCast(range.nbits)) else 0;
    return range.offset + extra;
}

pub fn inverseMoveToFrontTransform(v: []u8) {
    let mtf: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        mtf[i] = @intCast(i);
        i += 1;
    }
    i = 0;
    while (i < v.len) {
        const index = @as(usize, v[i]);
        const value = mtf[index];
        v[i] = value;
        let j = index;
        while (j > 0) {
            mtf[j] = mtf[j - 1];
            j -= 1;
        }
        mtf[0] = value;
        i += 1;
    }
}

pub fn decodeContextMap(
    alloc: std.mem.Allocator,
    context_map_size: usize,
    br: *SliceBitReader,
): (struct { num_trees: usize, map: []u8 }) ! BrotliJsError {
    const num_trees: usize = @as(usize, try decodeVarLenUint8(br)) + 1;
    let map = unsafe { alloc.alloc(u8, context_map_size) } catch return BrotliJsError.OutOfMemory;
    errdefer { unsafe { alloc.free(map); } }

    if (num_trees <= 1) {
        @memset(map, 0);
        return .{ .num_trees = num_trees, .map = map };
    }

    const use_rle = (try br.readBits(1)) != 0;
    const max_rle_prefix: u32 = if (use_rle) (try br.readBits(4)) + 1 else 0;

    let table: [HUFFMAN_MAX_TABLE_SIZE]HuffmanCode = undefined;
    * = try readHuffmanCode(num_trees + @as(usize, max_rle_prefix), &table, 0, br);

    let i: usize = 0;
    while (i < context_map_size) {
        const code = @as(usize, try readSymbol(&table, 0, br));
        if (code == 0) {
            map[i] = 0;
            i += 1;
        } else if (code <= @as(usize, max_rle_prefix)) {
            const reps = (@as(usize, 1) << @as(u5, @intCast(code))) + @as(usize, try br.readBits(@intCast(code)));
            let r: usize = 0;
            while (r < reps) {
                if (i >= context_map_size) return BrotliJsError.InvalidContextMap;
                map[i] = 0;
                i += 1;
                r += 1;
            }
        } else {
            map[i] = @intCast(code - @as(usize, max_rle_prefix));
            i += 1;
        }
    }

    if ((try br.readBits(1)) != 0) {
        inverseMoveToFrontTransform(map);
    }

    return .{ .num_trees = num_trees, .map = map };
}

pub fn translateShortCodes(code: usize, ringbuffer: *const [4]i32, index: usize): i32 {
    if (code < kNumDistanceShortCodes) {
        const idx = (index +% @as(usize, kDistanceShortCodeIndexOffset[code])) & 3;
        return ringbuffer[idx] + @as(i32, kDistanceShortCodeValueOffset[code]);
    }
    return @as(i32, @intCast(code)) - @as(i32, kNumDistanceShortCodes) + 1;
}

fn decodeBlockType(
    max_block_type: usize,
    trees: []const HuffmanCode,
    tree_type: usize,
    block_types: *[6]usize,
    ringbuffers: *[6]usize,
    indexes: *[3]usize,
    br: *SliceBitReader,
): void ! BrotliJsError {
    const rb_base = tree_type * 2;
    const bt = try readSymbol(trees, tree_type * HUFFMAN_MAX_TABLE_SIZE, br);
    let block_type: usize = 0;
    if (bt == 0) {
        block_type = ringbuffers[rb_base + (indexes[tree_type] & 1)];
    } else if (bt == 1) {
        block_type = ringbuffers[rb_base + ((indexes[tree_type] -% 1) & 1)] + 1;
    } else {
        block_type = @as(usize, bt) - 2;
    }
    if (block_type >= max_block_type) block_type -= max_block_type;
    block_types[tree_type] = block_type;
    ringbuffers[rb_base + (indexes[tree_type] & 1)] = block_type;
    indexes[tree_type] += 1;
}

/// Computes the exact decompressed size of a single-metablock Brotli stream if known, or scans headers.
pub fn brotliDecompressedSize(input: []const u8): usize ! BrotliJsError {
    if (input.len == 0) return 0;
    let br = SliceBitReader.init(input);
    * = try decodeWindowBits(&br);
    const hdr = try decodeMetaBlockLength(&br);
    return hdr.meta_block_length;
}

/// Decompresses a complete RFC 7932 Brotli buffer into a freshly allocated slice.
pub fn decompress(alloc: std.mem.Allocator, input: []const u8, out_size_hint: usize?): ([]u8) ! BrotliJsError {
    if (input.len == 0) return BrotliJsError.UnexpectedEof;

    let br = SliceBitReader.init(input);
    const window_bits = try decodeWindowBits(&br);
    const max_backward_distance: usize = (@as(usize, 1) << @as(u5, @intCast(window_bits))) - 16;

    let out = BrotliDynamicOutput.init(alloc);
    errdefer out.deinit();
    if (hint := out_size_hint) {
        out.list.ensureTotalCapacity(alloc, hint) catch return BrotliJsError.OutOfMemory;
    }

    let dist_rb: [4]i32 = [16, 15, 11, 4];
    let dist_rb_idx: usize = 0;
    let input_end = false;

    while (!input_end) {
        const hdr = try decodeMetaBlockLength(&br);
        input_end = hdr.input_end;

        if (hdr.is_metadata) {
            try br.alignToByte();
            if (hdr.meta_block_length > 0) {
                let skip = unsafe { alloc.alloc(u8, hdr.meta_block_length) } catch return BrotliJsError.OutOfMemory;
                defer { unsafe { alloc.free(skip); } }
                try br.copyBytes(skip);
            }
            continue;
        }

        if (hdr.meta_block_length == 0) {
            if (input_end) break;
            continue;
        }

        if (hdr.is_uncompressed) {
            const old_len = out.list.items.len;
            out.list.resize(alloc, old_len + hdr.meta_block_length) catch return BrotliJsError.OutOfMemory;
            try br.copyBytes(out.list.items[old_len .. old_len + hdr.meta_block_length]);
            continue;
        }

        // Compressed metablock: decode block types and block lengths
        let num_block_types: [3]usize = [1, 1, 1];
        let block_length: [3]u32 = [1 << 28, 1 << 28, 1 << 28];
        let block_type: [6]usize = [0, 0, 0, 0, 0, 0];
        let block_type_rb: [6]usize = [0, 1, 0, 1, 0, 1];
        let block_type_rb_idx: [3]usize = [0, 0, 0];

        let block_type_trees = unsafe { alloc.alloc(HuffmanCode, 3 * HUFFMAN_MAX_TABLE_SIZE) } catch return BrotliJsError.OutOfMemory;
        defer { unsafe { alloc.free(block_type_trees); } }
        let block_len_trees = unsafe { alloc.alloc(HuffmanCode, 3 * HUFFMAN_MAX_TABLE_SIZE) } catch return BrotliJsError.OutOfMemory;
        defer { unsafe { alloc.free(block_len_trees); } }

        let t: usize = 0;
        while (t < 3) {
            num_block_types[t] = @as(usize, try decodeVarLenUint8(&br)) + 1;
            if (num_block_types[t] >= 2) {
                * = try readHuffmanCode(num_block_types[t] + 2, block_type_trees, t * HUFFMAN_MAX_TABLE_SIZE, &br);
                * = try readHuffmanCode(kNumBlockLengthCodes, block_len_trees, t * HUFFMAN_MAX_TABLE_SIZE, &br);
                block_length[t] = try readBlockLength(block_len_trees, t * HUFFMAN_MAX_TABLE_SIZE, &br);
                block_type_rb_idx[t] = 1;
            }
            t += 1;
        }

        const distance_postfix_bits: u5 = @intCast(try br.readBits(2));
        const num_direct_distance_codes: usize = kNumDistanceShortCodes + (@as(usize, try br.readBits(4)) << distance_postfix_bits);
        const distance_postfix_mask: usize = (@as(usize, 1) << distance_postfix_bits) - 1;
        const num_distance_codes: usize = num_direct_distance_codes + (@as(usize, 48) << distance_postfix_bits);

        let context_modes = unsafe { alloc.alloc(u8, num_block_types[0]) } catch return BrotliJsError.OutOfMemory;
        defer { unsafe { alloc.free(context_modes); } }
        let cm_i: usize = 0;
        while (cm_i < num_block_types[0]) {
            context_modes[cm_i] = @intCast(try br.readBits(2));
            cm_i += 1;
        }

        const lit_cmap = try decodeContextMap(alloc, num_block_types[0] << kLiteralContextBits, &br);
        defer { unsafe { alloc.free(lit_cmap.map); } }
        const dist_cmap = try decodeContextMap(alloc, num_block_types[2] << kDistanceContextBits, &br);
        defer { unsafe { alloc.free(dist_cmap.map); } }

        let lit_group = try HuffmanTreeGroup.init(alloc, kNumLiteralCodes, lit_cmap.num_trees);
        defer lit_group.deinit();
        let cmd_group = try HuffmanTreeGroup.init(alloc, kNumInsertAndCopyCodes, num_block_types[1]);
        defer cmd_group.deinit();
        let dist_group = try HuffmanTreeGroup.init(alloc, num_distance_codes, dist_cmap.num_trees);
        defer dist_group.deinit();

        try decodeHuffmanTreeGroup(&lit_group, &br);
        try decodeHuffmanTreeGroup(&cmd_group, &br);
        try decodeHuffmanTreeGroup(&dist_group, &br);

        let meta_remaining = hdr.meta_block_length;
        let lit_context_offset: usize = 0;
        let dist_context_offset: usize = 0;
        let context_mode: u8 = context_modes[0];

        while (meta_remaining > 0) {
            if (block_length[1] == 0) {
                try decodeBlockType(num_block_types[1], block_type_trees, 1, &block_type, &block_type_rb, &block_type_rb_idx, &br);
                block_length[1] = try readBlockLength(block_len_trees, HUFFMAN_MAX_TABLE_SIZE, &br);
            }
            block_length[1] -= 1;

            const cmd_code = @as(usize, try readSymbol(cmd_group.codes, cmd_group.htrees[block_type[1]], &br));
            let range_idx = cmd_code >> 6;
            let distance_code: i32 = -1;
            if (range_idx >= 2) {
                range_idx -= 2;
            } else {
                distance_code = 0;
            }
            const insert_code = @as(usize, kInsertRangeLut[range_idx]) + ((cmd_code >> 3) & 7);
            const copy_code = @as(usize, kCopyRangeLut[range_idx]) + (cmd_code & 7);

            const ins_range = kInsertLengthPrefixCode[insert_code];
            const insert_length: usize = @as(usize, ins_range.offset) +
                (if (ins_range.nbits > 0) @as(usize, try br.readBits(@intCast(ins_range.nbits))) else 0);
            const cpy_range = kCopyLengthPrefixCode[copy_code];
            const copy_length: usize = @as(usize, cpy_range.offset) +
                (if (cpy_range.nbits > 0) @as(usize, try br.readBits(@intCast(cpy_range.nbits))) else 0);

            // Emit literals
            let lit_i: usize = 0;
            while (lit_i < insert_length) {
                if (block_length[0] == 0) {
                    try decodeBlockType(num_block_types[0], block_type_trees, 0, &block_type, &block_type_rb, &block_type_rb_idx, &br);
                    block_length[0] = try readBlockLength(block_len_trees, 0, &br);
                    context_mode = context_modes[block_type[0]];
                    lit_context_offset = block_type[0] << kLiteralContextBits;
                }
                block_length[0] -= 1;

                const cur_len = out.list.items.len;
                const prev1: u8 = if (cur_len >= 1) out.list.items[cur_len - 1] else 0;
                const prev2: u8 = if (cur_len >= 2) out.list.items[cur_len - 2] else 0;
                const ctx = @as(usize, computeLiteralContext(context_mode, prev1, prev2));
                const lit_tree_idx = @as(usize, lit_cmap.map[lit_context_offset + ctx]);
                const lit_byte: u8 = @intCast(try readSymbol(lit_group.codes, lit_group.htrees[lit_tree_idx], &br));
                out.list.append(alloc, lit_byte) catch return BrotliJsError.OutOfMemory;
                lit_i += 1;
            }

            if (insert_length > meta_remaining) return BrotliJsError.InvalidMetaBlock;
            meta_remaining -= insert_length;
            if (meta_remaining == 0) break;

            // Decode distance
            if (distance_code < 0) {
                if (block_length[2] == 0) {
                    try decodeBlockType(num_block_types[2], block_type_trees, 2, &block_type, &block_type_rb, &block_type_rb_idx, &br);
                    block_length[2] = try readBlockLength(block_len_trees, 2 * HUFFMAN_MAX_TABLE_SIZE, &br);
                    dist_context_offset = block_type[2] << kDistanceContextBits;
                }
                block_length[2] -= 1;
                const dctx = @as(usize, computeDistanceContext(copy_length));
                const dist_tree_idx = @as(usize, dist_cmap.map[dist_context_offset + dctx]);
                const raw_dcode = @as(usize, try readSymbol(dist_group.codes, dist_group.htrees[dist_tree_idx], &br));
                if (raw_dcode < num_direct_distance_codes) {
                    distance_code = @intCast(raw_dcode);
                } else {
                    const ndistbits: u5 = @intCast(1 + ((raw_dcode - num_direct_distance_codes) >> (@as(u5, distance_postfix_bits) + 1)));
                    const hcode = (raw_dcode - num_direct_distance_codes) >> distance_postfix_bits;
                    const lcode = (raw_dcode - num_direct_distance_codes) & distance_postfix_mask;
                    const offset_d = ((2 + (hcode & 1)) << ndistbits) - 4;
                    const extra_d = @as(usize, try br.readBits(ndistbits));
                    distance_code = @intCast(((offset_d + extra_d) << distance_postfix_bits) + lcode + num_direct_distance_codes);
                }
            }

            const dist_val = translateShortCodes(@intCast(distance_code), &dist_rb, dist_rb_idx);
            if (dist_val <= 0) return BrotliJsError.InvalidDistance;
            const distance: usize = @intCast(dist_val);

            const max_dist = @min(out.list.items.len, max_backward_distance);
            if (distance > max_dist) {
                // Static dictionary lookup + word transform
                if (copy_length < MIN_DICTIONARY_WORD_LENGTH or copy_length > MAX_DICTIONARY_WORD_LENGTH) {
                    return BrotliJsError.InvalidDistance;
                }
                const word_id = distance - max_dist - 1;
                const shift: u5 = @intCast(dictionarySizeBits(copy_length));
                const mask: usize = (@as(usize, 1) << shift) - 1;
                const word_idx = word_id & mask;
                const transform_idx = word_id >> shift;
                if (transform_idx >= NUM_TRANSFORMS) return BrotliJsError.InvalidTransform;
                const word = getDictionaryWord(copy_length, word_idx);
                let tmp_buf: [64]u8 = undefined;
                const written = transformDictionaryWord(&tmp_buf, 0, word, copy_length, transform_idx);
                if (written > meta_remaining) return BrotliJsError.InvalidMetaBlock;
                out.list.appendSlice(alloc, tmp_buf[0..written]) catch return BrotliJsError.OutOfMemory;
                meta_remaining -= written;
            } else {
                if (distance_code > 0) {
                    dist_rb[dist_rb_idx & 3] = @intCast(distance);
                    dist_rb_idx += 1;
                }
                if (copy_length > meta_remaining) return BrotliJsError.InvalidMetaBlock;
                let c: usize = 0;
                while (c < copy_length) {
                    const b = out.list.items[out.list.items.len - distance];
                    out.list.append(alloc, b) catch return BrotliJsError.OutOfMemory;
                    c += 1;
                }
                meta_remaining -= copy_length;
            }
        }
    }

    return out.toOwnedSlice();
}

fn decodeHuffmanTreeGroup(group: *HuffmanTreeGroup, br: *SliceBitReader): void ! BrotliJsError {
    let next: usize = 0;
    let i: usize = 0;
    while (i < group.num_htrees) {
        group.htrees[i] = next;
        const size = try readHuffmanCode(group.alphabet_size, group.codes, next, br);
        next += size;
        i += 1;
    }
}

/// Decompresses into a caller-supplied `BrotliOutput` buffer matching brotli.js `BrotliDecompressBuffer`.
pub fn brotliDecompressBuffer(alloc: std.mem.Allocator, input: []const u8, output: *BrotliOutput): usize ! BrotliJsError {
    const decoded = try decompress(alloc, input, output.buffer.len);
    defer { unsafe { alloc.free(decoded); } }
    return output.write(decoded, decoded.len);
}
