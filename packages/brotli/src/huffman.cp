// Canonical Huffman table builder matching brotli.js `dec/huffman.js` (RFC 7932 Section 3).

const std = @import("std");
import { BrotliJsError } from "./streams.cp";

pub const HUFFMAN_MAX_TABLE_SIZE: usize = 1080;
pub const HUFFMAN_MAX_CODE_LENGTH: usize = 15;
pub const HUFFMAN_TABLE_BITS: u5 = 8;

pub struct HuffmanCode {
    bits: u8 = 0,
    value: u16 = 0,
}

pub struct HuffmanTreeGroup {
    alloc: std.mem.Allocator,
    alphabet_size: usize = 0,
    num_htrees: usize = 0,
    codes: []HuffmanCode = &.{},
    htrees: []usize = &.{},

    pub static fn init(alloc: std.mem.Allocator, alphabet_size: usize, num_htrees: usize): HuffmanTreeGroup ! BrotliJsError {
        let codes = unsafe { alloc.alloc(HuffmanCode, num_htrees * HUFFMAN_MAX_TABLE_SIZE) } catch return BrotliJsError.OutOfMemory;
        errdefer { unsafe { alloc.free(codes); } }
        let htrees = unsafe { alloc.alloc(usize, num_htrees) } catch return BrotliJsError.OutOfMemory;
        @memset(htrees, 0);
        return HuffmanTreeGroup{
            .alloc = alloc,
            .alphabet_size = alphabet_size,
            .num_htrees = num_htrees,
            .codes = codes,
            .htrees = htrees,
        };
    }

    pub fn deinit(*_) {
        if (_.codes.len > 0) unsafe { _.alloc.free(_.codes); }
        if (_.htrees.len > 0) unsafe { _.alloc.free(_.htrees); }
        _.codes = &.{};
        _.htrees = &.{};
    }
}

/// Returns reverse(reverse(key, len) + 1, len).
pub fn getNextKey(key: usize, len: u5): usize {
    let step: usize = @as(usize, 1) << (len - 1);
    while ((key & step) != 0) {
        step >>= 1;
    }
    return (key & (step - 1)) + step;
}

/// Replicates `code` across `table[i], table[i + step], ..., table[i + end - step]`.
pub fn replicateValue(table: []HuffmanCode, base: usize, step: usize, end: usize, code: HuffmanCode) {
    let idx = end;
    while (idx > 0) {
        idx -= step;
        table[base + idx] = code;
    }
}

/// Computes the bit-width of the next 2nd-level subtable.
pub fn nextTableBitSize(count: *const [HUFFMAN_MAX_CODE_LENGTH + 1]u16, len_in: usize, root_bits: usize): usize {
    let len = len_in;
    let left: i32 = @as(i32, 1) << @as(u5, @intCast(len - root_bits));
    while (len < HUFFMAN_MAX_CODE_LENGTH) {
        left -= @as(i32, count[len]);
        if (left <= 0) break;
        len += 1;
        left <<= 1;
    }
    return len - root_bits;
}

/// Builds a two-level canonical Huffman lookup table starting at `root_table[table_offset..]`.
/// Returns total number of `HuffmanCode` entries written, or 0 on invalid code lengths.
pub fn buildHuffmanTable(
    root_table: []HuffmanCode,
    table_offset: usize,
    root_bits: usize,
    code_lengths: []const u8,
    code_lengths_size: usize,
): usize {
    let count: [HUFFMAN_MAX_CODE_LENGTH + 1]u16 = [0; HUFFMAN_MAX_CODE_LENGTH + 1];
    let offset: [HUFFMAN_MAX_CODE_LENGTH + 1]u16 = [0; HUFFMAN_MAX_CODE_LENGTH + 1];
    let sorted: [704]u16 = [0; 704];

    const n = @min(code_lengths_size, @min(code_lengths.len, sorted.len));
    let sym: usize = 0;
    while (sym < n) {
        const cl = code_lengths[sym];
        if (cl > HUFFMAN_MAX_CODE_LENGTH) return 0;
        count[cl] += 1;
        sym += 1;
    }

    offset[1] = 0;
    let len: usize = 1;
    while (len < HUFFMAN_MAX_CODE_LENGTH) {
        offset[len + 1] = offset[len] + count[len];
        len += 1;
    }

    sym = 0;
    while (sym < n) {
        const cl = code_lengths[sym];
        if (cl != 0) {
            sorted[offset[cl]] = @intCast(sym);
            offset[cl] += 1;
        }
        sym += 1;
    }

    let table_bits = root_bits;
    let table_size: usize = @as(usize, 1) << @as(u5, @intCast(table_bits));
    let total_size = table_size;

    // Special case: single-symbol tree
    if (offset[HUFFMAN_MAX_CODE_LENGTH] == 1) {
        const single = HuffmanCode{ .bits = 0, .value = sorted[0] };
        let k: usize = 0;
        while (k < total_size) {
            root_table[table_offset + k] = single;
            k += 1;
        }
        return total_size;
    }

    // Fill root table (code lengths 1..root_bits)
    let key: usize = 0;
    let idx: usize = 0;
    len = 1;
    let step: usize = 2;
    while (len <= root_bits) {
        let c = count[len];
        while (c > 0) {
            const code = HuffmanCode{ .bits = @intCast(len), .value = sorted[idx] };
            idx += 1;
            replicateValue(root_table, table_offset + key, step, table_size, code);
            key = getNextKey(key, @intCast(len));
            c -= 1;
        }
        len += 1;
        step <<= 1;
    }

    // Fill 2nd-level subtables (code lengths root_bits+1..HUFFMAN_MAX_CODE_LENGTH)
    const mask = total_size - 1;
    let low: usize = 0xFFFFFFFF;
    let cur_table = table_offset;
    len = root_bits + 1;
    step = 2;
    while (len <= HUFFMAN_MAX_CODE_LENGTH) {
        let c = count[len];
        while (c > 0) {
            if ((key & mask) != low) {
                cur_table += table_size;
                table_bits = nextTableBitSize(&count, len, root_bits);
                table_size = @as(usize, 1) << @as(u5, @intCast(table_bits));
                total_size += table_size;
                low = key & mask;
                root_table[table_offset + low] = HuffmanCode{
                    .bits = @intCast(table_bits + root_bits),
                    .value = @intCast((cur_table - table_offset) - low),
                };
            }
            const code = HuffmanCode{
                .bits = @intCast(len - root_bits),
                .value = sorted[idx],
            };
            idx += 1;
            replicateValue(root_table, cur_table + (key >> @as(u5, @intCast(root_bits))), step, table_size, code);
            key = getNextKey(key, @intCast(len));
            c -= 1;
        }
        len += 1;
        step <<= 1;
    }

    return total_size;
}
