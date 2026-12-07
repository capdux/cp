// DEFLATE symbol encoding/decoding (Fixed & Dynamic Huffman codecs).
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/deflate/symbol.rs`).

const std = @import("std");
import { FlateError } from "./error.cp";
import { BitReader, BitWriter } from "./bit.cp";
import { Lz77Code } from "./lz77.cp";
import {
    HuffmanCode,
    HuffmanDecoder,
    HuffmanDecoderBuilder,
    HuffmanEncoder,
    HuffmanEncoderBuilder,
} from "./huffman.cp";

pub const END_OF_BLOCK: u16 = 256;
pub const MAX_DISTANCE_CODE_COUNT: usize = 30;

pub const BITWIDTH_CODE_ORDER: [19]usize = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

const LENGTH_BASE: [29]u16 = [
    3, 4, 5, 6, 7, 8, 9, 10,
    11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115,
    131, 163, 195, 227, 258,
];

const LENGTH_EXTRA: [29]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0,
    1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4,
    5, 5, 5, 5, 0,
];

const DISTANCE_BASE: [30]u16 = [
    1, 2, 3, 4, 5, 7, 9, 13,
    17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073,
    4097, 6145, 8193, 12289, 16385, 24577,
];

const DISTANCE_EXTRA: [30]u8 = [
    0, 0, 0, 0, 1, 1, 2, 2,
    3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10,
    11, 11, 12, 12, 13, 13,
];

/// Extra bits descriptor for a DEFLATE length symbol.
pub struct ExtraBits {
    present: bool;
    bits: u8;
    extra: u16;
}

/// Distance code descriptor for a DEFLATE back-reference symbol.
pub struct DistanceBits {
    present: bool;
    code: u8;
    bits: u8;
    extra: u16;
}

/// A DEFLATE stream symbol: either `EndOfBlock` (256) or an `Lz77Code` (literal or pointer).
pub struct DeflateSymbol {
    is_eob: bool;
    lz_code: Lz77Code;

    pub static fn endOfBlock(): DeflateSymbol {
        return DeflateSymbol {
            is_eob: true,
            lz_code: Lz77Code.lit(0),
        };
    }

    pub static fn fromCode(c: Lz77Code): DeflateSymbol {
        return DeflateSymbol {
            is_eob: false,
            lz_code: c,
        };
    }

    pub fn eql(other: DeflateSymbol): bool {
        if (_.is_eob != other.is_eob) return false;
        if (_.is_eob) return true;
        return _.lz_code.eql(other.lz_code);
    }

    /// Returns the literal/length Huffman alphabet code (`0..=285`).
    pub fn symbolCode(): u16 {
        if (_.is_eob) return 256;
        if (!_.lz_code.is_pointer) return @as(u16, _.lz_code.literal);
        const length = _.lz_code.length;
        if (length <= 10) return 257 + length - 3;
        if (length <= 18) return 265 + (length - 11) / 2;
        if (length <= 34) return 269 + (length - 19) / 4;
        if (length <= 66) return 273 + (length - 35) / 8;
        if (length <= 130) return 277 + (length - 67) / 16;
        if (length <= 257) return 281 + (length - 131) / 32;
        return 285;
    }

    /// Returns the extra length bits (if any) for a pointer symbol.
    pub fn extraLength(): ExtraBits {
        if (_.is_eob || !_.lz_code.is_pointer) {
            return ExtraBits { present: false, bits: 0, extra: 0 };
        }
        const length = _.lz_code.length;
        if (length <= 10 || length == 258) {
            return ExtraBits { present: false, bits: 0, extra: 0 };
        }
        if (length <= 18) return ExtraBits { present: true, bits: 1, extra: (length - 11) % 2 };
        if (length <= 34) return ExtraBits { present: true, bits: 2, extra: (length - 19) % 4 };
        if (length <= 66) return ExtraBits { present: true, bits: 3, extra: (length - 35) % 8 };
        if (length <= 130) return ExtraBits { present: true, bits: 4, extra: (length - 67) % 16 };
        return ExtraBits { present: true, bits: 5, extra: (length - 131) % 32 };
    }

    /// Returns the distance Huffman code and extra bits (if any) for a pointer symbol.
    pub fn distanceInfo(): DistanceBits {
        if (_.is_eob || !_.lz_code.is_pointer) {
            return DistanceBits { present: false, code: 0, bits: 0, extra: 0 };
        }
        const dist = _.lz_code.backward_distance;
        if (dist <= 4) {
            return DistanceBits {
                present: true,
                code: @as(u8, @intCast(dist - 1)),
                bits: 0,
                extra: 0,
            };
        }
        let extra_bits: u8 = 1;
        let dcode: u8 = 4;
        let base: u16 = 4;
        while (@as(u32, base) * 2 < @as(u32, dist)) {
            extra_bits += 1;
            dcode += 2;
            base *= 2;
        }
        const half = base / 2;
        const delta = dist - base - 1;
        if (dist <= base + half) {
            return DistanceBits { present: true, code: dcode, bits: extra_bits, extra: delta % half };
        }
        return DistanceBits { present: true, code: dcode + 1, bits: extra_bits, extra: delta % half };
    }
}

/// Pair of literal/length and distance Huffman encoders for a DEFLATE block.
pub struct SymbolEncoder {
    literal: HuffmanEncoder;
    distance: HuffmanEncoder;

    pub fn deinit(*_) {
        _.literal.deinit();
        _.distance.deinit();
    }

    pub fn encode(writer: *BitWriter, sym: DeflateSymbol): FlateError {
        const e1 = _.literal.encode(writer, sym.symbolCode());
        if (e1.isErr()) return e1;
        const ex = sym.extraLength();
        if (ex.present) {
            const e2 = writer.writeBits(ex.bits, ex.extra);
            if (e2.isErr()) return e2;
        }
        const di = sym.distanceInfo();
        if (di.present) {
            const e3 = _.distance.encode(writer, @as(u16, di.code));
            if (e3.isErr()) return e3;
            if (di.bits > 0) {
                const e4 = writer.writeBits(di.bits, di.extra);
                if (e4.isErr()) return e4;
            }
        }
        return FlateError.ok();
    }
}

/// Result of building a `SymbolEncoder`.
pub struct SymbolEncoderResult {
    encoder: SymbolEncoder;
    err: FlateError;

    pub static fn ok(enc: SymbolEncoder): SymbolEncoderResult {
        return SymbolEncoderResult { encoder: enc, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): SymbolEncoderResult {
        return SymbolEncoderResult {
            encoder: SymbolEncoder {
                literal: HuffmanEncoder { alloc: alloc, table: .empty },
                distance: HuffmanEncoder { alloc: alloc, table: .empty },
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

/// Pair of literal/length and distance Huffman decoders for a DEFLATE block.
pub struct SymbolDecoder {
    literal: HuffmanDecoder;
    distance: HuffmanDecoder;

    pub fn deinit(*_) {
        _.literal.deinit();
        _.distance.deinit();
    }

    pub fn decodeUnchecked(reader: *BitReader): DeflateSymbol {
        let sym = _.decodeLiteralOrLength(reader);
        if (!sym.is_eob && sym.lz_code.is_pointer) {
            sym.lz_code.backward_distance = _.decodeDistance(reader);
        }
        return sym;
    }

    fn decodeLiteralOrLength(reader: *BitReader): DeflateSymbol {
        const decoded = _.literal.decodeUnchecked(reader);
        if (reader.last_err.isErr()) return DeflateSymbol.endOfBlock();
        if (decoded <= 255) {
            return DeflateSymbol.fromCode(Lz77Code.lit(@as(u8, @intCast(decoded))));
        }
        if (decoded == 256) {
            return DeflateSymbol.endOfBlock();
        }
        if (decoded == 286 || decoded == 287 || decoded > 287) {
            reader.setLastError(FlateError.invalidData("Reserved literal/length symbol 286/287 in compressed data"));
            return DeflateSymbol.endOfBlock();
        }
        const idx: usize = @as(usize, decoded - 257);
        const base = LENGTH_BASE[idx];
        const extra_bits = LENGTH_EXTRA[idx];
        const extra = reader.readBitsUnchecked(extra_bits);
        return DeflateSymbol.fromCode(Lz77Code.ptr(base + extra, 0));
    }

    fn decodeDistance(reader: *BitReader): u16 {
        const decoded: usize = @as(usize, _.distance.decodeUnchecked(reader));
        if (reader.last_err.isErr()) return 0;
        if (decoded >= MAX_DISTANCE_CODE_COUNT) {
            reader.setLastError(FlateError.invalidData("Invalid distance code >= 30 in compressed data"));
            return 0;
        }
        const base = DISTANCE_BASE[decoded];
        const extra_bits = DISTANCE_EXTRA[decoded];
        const extra = reader.readBitsUnchecked(extra_bits);
        return base + extra;
    }
}

/// Result of loading a `SymbolDecoder`.
pub struct SymbolDecoderResult {
    decoder: SymbolDecoder;
    err: FlateError;

    pub static fn ok(decoder_val: SymbolDecoder): SymbolDecoderResult {
        return SymbolDecoderResult { decoder: decoder_val, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): SymbolDecoderResult {
        return SymbolDecoderResult {
            decoder: SymbolDecoder {
                literal: HuffmanDecoder { alloc: alloc, table: .empty, safely_peek_bitwidth: 1, max_bitwidth: 0 },
                distance: HuffmanDecoder { alloc: alloc, table: .empty, safely_peek_bitwidth: 1, max_bitwidth: 0 },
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

// ============================================================================
// Fixed Huffman Codec (BTYPE = 01)
// ============================================================================

/// Builds the RFC 1951 fixed Huffman `SymbolEncoder`.
pub fn fixedHuffmanBuild(alloc: std.mem.Allocator): SymbolEncoderResult {
    let lit_b = HuffmanEncoderBuilder.new(alloc, 288);
    let s: u16 = 0;
    while (s < 144) {
        * = lit_b.setMapping(s, HuffmanCode.new(8, 0b0_0011_0000 + s));
        s += 1;
    }
    while (s < 256) {
        * = lit_b.setMapping(s, HuffmanCode.new(9, 0b1_1001_0000 + (s - 144)));
        s += 1;
    }
    while (s < 280) {
        * = lit_b.setMapping(s, HuffmanCode.new(7, s - 256));
        s += 1;
    }
    while (s < 288) {
        * = lit_b.setMapping(s, HuffmanCode.new(8, 0b0_1100_0000 + (s - 280)));
        s += 1;
    }

    let dist_b = HuffmanEncoderBuilder.new(alloc, 30);
    let d: u16 = 0;
    while (d < 30) {
        * = dist_b.setMapping(d, HuffmanCode.new(5, d));
        d += 1;
    }

    return SymbolEncoderResult.ok(SymbolEncoder {
        literal: lit_b.finish(),
        distance: dist_b.finish(),
    });
}

/// Loads the RFC 1951 fixed Huffman `SymbolDecoder`.
pub fn fixedHuffmanLoad(alloc: std.mem.Allocator): SymbolDecoderResult {
    let lit_b = HuffmanDecoderBuilder.new(alloc, 9, null, END_OF_BLOCK);
    let s: u16 = 0;
    while (s < 144) {
        const err = lit_b.setMapping(s, HuffmanCode.new(8, 0b0_0011_0000 + s));
        if (err.isErr()) {
            lit_b.deinit();
            return SymbolDecoderResult.fail(alloc, err);
        }
        s += 1;
    }
    while (s < 256) {
        const err = lit_b.setMapping(s, HuffmanCode.new(9, 0b1_1001_0000 + (s - 144)));
        if (err.isErr()) {
            lit_b.deinit();
            return SymbolDecoderResult.fail(alloc, err);
        }
        s += 1;
    }
    while (s < 280) {
        const err = lit_b.setMapping(s, HuffmanCode.new(7, s - 256));
        if (err.isErr()) {
            lit_b.deinit();
            return SymbolDecoderResult.fail(alloc, err);
        }
        s += 1;
    }
    while (s < 288) {
        const err = lit_b.setMapping(s, HuffmanCode.new(8, 0b0_1100_0000 + (s - 280)));
        if (err.isErr()) {
            lit_b.deinit();
            return SymbolDecoderResult.fail(alloc, err);
        }
        s += 1;
    }

    let dist_b = HuffmanDecoderBuilder.new(alloc, 5, lit_b.getSafelyPeekBitwidth(), null);
    let d: u16 = 0;
    while (d < 30) {
        const err = dist_b.setMapping(d, HuffmanCode.new(5, d));
        if (err.isErr()) {
            lit_b.deinit();
            dist_b.deinit();
            return SymbolDecoderResult.fail(alloc, err);
        }
        d += 1;
    }

    return SymbolDecoderResult.ok(SymbolDecoder {
        literal: lit_b.finish(),
        distance: dist_b.finish(),
    });
}

// ============================================================================
// Dynamic Huffman Codec (BTYPE = 10)
// ============================================================================

struct BitwidthCode {
    code: u8;
    bits: u8;
    extra: u8;
}

struct RunLength {
    value: u8;
    count: usize;
}

fn buildBitwidthCodes(
    alloc: std.mem.Allocator,
    codec: *const SymbolEncoder,
    literal_code_count: u16,
    distance_code_count: u16,
): std.ArrayListUnmanaged(BitwidthCode) {
    let run_lens: std.ArrayListUnmanaged(RunLength) = .empty;
    defer run_lens.deinit(alloc);

    // Literal/length widths
    let i: u16 = 0;
    while (i < literal_code_count) {
        const c = codec.literal.lookup(i).width;
        if (i > 0 && run_lens.items.len > 0 && run_lens.items[run_lens.items.len - 1].value == c) {
            run_lens.items[run_lens.items.len - 1].count += 1;
        } else {
            run_lens.append(alloc, RunLength { value: c, count: 1 }) catch @panic("libflate: out of memory");
        }
        i += 1;
    }
    // Distance widths
    let j: u16 = 0;
    while (j < distance_code_count) {
        const c = codec.distance.lookup(j).width;
        if (j > 0 && run_lens.items.len > 0 && run_lens.items[run_lens.items.len - 1].value == c) {
            run_lens.items[run_lens.items.len - 1].count += 1;
        } else {
            run_lens.append(alloc, RunLength { value: c, count: 1 }) catch @panic("libflate: out of memory");
        }
        j += 1;
    }

    let codes: std.ArrayListUnmanaged(BitwidthCode) = .empty;
    let r_idx: usize = 0;
    while (r_idx < run_lens.items.len) {
        const r = run_lens.items[r_idx];
        if (r.value == 0) {
            let c = r.count;
            while (c >= 11) {
                const n: usize = if (c < 138) c else 138;
                codes.append(alloc, BitwidthCode { code: 18, bits: 7, extra: @as(u8, @intCast(n - 11)) }) catch @panic("libflate: out of memory");
                c -= n;
            }
            if (c >= 3) {
                codes.append(alloc, BitwidthCode { code: 17, bits: 3, extra: @as(u8, @intCast(c - 3)) }) catch @panic("libflate: out of memory");
                c = 0;
            }
            let z: usize = 0;
            while (z < c) {
                codes.append(alloc, BitwidthCode { code: 0, bits: 0, extra: 0 }) catch @panic("libflate: out of memory");
                z += 1;
            }
        } else {
            codes.append(alloc, BitwidthCode { code: r.value, bits: 0, extra: 0 }) catch @panic("libflate: out of memory");
            let c = r.count - 1;
            while (c >= 3) {
                const n: usize = if (c < 6) c else 6;
                codes.append(alloc, BitwidthCode { code: 16, bits: 2, extra: @as(u8, @intCast(n - 3)) }) catch @panic("libflate: out of memory");
                c -= n;
            }
            let k: usize = 0;
            while (k < c) {
                codes.append(alloc, BitwidthCode { code: r.value, bits: 0, extra: 0 }) catch @panic("libflate: out of memory");
                k += 1;
            }
        }
        r_idx += 1;
    }
    return codes;
}

/// Builds a frequency-optimal dynamic Huffman `SymbolEncoder` from `symbols`.
pub fn dynamicHuffmanBuild(alloc: std.mem.Allocator, symbols: []const DeflateSymbol): SymbolEncoderResult {
    let literal_counts: [286]usize = [0; 286];
    let distance_counts: [30]usize = [0; 30];
    let empty_distance = true;

    let i: usize = 0;
    while (i < symbols.len) {
        const sym = symbols[i];
        literal_counts[@as(usize, sym.symbolCode())] += 1;
        const di = sym.distanceInfo();
        if (di.present) {
            empty_distance = false;
            distance_counts[@as(usize, di.code)] += 1;
        }
        i += 1;
    }
    if (empty_distance) {
        // Dummy value avoids empty distance table issue (libflate issue #23)
        distance_counts[0] = 1;
    }

    const lit_res = HuffmanEncoderBuilder.fromFrequencies(alloc, literal_counts[0..286], 15);
    if (lit_res.isErr()) return SymbolEncoderResult.fail(alloc, lit_res.err);
    const dist_res = HuffmanEncoderBuilder.fromFrequencies(alloc, distance_counts[0..30], 15);
    if (dist_res.isErr()) {
        let lit_enc = lit_res.encoder;
        lit_enc.deinit();
        return SymbolEncoderResult.fail(alloc, dist_res.err);
    }

    return SymbolEncoderResult.ok(SymbolEncoder {
        literal: lit_res.encoder,
        distance: dist_res.encoder,
    });
}

/// Serializes a dynamic Huffman `SymbolEncoder` header into `writer`.
pub fn dynamicHuffmanSave(
    alloc: std.mem.Allocator,
    writer: *BitWriter,
    codec: *const SymbolEncoder,
): FlateError {
    const lit_max: u16 = (codec.literal.usedMaxSymbol() orelse 0) + 1;
    const literal_code_count: u16 = if (lit_max < 257) 257 else lit_max;
    const dist_max: u16 = (codec.distance.usedMaxSymbol() orelse 0) + 1;
    const distance_code_count: u16 = if (dist_max < 1) 1 else dist_max;

    let codes = buildBitwidthCodes(alloc, codec, literal_code_count, distance_code_count);
    defer codes.deinit(alloc);

    let code_counts: [19]usize = [0; 19];
    let i: usize = 0;
    while (i < codes.items.len) {
        code_counts[@as(usize, codes.items[i].code)] += 1;
        i += 1;
    }

    const bw_res = HuffmanEncoderBuilder.fromFrequencies(alloc, code_counts[0..19], 7);
    if (bw_res.isErr()) return bw_res.err;
    let bitwidth_encoder = bw_res.encoder;
    defer bitwidth_encoder.deinit();

    let bw_count: u16 = 4;
    let rev: usize = 19;
    while (rev > 0) {
        rev -= 1;
        const ord_idx = BITWIDTH_CODE_ORDER[rev];
        if (code_counts[ord_idx] != 0 && bitwidth_encoder.lookup(@as(u16, @intCast(ord_idx))).width > 0) {
            const candidate: u16 = @as(u16, @intCast(rev + 1));
            if (candidate > bw_count) bw_count = candidate;
            break;
        }
    }

    let err = writer.writeBits(5, literal_code_count - 257);
    if (err.isErr()) return err;
    err = writer.writeBits(5, distance_code_count - 1);
    if (err.isErr()) return err;
    err = writer.writeBits(4, bw_count - 4);
    if (err.isErr()) return err;

    let k: usize = 0;
    while (k < @as(usize, bw_count)) {
        const ord_idx = BITWIDTH_CODE_ORDER[k];
        const w: u16 = if (code_counts[ord_idx] == 0) 0 else @as(u16, bitwidth_encoder.lookup(@as(u16, @intCast(ord_idx))).width);
        err = writer.writeBits(3, w);
        if (err.isErr()) return err;
        k += 1;
    }

    let c_idx: usize = 0;
    while (c_idx < codes.items.len) {
        const bc = codes.items[c_idx];
        err = bitwidth_encoder.encode(writer, @as(u16, bc.code));
        if (err.isErr()) return err;
        if (bc.bits > 0) {
            err = writer.writeBits(bc.bits, @as(u16, bc.extra));
            if (err.isErr()) return err;
        }
        c_idx += 1;
    }
    return FlateError.ok();
}

fn appendLoadedBitwidthes(
    alloc: std.mem.Allocator,
    reader: *BitReader,
    code: u16,
    last: u8?,
    out: *std.ArrayListUnmanaged(u8),
): FlateError {
    if (code <= 15) {
        out.append(alloc, @as(u8, @intCast(code))) catch return FlateError.outOfMemory();
        return FlateError.ok();
    }
    if (code == 16) {
        const r = reader.readBits(2);
        if (r.isErr()) return r.err;
        const prev = last orelse return FlateError.invalidData("No preceding value for code 16");
        const count: usize = @as(usize, r.value) + 3;
        let i: usize = 0;
        while (i < count) {
            out.append(alloc, prev) catch return FlateError.outOfMemory();
            i += 1;
        }
        return FlateError.ok();
    }
    if (code == 17) {
        const r = reader.readBits(3);
        if (r.isErr()) return r.err;
        const zeros: usize = @as(usize, r.value) + 3;
        let i: usize = 0;
        while (i < zeros) {
            out.append(alloc, 0) catch return FlateError.outOfMemory();
            i += 1;
        }
        return FlateError.ok();
    }
    if (code == 18) {
        const r = reader.readBits(7);
        if (r.isErr()) return r.err;
        const zeros: usize = @as(usize, r.value) + 11;
        let i: usize = 0;
        while (i < zeros) {
            out.append(alloc, 0) catch return FlateError.outOfMemory();
            i += 1;
        }
        return FlateError.ok();
    }
    return FlateError.invalidData("Invalid bitwidth code > 18");
}

/// Loads a dynamic Huffman `SymbolDecoder` from `reader`.
pub fn dynamicHuffmanLoad(alloc: std.mem.Allocator, reader: *BitReader): SymbolDecoderResult {
    const r_hlit = reader.readBits(5);
    if (r_hlit.isErr()) return SymbolDecoderResult.fail(alloc, r_hlit.err);
    const literal_code_count: usize = @as(usize, r_hlit.value) + 257;

    const r_hdist = reader.readBits(5);
    if (r_hdist.isErr()) return SymbolDecoderResult.fail(alloc, r_hdist.err);
    const distance_code_count: usize = @as(usize, r_hdist.value) + 1;

    const r_hclen = reader.readBits(4);
    if (r_hclen.isErr()) return SymbolDecoderResult.fail(alloc, r_hclen.err);
    const bitwidth_code_count: usize = @as(usize, r_hclen.value) + 4;

    if (distance_code_count > MAX_DISTANCE_CODE_COUNT) {
        return SymbolDecoderResult.fail(alloc, FlateError.invalidData("HDIST exceeds maximum distance code count (30)"));
    }

    let bw_bitwidthes: [19]u8 = [0; 19];
    let i: usize = 0;
    while (i < bitwidth_code_count) {
        const rb = reader.readBits(3);
        if (rb.isErr()) return SymbolDecoderResult.fail(alloc, rb.err);
        bw_bitwidthes[BITWIDTH_CODE_ORDER[i]] = @as(u8, @intCast(rb.value));
        i += 1;
    }

    const bw_dec_res = HuffmanDecoderBuilder.fromBitwidthes(alloc, bw_bitwidthes[0..19], 1, null);
    if (bw_dec_res.isErr()) return SymbolDecoderResult.fail(alloc, bw_dec_res.err);
    let bw_decoder = bw_dec_res.decoder;
    defer bw_decoder.deinit();

    let all_bitwidthes: std.ArrayListUnmanaged(u8) = .empty;
    defer all_bitwidthes.deinit(alloc);

    const total_needed = literal_code_count + distance_code_count;
    while (all_bitwidthes.items.len < total_needed) {
        const dec_r = bw_decoder.decode(reader);
        if (dec_r.isErr()) return SymbolDecoderResult.fail(alloc, dec_r.err);
        const last: u8? = if (all_bitwidthes.items.len > 0) all_bitwidthes.items[all_bitwidthes.items.len - 1] else null;
        const app_err = appendLoadedBitwidthes(alloc, reader, dec_r.symbol, last, &all_bitwidthes);
        if (app_err.isErr()) return SymbolDecoderResult.fail(alloc, app_err);
    }

    if (all_bitwidthes.items.len > total_needed) {
        return SymbolDecoderResult.fail(alloc, FlateError.invalidData("Length of distance_code_bitwidthes is too large"));
    }

    const lit_slice = all_bitwidthes.items[0..literal_code_count];
    const dist_slice = all_bitwidthes.items[literal_code_count..total_needed];

    const lit_dec_res = HuffmanDecoderBuilder.fromBitwidthes(alloc, lit_slice, null, END_OF_BLOCK);
    if (lit_dec_res.isErr()) return SymbolDecoderResult.fail(alloc, lit_dec_res.err);
    let lit_dec = lit_dec_res.decoder;

    const dist_dec_res = HuffmanDecoderBuilder.fromBitwidthes(alloc, dist_slice, lit_dec.getSafelyPeekBitwidth(), null);
    if (dist_dec_res.isErr()) {
        lit_dec.deinit();
        return SymbolDecoderResult.fail(alloc, dist_dec_res.err);
    }

    return SymbolDecoderResult.ok(SymbolDecoder {
        literal: lit_dec,
        distance: dist_dec_res.decoder,
    });
}
