// 16-bit Canonical Huffman compression and decompression for OpenEXR PIZ and DWA.
// Ported from crates.io/exr@1.74.3 `src/compression/piz/huffman.rs` (OpenEXR `ImfHuf.cpp`).

const std = @import("std");
import { ExrError, u32ToUsize, usizeToU32 } from "../../error.cp";
import { RoundingMode } from "../../math.cp";
import { SliceReader, BufferWriter } from "../../io.cp";

pub const ENCODE_BITS: u32 = 16;
pub const DECODE_BITS: u32 = 14;
pub const ENCODING_TABLE_SIZE: usize = (1 << 16) + 1; // 65537
pub const DECODING_TABLE_SIZE: usize = 1 << 14; // 16384
pub const DECODE_MASK: u64 = (DECODING_TABLE_SIZE as u64) - 1;

const SHORT_ZEROCODE_RUN: u64 = 59;
const LONG_ZEROCODE_RUN: u64 = 63;
const SHORTEST_LONG_RUN: u64 = 2 + LONG_ZEROCODE_RUN - SHORT_ZEROCODE_RUN; // 6
const LONGEST_LONG_RUN: u64 = 255 + SHORTEST_LONG_RUN; // 261

/// Entry in the 14-bit fast Huffman decoding table.
/// - `lit != 0` and `len > 0`: short code (direct symbol `lit` of bit length `len <= 14`).
/// - `len == 0` and `long_count > 0`: long code prefix pointing into `long_pool[long_start..long_start+long_count]`.
/// - `len == 0` and `long_count == 0`: empty slot.
pub struct DecodeEntry {
    pub len: u8,
    pub lit: u32,
    pub long_start: u32,
    pub long_count: u32,
}

/// Built decoding table with flat pool for long-code chains (`len > 14`).
pub struct DecodingTable {
    pub entries: []DecodeEntry,
    pub long_pool: []u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.entries.len > 0) unsafe { allocator.free(_.entries); }
        if (_.long_pool.len > 0) unsafe { allocator.free(_.long_pool); }
        _.entries = &[];
        _.long_pool = &[];
    }
}

/// Bitstream writer accumulating MSB-first Huffman codes into a `BufferWriter`.
struct BitWriter {
    pub writer: *BufferWriter,
    pub buffer: u64,
    pub bit_count: u32,
    pub total_bits: usize,

    pub static fn init(writer: *BufferWriter): BitWriter {
        return BitWriter {
            writer: writer,
            buffer: 0,
            bit_count: 0,
            total_bits: 0,
        };
    }

    /// Append `n_bits` (1..=58) from the low bits of `code` (MSB first).
    pub fn writeBits(*_, n_bits: u32, code: u64): void ! ExrError {
        if (n_bits == 0) return;
        const shift: u6 = n_bits as u6;
        const mask: u64 = if (n_bits >= 64) ~@as(u64, 0) else ((@as(u64, 1) << shift) - 1);
        _.buffer = (_.buffer << shift) | (code & mask);
        _.bit_count += n_bits;
        _.total_bits += n_bits as usize;

        while (_.bit_count >= 8) {
            _.bit_count -= 8;
            const out_shift: u6 = _.bit_count as u6;
            const byte: u8 = ((_.buffer >> out_shift) & 0xFF) as u8;
            _.writer.writeU8(byte) catch |e| return e;
        }
    }

    /// Flush remaining partial byte (zero-padded on the right).
    pub fn flush(*_): void ! ExrError {
        if (_.bit_count > 0) {
            const pad: u6 = (8 - _.bit_count) as u6;
            const byte: u8 = ((_.buffer << pad) & 0xFF) as u8;
            _.writer.writeU8(byte) catch |e| return e;
            _.bit_count = 0;
            _.buffer = 0;
        }
    }
}

/// Extract the bit length stored in the low 6 bits of an OpenEXR encoding table entry.
fn codeLength(entry: u64): u64 {
    return entry & 0x3F;
}

/// Extract the canonical Huffman code stored in the upper 58 bits of an encoding table entry.
fn codeBits(entry: u64): u64 {
    return entry >> 6;
}

/// Pack `(length, code)` into a single 64-bit encoding table entry.
fn packCodeEntry(length: u64, code: u64): u64 {
    return (code << 6) | (length & 0x3F);
}

/// Min-heap node for building the Huffman tree by frequency.
struct HeapNode {
    pub freq: u64,
    pub index: usize,
}

fn heapLess(a: HeapNode, b: HeapNode): bool {
    if (a.freq != b.freq) return a.freq < b.freq;
    return a.index < b.index;
}

fn heapPush(heap: *std.ArrayListUnmanaged(HeapNode), allocator: std.mem.Allocator, node: HeapNode): void ! ExrError {
    heap.append(allocator, node) catch return ExrError.OutOfMemory;
    let idx = heap.items.len - 1;
    while (idx > 0) {
        const parent = (idx - 1) / 2;
        if (!heapLess(heap.items[idx], heap.items[parent])) break;
        const tmp = heap.items[idx];
        heap.items[idx] = heap.items[parent];
        heap.items[parent] = tmp;
        idx = parent;
    }
}

fn heapPop(heap: *std.ArrayListUnmanaged(HeapNode)): HeapNode {
    const top = heap.items[0];
    const last = heap.pop().?;
    if (heap.items.len > 0) {
        heap.items[0] = last;
        let idx: usize = 0;
        const n = heap.items.len;
        while (true) {
            const left = idx * 2 + 1;
            const right = left + 1;
            let smallest = idx;
            if (left < n && heapLess(heap.items[left], heap.items[smallest])) {
                smallest = left;
            }
            if (right < n && heapLess(heap.items[right], heap.items[smallest])) {
                smallest = right;
            }
            if (smallest == idx) break;
            const tmp = heap.items[idx];
            heap.items[idx] = heap.items[smallest];
            heap.items[smallest] = tmp;
            idx = smallest;
        }
    }
    return top;
}

/// Result of building the encoding table: `(min_code_index, max_code_index)`.
struct TableRange {
    pub min_idx: usize,
    pub max_idx: usize,
}

/// Count frequencies of each 16-bit symbol in `uncompressed`.
fn countFrequencies(allocator: std.mem.Allocator, uncompressed: []const u16): ([]u64) ! ExrError {
    let freqs = unsafe { allocator.alloc(u64, ENCODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    @memset(freqs, 0);
    for (v of uncompressed) {
        freqs[v as usize] += 1;
    }
    return freqs;
}

/// Build canonical Huffman encoding table in place over `freqs` (which becomes `(code << 6) | len`).
/// Follows OpenEXR `hufBuildEncTable` + `hufCanonicalCodeTable`.
fn buildEncodingTable(allocator: std.mem.Allocator, freqs: []u64): TableRange ! ExrError {
    let heap = std.ArrayListUnmanaged(HeapNode).empty;
    defer heap.deinit(allocator);

    let links = unsafe { allocator.alloc(usize, ENCODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(links); } }
    let i: usize = 0;
    while (i < ENCODING_TABLE_SIZE) : (i += 1) {
        links[i] = i;
    }

    let min_idx: usize = 0;
    while (min_idx < ENCODING_TABLE_SIZE && freqs[min_idx] == 0) {
        min_idx += 1;
    }

    let max_idx: usize = 0;
    let idx: usize = min_idx;
    while (idx < ENCODING_TABLE_SIZE) : (idx += 1) {
        if (freqs[idx] > 0) {
            max_idx = idx;
            heapPush(&heap, allocator, HeapNode { freq: freqs[idx], index: idx }) catch |e| return e;
        }
    }

    // Add RLE symbol at `max_idx + 1` with frequency 1
    max_idx += 1;
    if (max_idx >= ENCODING_TABLE_SIZE) return ExrError.InvalidHuffmanData;
    freqs[max_idx] = 1;
    heapPush(&heap, allocator, HeapNode { freq: 1, index: max_idx }) catch |e| return e;

    let code_lengths = unsafe { allocator.alloc(u64, ENCODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(code_lengths); } }
    @memset(code_lengths, 0);

    // Merge smallest frequency trees until 1 root remains
    while (heap.items.len > 1) {
        const high = heapPop(&heap);
        const low = heapPop(&heap);

        const merged_freq = high.freq + low.freq;
        freqs[high.index] = merged_freq;
        heapPush(&heap, allocator, HeapNode { freq: merged_freq, index: high.index }) catch |e| return e;

        // Walk linked list of `high` incrementing code length
        let cur = high.index;
        while (true) {
            code_lengths[cur] += 1;
            if (code_lengths[cur] > 58) return ExrError.InvalidHuffmanData;
            if (links[cur] == cur) {
                links[cur] = low.index;
                break;
            }
            cur = links[cur];
        }

        // Walk linked list of `low` incrementing code length
        cur = low.index;
        while (true) {
            code_lengths[cur] += 1;
            if (code_lengths[cur] > 58) return ExrError.InvalidHuffmanData;
            if (links[cur] == cur) break;
            cur = links[cur];
        }
    }

    // Copy lengths into `freqs` and assign canonical codes
    @memcpy(freqs, code_lengths);
    buildCanonicalCodes(freqs);

    return TableRange { min_idx: min_idx, max_idx: max_idx };
}

/// Convert code lengths in `table` (in-place) into OpenEXR canonical Huffman `(code << 6) | len`.
fn buildCanonicalCodes(table: []u64) {
    let count_by_len: [59]u64 = [0; 59];
    for (len_val of table) {
        if (len_val > 0 && len_val < 59) {
            count_by_len[len_val as usize] += 1;
        }
    }

    // Compute starting canonical code for each bit length (from longest 58 down to 1)
    let next_code: [59]u64 = [0; 59];
    let c: u64 = 0;
    let l: usize = 58;
    while (l >= 1) : (l -= 1) {
        const nc = (c + count_by_len[l]) >> 1;
        next_code[l] = c;
        c = nc;
    }

    let i: usize = 0;
    while (i < table.len) : (i += 1) {
        const len_val = table[i];
        if (len_val > 0 && len_val < 59) {
            const code = next_code[len_val as usize];
            next_code[len_val as usize] += 1;
            table[i] = packCodeEntry(len_val, code);
        } else {
            table[i] = 0;
        }
    }
}

/// Pack the Huffman code-length table using OpenEXR 6-bit zero-run RLE.
fn packEncodingTable(
    table: []const u64,
    min_idx: usize,
    max_idx: usize,
    writer: *BufferWriter,
): void ! ExrError {
    let bw = BitWriter.init(writer);
    let idx = min_idx;
    while (idx <= max_idx) {
        const len_val = codeLength(table[idx]);
        if (len_val == 0) {
            let zero_run: u64 = 1;
            while (idx + (zero_run as usize) <= max_idx &&
                zero_run < LONGEST_LONG_RUN &&
                codeLength(table[idx + (zero_run as usize)]) == 0)
            {
                zero_run += 1;
            }

            if (zero_run >= 2) {
                if (zero_run >= SHORTEST_LONG_RUN) {
                    bw.writeBits(6, LONG_ZEROCODE_RUN) catch |e| return e;
                    bw.writeBits(8, zero_run - SHORTEST_LONG_RUN) catch |e| return e;
                } else {
                    bw.writeBits(6, SHORT_ZEROCODE_RUN + zero_run - 2) catch |e| return e;
                }
                idx += zero_run as usize;
                continue;
            }
        }

        bw.writeBits(6, len_val) catch |e| return e;
        idx += 1;
    }
    return bw.flush();
}

/// Read the packed Huffman code-length table and reconstruct canonical codes.
fn readEncodingTable(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
    min_idx: usize,
    max_idx: usize,
): ([]u64) ! ExrError {
    let table = unsafe { allocator.alloc(u64, ENCODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(table); } }
    @memset(table, 0);

    let bit_buf: u64 = 0;
    let bit_cnt: u32 = 0;

    let idx = min_idx;
    while (idx <= max_idx) {
        while (bit_cnt < 6) {
            const b = reader.readU8() catch return ExrError.InvalidHuffmanData;
            bit_buf = (bit_buf << 8) | (b as u64);
            bit_cnt += 8;
        }
        bit_cnt -= 6;
        const shift6: u6 = bit_cnt as u6;
        const code_len: u64 = (bit_buf >> shift6) & 0x3F;

        if (code_len == LONG_ZEROCODE_RUN) {
            while (bit_cnt < 8) {
                const b = reader.readU8() catch return ExrError.InvalidHuffmanData;
                bit_buf = (bit_buf << 8) | (b as u64);
                bit_cnt += 8;
            }
            bit_cnt -= 8;
            const shift8: u6 = bit_cnt as u6;
            const run_len: usize = (((bit_buf >> shift8) & 0xFF) + SHORTEST_LONG_RUN) as usize;
            if (idx + run_len > max_idx + 1) return ExrError.InvalidHuffmanData;
            let k: usize = 0;
            while (k < run_len) : (k += 1) {
                table[idx + k] = 0;
            }
            idx += run_len;
        } else if (code_len >= SHORT_ZEROCODE_RUN) {
            const run_len: usize = (code_len - SHORT_ZEROCODE_RUN + 2) as usize;
            if (idx + run_len > max_idx + 1) return ExrError.InvalidHuffmanData;
            let k: usize = 0;
            while (k < run_len) : (k += 1) {
                table[idx + k] = 0;
            }
            idx += run_len;
        } else {
            if (code_len > 58) return ExrError.InvalidHuffmanData;
            table[idx] = code_len;
            idx += 1;
        }
    }

    buildCanonicalCodes(table);
    return table;
}

/// Build the 14-bit fast lookup decoding table from the canonical encoding table.
fn buildDecodingTable(
    allocator: std.mem.Allocator,
    encoding_table: []const u64,
    min_idx: usize,
    max_idx: usize,
): DecodingTable ! ExrError {
    let entries = unsafe { allocator.alloc(DecodeEntry, DECODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(entries); } }

    let i: usize = 0;
    while (i < DECODING_TABLE_SIZE) : (i += 1) {
        entries[i] = DecodeEntry { len: 0, lit: 0, long_start: 0, long_count: 0 };
    }

    // First pass: count how many long codes map to each 14-bit prefix
    let long_counts = unsafe { allocator.alloc(u32, DECODING_TABLE_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(long_counts); } }
    @memset(long_counts, 0);

    let total_long: usize = 0;
    let sym: usize = min_idx;
    while (sym <= max_idx) : (sym += 1) {
        const entry = encoding_table[sym];
        const l = codeLength(entry);
        const c = codeBits(entry);
        if (l == 0) continue;

        if (l > (DECODE_BITS as u64)) {
            const shift: u6 = (l - (DECODE_BITS as u64)) as u6;
            const prefix = (c >> shift) as usize;
            if (prefix >= DECODING_TABLE_SIZE) return ExrError.InvalidHuffmanData;
            long_counts[prefix] += 1;
            total_long += 1;
        } else {
            const shift: u6 = ((DECODE_BITS as u64) - l) as u6;
            const base = (c << shift) as usize;
            const count = (@as(usize, 1) << shift);
            if (base + count > DECODING_TABLE_SIZE) return ExrError.InvalidHuffmanData;
            let k: usize = 0;
            while (k < count) : (k += 1) {
                entries[base + k] = DecodeEntry {
                    len: l as u8,
                    lit: sym as u32,
                    long_start: 0,
                    long_count: 0,
                };
            }
        }
    }

    // Allocate flat pool for long codes
    let long_pool = unsafe { allocator.alloc(u32, total_long) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(long_pool); } }

    let cursor: u32 = 0;
    i = 0;
    while (i < DECODING_TABLE_SIZE) : (i += 1) {
        if (long_counts[i] > 0) {
            if (entries[i].len != 0) return ExrError.InvalidHuffmanData;
            entries[i].long_start = cursor;
            entries[i].long_count = 0;
            cursor += long_counts[i];
        }
    }

    // Second pass: populate long_pool
    sym = min_idx;
    while (sym <= max_idx) : (sym += 1) {
        const entry = encoding_table[sym];
        const l = codeLength(entry);
        if (l > (DECODE_BITS as u64)) {
            const c = codeBits(entry);
            const shift: u6 = (l - (DECODE_BITS as u64)) as u6;
            const prefix = (c >> shift) as usize;
            const slot = entries[prefix].long_start + entries[prefix].long_count;
            long_pool[slot as usize] = sym as u32;
            entries[prefix].long_count += 1;
        }
    }

    return DecodingTable {
        entries: entries,
        long_pool: long_pool,
    };
}

/// Emit a single Huffman symbol or a repeated run using the RLE symbol `rle_code`.
fn sendCodeRun(
    bw: *BitWriter,
    encoding_table: []const u64,
    sym: u16,
    run_len: usize,
    rle_code: usize,
): void ! ExrError {
    const sym_entry = encoding_table[sym as usize];
    const sym_len = codeLength(sym_entry);
    const sym_bits = codeBits(sym_entry);

    const rle_entry = encoding_table[rle_code];
    const rle_len = codeLength(rle_entry);
    const rle_bits = codeBits(rle_entry);

    // Check if emitting [sym, RLE, (run_len - 1)] is shorter than emitting `run_len` copies of `sym`
    if (sym_len + rle_len + 8 < sym_len * (run_len as u64)) {
        bw.writeBits(sym_len as u32, sym_bits) catch |e| return e;
        bw.writeBits(rle_len as u32, rle_bits) catch |e| return e;
        bw.writeBits(8, (run_len - 1) as u64) catch |e| return e;
    } else {
        let k: usize = 0;
        while (k < run_len) : (k += 1) {
            bw.writeBits(sym_len as u32, sym_bits) catch |e| return e;
        }
    }
}

/// Encode `uncompressed` 16-bit values using `encoding_table` and RLE code `rle_code`.
/// Returns total number of bits written.
fn encodeWithTable(
    encoding_table: []const u64,
    uncompressed: []const u16,
    rle_code: usize,
    writer: *BufferWriter,
): usize ! ExrError {
    let bw = BitWriter.init(writer);
    if (uncompressed.len == 0) return 0;

    let current = uncompressed[0];
    let run_len: usize = 1;
    let i: usize = 1;
    while (i < uncompressed.len) : (i += 1) {
        const next_val = uncompressed[i];
        if (next_val == current && run_len < 255) {
            run_len += 1;
        } else {
            sendCodeRun(&bw, encoding_table, current, run_len, rle_code) catch |e| return e;
            current = next_val;
            run_len = 1;
        }
    }
    sendCodeRun(&bw, encoding_table, current, run_len, rle_code) catch |e| return e;

    const total_bits = bw.total_bits;
    bw.flush() catch |e| return e;
    return total_bits;
}

/// Decode `expected_size` 16-bit symbols from `input` bitstream using `encoding_table` and `decoding_table`.
fn decodeWithTables(
    allocator: std.mem.Allocator,
    encoding_table: []const u64,
    decoding_table: DecodingTable,
    input: []const u8,
    input_bit_count: usize,
    rle_code: u32,
    expected_size: usize,
): ([]u16) ! ExrError {
    let out = unsafe { allocator.alloc(u16, expected_size) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    let out_pos: usize = 0;
    let in_pos: usize = 0;
    let bit_buf: u64 = 0;
    let bit_cnt: u32 = 0;
    let bits_left: i64 = input_bit_count as i64;

    while (out_pos < expected_size) {
        // Refill bit buffer up to at least 14 bits (or as many bytes as remain)
        while (bit_cnt < 56 && in_pos < input.len) {
            bit_buf = (bit_buf << 8) | (input[in_pos] as u64);
            in_pos += 1;
            bit_cnt += 8;
        }

        if (bits_left <= 0) return ExrError.InvalidHuffmanData;

        let sym: u32 = 0;
        let sym_len: u32 = 0;

        if (bit_cnt >= DECODE_BITS) {
            const shift: u6 = (bit_cnt - DECODE_BITS) as u6;
            const prefix = ((bit_buf >> shift) & DECODE_MASK) as usize;
            const entry = decoding_table.entries[prefix];

            if (entry.len > 0) {
                sym = entry.lit;
                sym_len = entry.len as u32;
            } else if (entry.long_count > 0) {
                let found = false;
                let k: u32 = 0;
                while (k < entry.long_count) : (k += 1) {
                    const cand = decoding_table.long_pool[(entry.long_start + k) as usize];
                    const enc = encoding_table[cand as usize];
                    const l = codeLength(enc) as u32;
                    if (l <= bit_cnt && (l as i64) <= bits_left) {
                        const c = codeBits(enc);
                        const lshift: u6 = (bit_cnt - l) as u6;
                        const mask: u64 = (@as(u64, 1) << (l as u6)) - 1;
                        if (((bit_buf >> lshift) & mask) == c) {
                            sym = cand;
                            sym_len = l;
                            found = true;
                            break;
                        }
                    }
                }
                if (!found) return ExrError.InvalidHuffmanData;
            } else {
                return ExrError.InvalidHuffmanData;
            }
        } else {
            // Fewer than 14 bits left at end of stream: pad with zeros on the right to index decoding table
            const pad: u6 = (DECODE_BITS - bit_cnt) as u6;
            const prefix = ((bit_buf << pad) & DECODE_MASK) as usize;
            const entry = decoding_table.entries[prefix];
            if (entry.len == 0 || (entry.len as u32) > bit_cnt) {
                return ExrError.InvalidHuffmanData;
            }
            sym = entry.lit;
            sym_len = entry.len as u32;
        }

        if ((sym_len as i64) > bits_left) return ExrError.InvalidHuffmanData;
        bit_cnt -= sym_len;
        bits_left -= sym_len as i64;

        if (sym == rle_code) {
            if (out_pos == 0) return ExrError.InvalidHuffmanData;
            while (bit_cnt < 8 && in_pos < input.len) {
                bit_buf = (bit_buf << 8) | (input[in_pos] as u64);
                in_pos += 1;
                bit_cnt += 8;
            }
            if (bit_cnt < 8 || bits_left < 8) return ExrError.InvalidHuffmanData;
            bit_cnt -= 8;
            bits_left -= 8;
            const rshift: u6 = bit_cnt as u6;
            const run_count: usize = ((bit_buf >> rshift) & 0xFF) as usize;
            if (run_count == 0 || out_pos + run_count > expected_size) {
                return ExrError.InvalidHuffmanData;
            }
            const prev_val = out[out_pos - 1];
            let r: usize = 0;
            while (r < run_count) : (r += 1) {
                out[out_pos] = prev_val;
                out_pos += 1;
            }
        } else {
            if (sym > 0xFFFF) return ExrError.InvalidHuffmanData;
            out[out_pos] = sym as u16;
            out_pos += 1;
        }
    }

    return out;
}

/// Compress a slice of `u16` values into an OpenEXR Huffman-coded byte buffer.
pub fn compress(allocator: std.mem.Allocator, uncompressed: []const u16): ([]u8) ! ExrError {
    if (uncompressed.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    const table = countFrequencies(allocator, uncompressed) catch |e| return e;
    defer { unsafe { allocator.free(table); } }

    const range = buildEncodingTable(allocator, table) catch |e| return e;

    let writer = BufferWriter.initCapacity(allocator, uncompressed.len) catch |e| return e;
    errdefer writer.deinit();

    // Reserve 20-byte header (5 x u32)
    writer.writeZeros(20) catch |e| return e;

    const table_start = writer.bytePosition();
    packEncodingTable(table, range.min_idx, range.max_idx, &writer) catch |e| return e;
    const data_start = writer.bytePosition();

    const bit_count = encodeWithTable(table, uncompressed, range.max_idx, &writer) catch |e| return e;

    const table_len = data_start - table_start;
    writer.patchU32LeAt(0, usizeToU32(range.min_idx) catch return ExrError.IntegerOverflow) catch |e| return e;
    writer.patchU32LeAt(4, usizeToU32(range.max_idx) catch return ExrError.IntegerOverflow) catch |e| return e;
    writer.patchU32LeAt(8, usizeToU32(table_len) catch return ExrError.IntegerOverflow) catch |e| return e;
    writer.patchU32LeAt(12, usizeToU32(bit_count) catch return ExrError.IntegerOverflow) catch |e| return e;
    writer.patchU32LeAt(16, 0) catch |e| return e;

    return writer.toOwnedSlice();
}

/// Decompress an OpenEXR Huffman-coded byte buffer into `expected_size` `u16` values.
pub fn decompress(
    allocator: std.mem.Allocator,
    compressed: []const u8,
    expected_size: usize,
): ([]u16) ! ExrError {
    if (expected_size == 0) {
        return unsafe { allocator.alloc(u16, 0) } catch return ExrError.OutOfMemory;
    }

    let reader = SliceReader.init(compressed);
    const min_idx_u32 = reader.readU32Le() catch return ExrError.InvalidHuffmanData;
    const max_idx_u32 = reader.readU32Le() catch return ExrError.InvalidHuffmanData;
    const _table_len = reader.readU32Le() catch return ExrError.InvalidHuffmanData;
    const bit_count_u32 = reader.readU32Le() catch return ExrError.InvalidHuffmanData;
    const _reserved = reader.readU32Le() catch return ExrError.InvalidHuffmanData;
    * = _table_len;
    * = _reserved;

    const min_idx = u32ToUsize(min_idx_u32) catch return ExrError.InvalidHuffmanData;
    const max_idx = u32ToUsize(max_idx_u32) catch return ExrError.InvalidHuffmanData;
    const bit_count = u32ToUsize(bit_count_u32) catch return ExrError.InvalidHuffmanData;

    if (min_idx >= ENCODING_TABLE_SIZE || max_idx >= ENCODING_TABLE_SIZE || min_idx > max_idx) {
        return ExrError.InvalidHuffmanData;
    }

    const encoding_table = readEncodingTable(allocator, &reader, min_idx, max_idx) catch |e| return e;
    defer { unsafe { allocator.free(encoding_table); } }

    const remaining = reader.remainingSlice();
    if (RoundingMode.up.divideUsize(bit_count, 8) > remaining.len) {
        return ExrError.InvalidHuffmanData;
    }

    let decoding_table = buildDecodingTable(allocator, encoding_table, min_idx, max_idx) catch |e| return e;
    defer decoding_table.deinit(allocator);

    return decodeWithTables(
        allocator,
        encoding_table,
        decoding_table,
        remaining,
        bit_count,
        max_idx_u32,
        expected_size,
    );
}
