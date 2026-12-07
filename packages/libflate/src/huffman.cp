// Length-limited canonical Huffman encoder and decoder (Package-Merge algorithm).
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/huffman.rs`).

const std = @import("std");
import { FlateError } from "./error.cp";
import { BitReader, BitWriter } from "./bit.cp";

/// Maximum Huffman code bitwidth allowed by DEFLATE (RFC 1951).
pub const MAX_BITWIDTH: u8 = 15;

/// A canonical Huffman code consisting of its `width` (in bits) and `bits` pattern.
pub struct HuffmanCode {
    width: u8;
    bits: u16;

    pub static fn new(width: u8, bits: u16): HuffmanCode {
        std.debug.assert(width <= MAX_BITWIDTH);
        return HuffmanCode { width: width, bits: bits };
    }

    pub fn eql(other: HuffmanCode): bool {
        return _.width == other.width && _.bits == other.bits;
    }

    /// Reverses the lower `width` bits (MSB-first <-> LSB-first).
    pub fn inverseEndian(): HuffmanCode {
        let f: u16 = _.bits;
        let t: u16 = 0;
        let i: u8 = 0;
        while (i < _.width) {
            t <<= 1;
            t |= f & 1;
            f >>= 1;
            i += 1;
        }
        return HuffmanCode.new(_.width, t);
    }
}

struct SymbolWidth {
    symbol: u16;
    width: u8;
}

fn sortSymbolWidths(items: []SymbolWidth) {
    // Insertion sort (stable, preserves symbol order for equal bitwidths, <= 288 elements)
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].width > key.width) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Result of building a `HuffmanDecoder`.
pub struct HuffmanDecoderResult {
    decoder: HuffmanDecoder;
    err: FlateError;

    pub static fn ok(decoder_val: HuffmanDecoder): HuffmanDecoderResult {
        return HuffmanDecoderResult { decoder: decoder_val, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): HuffmanDecoderResult {
        return HuffmanDecoderResult {
            decoder: HuffmanDecoder {
                alloc: alloc,
                table: .empty,
                safely_peek_bitwidth: 1,
                max_bitwidth: 0,
            },
            err: err,
        };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// Lookup-table canonical Huffman decoder builder.
pub struct HuffmanDecoderBuilder {
    alloc: std.mem.Allocator;
    table: std.ArrayListUnmanaged(u16);
    eob_symbol: u16?;
    safely_peek_bitwidth: u8?;
    max_bitwidth: u8;

    pub static fn new(
        alloc: std.mem.Allocator,
        max_bitwidth: u8,
        safely_peek: u8?,
        eob_symbol: u16?,
    ): HuffmanDecoderBuilder {
        std.debug.assert(max_bitwidth <= MAX_BITWIDTH);
        const shift: u5 = @as(u5, @intCast(max_bitwidth));
        const table_len: usize = @as(usize, 1) << shift;
        let table: std.ArrayListUnmanaged(u16) = .empty;
        table.resize(alloc, table_len) catch @panic("libflate: out of memory");
        const sentinel: u16 = @as(u16, MAX_BITWIDTH) + 1;
        let i: usize = 0;
        while (i < table_len) {
            table.items[i] = sentinel;
            i += 1;
        }
        return HuffmanDecoderBuilder {
            alloc: alloc,
            table: table,
            eob_symbol: eob_symbol,
            safely_peek_bitwidth: safely_peek,
            max_bitwidth: max_bitwidth,
        };
    }

    pub static fn fromBitwidthes(
        alloc: std.mem.Allocator,
        bitwidthes: []const u8,
        safely_peek: u8?,
        eob_symbol: u16?,
    ): HuffmanDecoderResult {
        let max_bw: u8 = 0;
        let i: usize = 0;
        while (i < bitwidthes.len) {
            if (bitwidthes[i] > max_bw) max_bw = bitwidthes[i];
            i += 1;
        }
        if (max_bw > MAX_BITWIDTH) {
            return HuffmanDecoderResult.fail(alloc, FlateError.invalidData("Huffman bitwidth exceeds 15"));
        }
        let builder = HuffmanDecoderBuilder.new(alloc, max_bw, safely_peek, eob_symbol);
        return builder.restoreCanonical(bitwidthes);
    }

    pub fn getSafelyPeekBitwidth(): u8? {
        return _.safely_peek_bitwidth;
    }

    pub fn setMapping(*_, symbol: u16, code: HuffmanCode): FlateError {
        if (code.width > _.max_bitwidth) {
            return FlateError.invalidData("Code width exceeds max_bitwidth");
        }
        if (eob := _.eob_symbol) {
            if (symbol == eob) {
                _.safely_peek_bitwidth = code.width;
            }
        }
        const value: u16 = (symbol << 5) | @as(u16, code.width);
        const code_be = code.inverseEndian();
        const pad_shift: u5 = @as(u5, @intCast(_.max_bitwidth - code.width));
        const pad_count: usize = @as(usize, 1) << pad_shift;
        const sentinel: u16 = @as(u16, MAX_BITWIDTH) + 1;
        const w_shift: u5 = @as(u5, @intCast(code.width));

        let padding: usize = 0;
        while (padding < pad_count) {
            const idx: usize = (padding << w_shift) | @as(usize, code_be.bits);
            if (idx >= _.table.items.len) {
                return FlateError.invalidData("Huffman table index out of bounds");
            }
            if (_.table.items[idx] != sentinel) {
                return FlateError.invalidData("Bit region conflict in Huffman decoder table");
            }
            _.table.items[idx] = value;
            padding += 1;
        }
        return FlateError.ok();
    }

    pub fn restoreCanonical(*_, bitwidthes: []const u8): HuffmanDecoderResult {
        let symbols: std.ArrayListUnmanaged(SymbolWidth) = .empty;
        defer symbols.deinit(_.alloc);

        let i: usize = 0;
        while (i < bitwidthes.len) {
            if (bitwidthes[i] > 0) {
                symbols.append(_.alloc, SymbolWidth {
                    symbol: @as(u16, @intCast(i)),
                    width: bitwidthes[i],
                }) catch @panic("libflate: out of memory");
            }
            i += 1;
        }
        sortSymbolWidths(symbols.items);

        let code: u16 = 0;
        let prev_width: u8 = 0;
        let k: usize = 0;
        while (k < symbols.items.len) {
            const sw = symbols.items[k];
            const diff: u4 = @as(u4, @intCast(sw.width - prev_width));
            code <<= diff;
            const err = _.setMapping(sw.symbol, HuffmanCode.new(sw.width, code));
            if (err.isErr()) {
                _.table.deinit(_.alloc);
                _.table = .empty;
                return HuffmanDecoderResult.fail(_.alloc, err);
            }
            code +%= 1;
            prev_width = sw.width;
            k += 1;
        }
        return HuffmanDecoderResult.ok(_.finish());
    }

    pub fn finish(*_): HuffmanDecoder {
        const sp: u8 = _.safely_peek_bitwidth orelse 1;
        const peek: u8 = if (_.max_bitwidth < sp) _.max_bitwidth else sp;
        const tbl = _.table;
        _.table = .empty;
        return HuffmanDecoder {
            alloc: _.alloc,
            table: tbl,
            safely_peek_bitwidth: peek,
            max_bitwidth: _.max_bitwidth,
        };
    }

    pub fn deinit(*_) {
        _.table.deinit(_.alloc);
    }
}

/// Result of decoding a single Huffman symbol.
pub struct DecodeSymbolResult {
    symbol: u16;
    err: FlateError;

    pub static fn ok(sym: u16): DecodeSymbolResult {
        return DecodeSymbolResult { symbol: sym, err: FlateError.ok() };
    }

    pub static fn fail(err: FlateError): DecodeSymbolResult {
        return DecodeSymbolResult { symbol: 0, err: err };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// Canonical Huffman table decoder.
pub struct HuffmanDecoder {
    alloc: std.mem.Allocator;
    table: std.ArrayListUnmanaged(u16);
    safely_peek_bitwidth: u8;
    max_bitwidth: u8;

    pub fn deinit(*_) {
        _.table.deinit(_.alloc);
    }

    pub fn getSafelyPeekBitwidth(): u8 {
        return _.safely_peek_bitwidth;
    }

    pub fn decode(reader: *BitReader): DecodeSymbolResult {
        const v = _.decodeUnchecked(reader);
        const err = reader.checkLastError();
        if (err.isErr()) return DecodeSymbolResult.fail(err);
        return DecodeSymbolResult.ok(v);
    }

    pub fn decodeUnchecked(reader: *BitReader): u16 {
        let value: u16 = 0;
        let bitwidth: u8 = 0;
        let peek_bitwidth: u8 = _.safely_peek_bitwidth;
        while (true) {
            const code = reader.peekBitsUnchecked(peek_bitwidth);
            if (reader.last_err.isErr()) {
                return 0;
            }
            const idx: usize = @as(usize, code);
            if (idx >= _.table.items.len) {
                reader.setLastError(FlateError.invalidData("Invalid huffman coded stream"));
                return 0;
            }
            value = _.table.items[idx];
            bitwidth = @as(u8, @truncate(value & 0b1_1111));
            if (bitwidth <= peek_bitwidth) {
                break;
            }
            if (bitwidth > _.max_bitwidth) {
                reader.setLastError(FlateError.invalidData("Invalid huffman coded stream"));
                break;
            }
            peek_bitwidth = bitwidth;
        }
        reader.skipBits(bitwidth);
        return value >> 5;
    }
}

/// Result of building a `HuffmanEncoder`.
pub struct HuffmanEncoderResult {
    encoder: HuffmanEncoder;
    err: FlateError;

    pub static fn ok(enc: HuffmanEncoder): HuffmanEncoderResult {
        return HuffmanEncoderResult { encoder: enc, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): HuffmanEncoderResult {
        return HuffmanEncoderResult {
            encoder: HuffmanEncoder { alloc: alloc, table: .empty },
            err: err,
        };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// Canonical Huffman encoder builder (supports fixed bitwidths or frequency-optimal length-limited codes).
pub struct HuffmanEncoderBuilder {
    alloc: std.mem.Allocator;
    table: std.ArrayListUnmanaged(HuffmanCode);

    pub static fn new(alloc: std.mem.Allocator, symbol_count: usize): HuffmanEncoderBuilder {
        let table: std.ArrayListUnmanaged(HuffmanCode) = .empty;
        table.resize(alloc, symbol_count) catch @panic("libflate: out of memory");
        let i: usize = 0;
        while (i < symbol_count) {
            table.items[i] = HuffmanCode.new(0, 0);
            i += 1;
        }
        return HuffmanEncoderBuilder {
            alloc: alloc,
            table: table,
        };
    }

    pub static fn fromBitwidthes(alloc: std.mem.Allocator, bitwidthes: []const u8): HuffmanEncoderResult {
        let last_used: usize = 0;
        let found = false;
        let i: usize = bitwidthes.len;
        while (i > 0) {
            i -= 1;
            if (bitwidthes[i] > 0) {
                last_used = i;
                found = true;
                break;
            }
        }
        const symbol_count: usize = if (found) last_used + 1 else 1;
        let builder = HuffmanEncoderBuilder.new(alloc, symbol_count);
        return builder.restoreCanonical(bitwidthes);
    }

    pub static fn fromFrequencies(
        alloc: std.mem.Allocator,
        symbol_frequencies: []const usize,
        max_bitwidth: u8,
    ): HuffmanEncoderResult {
        const opt_bw = calcOptimalMaxBitwidth(alloc, symbol_frequencies);
        const eff_bw: u8 = if (max_bitwidth < opt_bw) max_bitwidth else opt_bw;
        const code_bitwidthes = calcLengthLimitedBitwidthes(alloc, eff_bw, symbol_frequencies);
        defer alloc.free(code_bitwidthes);
        return HuffmanEncoderBuilder.fromBitwidthes(alloc, code_bitwidthes);
    }

    pub fn setMapping(*_, symbol: u16, code: HuffmanCode): FlateError {
        const idx: usize = @as(usize, symbol);
        if (idx >= _.table.items.len) {
            return FlateError.invalidData("Huffman encoder symbol out of range");
        }
        _.table.items[idx] = code.inverseEndian();
        return FlateError.ok();
    }

    pub fn restoreCanonical(*_, bitwidthes: []const u8): HuffmanEncoderResult {
        let symbols: std.ArrayListUnmanaged(SymbolWidth) = .empty;
        defer symbols.deinit(_.alloc);

        let i: usize = 0;
        while (i < bitwidthes.len) {
            if (bitwidthes[i] > 0) {
                symbols.append(_.alloc, SymbolWidth {
                    symbol: @as(u16, @intCast(i)),
                    width: bitwidthes[i],
                }) catch @panic("libflate: out of memory");
            }
            i += 1;
        }
        sortSymbolWidths(symbols.items);

        let code: u16 = 0;
        let prev_width: u8 = 0;
        let k: usize = 0;
        while (k < symbols.items.len) {
            const sw = symbols.items[k];
            const diff: u4 = @as(u4, @intCast(sw.width - prev_width));
            code <<= diff;
            const err = _.setMapping(sw.symbol, HuffmanCode.new(sw.width, code));
            if (err.isErr()) {
                _.table.deinit(_.alloc);
                _.table = .empty;
                return HuffmanEncoderResult.fail(_.alloc, err);
            }
            code +%= 1;
            prev_width = sw.width;
            k += 1;
        }
        return HuffmanEncoderResult.ok(_.finish());
    }

    pub fn finish(*_): HuffmanEncoder {
        const tbl = _.table;
        _.table = .empty;
        return HuffmanEncoder {
            alloc: _.alloc,
            table: tbl,
        };
    }

    pub fn deinit(*_) {
        _.table.deinit(_.alloc);
    }
}

/// Canonical Huffman table encoder.
pub struct HuffmanEncoder {
    alloc: std.mem.Allocator;
    table: std.ArrayListUnmanaged(HuffmanCode);

    pub fn deinit(*_) {
        _.table.deinit(_.alloc);
    }

    pub fn encode(writer: *BitWriter, symbol: u16): FlateError {
        const code = _.lookup(symbol);
        std.debug.assert(code.width > 0);
        return writer.writeBits(code.width, code.bits);
    }

    pub fn lookup(symbol: u16): HuffmanCode {
        const idx: usize = @as(usize, symbol);
        if (idx >= _.table.items.len) return HuffmanCode.new(0, 0);
        return _.table.items[idx];
    }

    pub fn usedMaxSymbol(): u16? {
        let i: usize = _.table.items.len;
        while (i > 0) {
            i -= 1;
            if (_.table.items[i].width > 0) {
                return @as(u16, @intCast(i));
            }
        }
        return null;
    }
}

// ============================================================================
// Optimal max bitwidth (ordinary Huffman tree depth via min-heap)
// ============================================================================

struct HeapEntry {
    weight: usize;
    width: u8;
}

fn heapPush(alloc: std.mem.Allocator, heap: *std.ArrayListUnmanaged(HeapEntry), item: HeapEntry) {
    heap.append(alloc, item) catch @panic("libflate: out of memory");
    let idx = heap.items.len - 1;
    while (idx > 0) {
        const parent = (idx - 1) / 2;
        if (heap.items[parent].weight <= heap.items[idx].weight) break;
        const tmp = heap.items[parent];
        heap.items[parent] = heap.items[idx];
        heap.items[idx] = tmp;
        idx = parent;
    }
}

fn heapPop(heap: *std.ArrayListUnmanaged(HeapEntry)): HeapEntry {
    const top = heap.items[0];
    const last = heap.pop().?;
    if (heap.items.len > 0) {
        heap.items[0] = last;
        let idx: usize = 0;
        while (true) {
            const left = idx * 2 + 1;
            const right = idx * 2 + 2;
            let smallest = idx;
            if (left < heap.items.len && heap.items[left].weight < heap.items[smallest].weight) {
                smallest = left;
            }
            if (right < heap.items.len && heap.items[right].weight < heap.items[smallest].weight) {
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

/// Computes the maximum bitwidth of an unconstrained ordinary Huffman tree.
pub fn calcOptimalMaxBitwidth(alloc: std.mem.Allocator, frequencies: []const usize): u8 {
    let heap: std.ArrayListUnmanaged(HeapEntry) = .empty;
    defer heap.deinit(alloc);

    let i: usize = 0;
    while (i < frequencies.len) {
        if (frequencies[i] > 0) {
            heapPush(alloc, &heap, HeapEntry { weight: frequencies[i], width: 0 });
        }
        i += 1;
    }
    while (heap.items.len > 1) {
        const e1 = heapPop(&heap);
        const e2 = heapPop(&heap);
        const max_w: u8 = if (e1.width > e2.width) e1.width else e2.width;
        heapPush(alloc, &heap, HeapEntry {
            weight: e1.weight + e2.weight,
            width: 1 + max_w,
        });
    }
    let max_bw: u8 = 0;
    if (heap.items.len == 1) {
        max_bw = heap.items[0].width;
    }
    return if (max_bw < 1) 1 else max_bw;
}

// ============================================================================
// Package-Merge optimal length-limited Huffman bitwidth calculation
// ============================================================================

struct PmNode {
    symbols: std.ArrayListUnmanaged(u16);
    weight: usize;

    static fn emptyNode(): PmNode {
        return PmNode { symbols: .empty, weight: 0 };
    }

    static fn single(alloc: std.mem.Allocator, sym: u16, weight: usize): PmNode {
        let s: std.ArrayListUnmanaged(u16) = .empty;
        s.append(alloc, sym) catch @panic("libflate: out of memory");
        return PmNode { symbols: s, weight: weight };
    }

    fn clone(alloc: std.mem.Allocator): PmNode {
        let s: std.ArrayListUnmanaged(u16) = .empty;
        if (_.symbols.items.len > 0) {
            s.appendSlice(alloc, _.symbols.items) catch @panic("libflate: out of memory");
        }
        return PmNode { symbols: s, weight: _.weight };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.symbols.deinit(alloc);
    }

    fn mergeFrom(*_, alloc: std.mem.Allocator, other: *PmNode) {
        _.weight += other.weight;
        if (other.symbols.items.len > 0) {
            _.symbols.appendSlice(alloc, other.symbols.items) catch @panic("libflate: out of memory");
        }
        other.deinit(alloc);
    }
}

fn freeNodeList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(PmNode)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit(alloc);
}

fn cloneNodeList(alloc: std.mem.Allocator, src: []const PmNode): std.ArrayListUnmanaged(PmNode) {
    let out: std.ArrayListUnmanaged(PmNode) = .empty;
    let i: usize = 0;
    while (i < src.len) {
        out.append(alloc, src[i].clone(alloc)) catch @panic("libflate: out of memory");
        i += 1;
    }
    return out;
}

fn sortNodesByWeight(nodes: []PmNode) {
    let i: usize = 1;
    while (i < nodes.len) {
        const key = nodes[i];
        let j: usize = i;
        while (j > 0 && nodes[j - 1].weight > key.weight) {
            nodes[j] = nodes[j - 1];
            j -= 1;
        }
        nodes[j] = key;
        i += 1;
    }
}

fn packageNodes(alloc: std.mem.Allocator, nodes: *std.ArrayListUnmanaged(PmNode)) {
    if (nodes.items.len >= 2) {
        const new_len = nodes.items.len / 2;
        let i: usize = 0;
        while (i < new_len) {
            let left = nodes.items[i * 2];
            let right = nodes.items[i * 2 + 1];
            nodes.items[i * 2] = PmNode.emptyNode();
            nodes.items[i * 2 + 1] = PmNode.emptyNode();
            left.mergeFrom(alloc, &right);
            nodes.items[i] = left;
            i += 1;
        }
        // Free trailing odd element if any
        let j: usize = new_len * 2;
        while (j < nodes.items.len) {
            nodes.items[j].deinit(alloc);
            j += 1;
        }
        nodes.items.len = new_len;
    }
}

fn mergeNodeLists(
    alloc: std.mem.Allocator,
    x: *std.ArrayListUnmanaged(PmNode),
    y: *std.ArrayListUnmanaged(PmNode),
): std.ArrayListUnmanaged(PmNode) {
    let z: std.ArrayListUnmanaged(PmNode) = .empty;
    let xi: usize = 0;
    let yi: usize = 0;
    while (xi < x.items.len && yi < y.items.len) {
        if (x.items[xi].weight < y.items[yi].weight) {
            z.append(alloc, x.items[xi]) catch @panic("libflate: out of memory");
            x.items[xi] = PmNode.emptyNode();
            xi += 1;
        } else {
            z.append(alloc, y.items[yi]) catch @panic("libflate: out of memory");
            y.items[yi] = PmNode.emptyNode();
            yi += 1;
        }
    }
    while (xi < x.items.len) {
        z.append(alloc, x.items[xi]) catch @panic("libflate: out of memory");
        x.items[xi] = PmNode.emptyNode();
        xi += 1;
    }
    while (yi < y.items.len) {
        z.append(alloc, y.items[yi]) catch @panic("libflate: out of memory");
        y.items[yi] = PmNode.emptyNode();
        yi += 1;
    }
    x.deinit(alloc);
    y.deinit(alloc);
    return z;
}

/// Computes optimal length-limited Huffman bitwidths using the Package-Merge algorithm.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn calcLengthLimitedBitwidthes(
    alloc: std.mem.Allocator,
    max_bitwidth: u8,
    frequencies: []const usize,
): []u8 {
    let source: std.ArrayListUnmanaged(PmNode) = .empty;
    let i: usize = 0;
    while (i < frequencies.len) {
        if (frequencies[i] > 0) {
            source.append(alloc, PmNode.single(alloc, @as(u16, @intCast(i)), frequencies[i])) catch @panic("libflate: out of memory");
        }
        i += 1;
    }
    sortNodesByWeight(source.items);

    let weighted = cloneNodeList(alloc, source.items);
    let step: u8 = 1;
    while (step < max_bitwidth) {
        packageNodes(alloc, &weighted);
        let src_copy = cloneNodeList(alloc, source.items);
        weighted = mergeNodeLists(alloc, &weighted, &src_copy);
        step += 1;
    }
    packageNodes(alloc, &weighted);

    let code_bitwidthes = alloc.alloc(u8, frequencies.len) catch @panic("libflate: out of memory");
    let k: usize = 0;
    while (k < code_bitwidthes.len) {
        code_bitwidthes[k] = 0;
        k += 1;
    }

    let n_idx: usize = 0;
    while (n_idx < weighted.items.len) {
        const syms = weighted.items[n_idx].symbols.items;
        let s_idx: usize = 0;
        while (s_idx < syms.len) {
            code_bitwidthes[@as(usize, syms[s_idx])] += 1;
            s_idx += 1;
        }
        n_idx += 1;
    }

    freeNodeList(alloc, &weighted);
    freeNodeList(alloc, &source);
    return code_bitwidthes;
}
