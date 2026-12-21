// DEFLATE (RFC 1951) encoder and decoder.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/deflate/mod.rs`, `encode.rs`, `decode.rs`).

const std = @import("std");
import { FlateError, ReadResult, ByteReader, ByteWriter } from "./error.cp";
import { Finish } from "./finish.cp";
import { BitReader, BitWriter } from "./bit.cp";
import { Lz77Code, Lz77Encoder, Lz77EncoderMode, Lz77Decoder, MAX_WINDOW_SIZE } from "./lz77.cp";
import {
    DeflateSymbol,
    SymbolDecoder,
    fixedHuffmanBuild,
    fixedHuffmanLoad,
    dynamicHuffmanBuild,
    dynamicHuffmanSave,
    dynamicHuffmanLoad,
} from "./deflate_symbol.cp";

/// The default size of a DEFLATE block (1 MiB).
pub const DEFAULT_BLOCK_SIZE: usize = 1024 * 1024;

/// Maximum size of a single non-compressed (stored) DEFLATE block (65,535 bytes).
pub const MAX_NON_COMPRESSED_BLOCK_SIZE: usize = 0xFFFF;

/// Maximum number of decoded-but-unread bytes buffered internally before yielding output.
pub const MAX_INTERNAL_BUFFER: usize = 64 * 1024;

/// RFC 1951 DEFLATE block type (`BTYPE`).
pub enum BlockType {
    Raw,
    Fixed,
    Dynamic,
}

fn blockTypeBits(bt: BlockType): u16 {
    return match (bt) {
        BlockType.Raw => 0b00,
        BlockType.Fixed => 0b01,
        BlockType.Dynamic => 0b10,
    };
}

/// Options for a DEFLATE encoder.
pub struct DeflateEncodeOptions {
    block_size: usize;
    dynamic_huffman: bool;
    use_lz77: bool;
    lz77_mode: Lz77EncoderMode;
    lz77_window_size: u16;

    /// Makes a default `DeflateEncodeOptions` instance (1 MiB blocks, dynamic Huffman, default LZ77).
    pub static fn new(): DeflateEncodeOptions {
        return DeflateEncodeOptions {
            block_size: DEFAULT_BLOCK_SIZE,
            dynamic_huffman: true,
            use_lz77: true,
            lz77_mode: Lz77EncoderMode.Default,
            lz77_window_size: MAX_WINDOW_SIZE,
        };
    }

    /// Configures LZ77 mode and window size.
    pub static fn withLz77(mode: Lz77EncoderMode, window_size: u16): DeflateEncodeOptions {
        return DeflateEncodeOptions {
            block_size: DEFAULT_BLOCK_SIZE,
            dynamic_huffman: true,
            use_lz77: true,
            lz77_mode: mode,
            lz77_window_size: window_size,
        };
    }

    /// Disables LZ77 compression (emits raw stored blocks `BTYPE=00`).
    pub fn noCompression(): DeflateEncodeOptions {
        return DeflateEncodeOptions {
            block_size: _.block_size,
            dynamic_huffman: _.dynamic_huffman,
            use_lz77: false,
            lz77_mode: _.lz77_mode,
            lz77_window_size: _.lz77_window_size,
        };
    }

    /// Sets the target DEFLATE block size hint.
    pub fn blockSize(size: usize): DeflateEncodeOptions {
        return DeflateEncodeOptions {
            block_size: size,
            dynamic_huffman: _.dynamic_huffman,
            use_lz77: _.use_lz77,
            lz77_mode: _.lz77_mode,
            lz77_window_size: _.lz77_window_size,
        };
    }

    /// Uses RFC 1951 fixed Huffman codes (`BTYPE=01`) instead of dynamic Huffman codes.
    pub fn fixedHuffmanCodes(): DeflateEncodeOptions {
        return DeflateEncodeOptions {
            block_size: _.block_size,
            dynamic_huffman: false,
            use_lz77: _.use_lz77,
            lz77_mode: _.lz77_mode,
            lz77_window_size: _.lz77_window_size,
        };
    }

    pub fn getBlockType(): BlockType {
        if (!_.use_lz77) return BlockType.Raw;
        if (_.dynamic_huffman) return BlockType.Dynamic;
        return BlockType.Fixed;
    }

    pub fn getBlockSize(): usize {
        if (!_.use_lz77) {
            return if (_.block_size < MAX_NON_COMPRESSED_BLOCK_SIZE) _.block_size else MAX_NON_COMPRESSED_BLOCK_SIZE;
        }
        return _.block_size;
    }
}

/// DEFLATE encoder (RFC 1951).
pub struct DeflateEncoder {
    alloc: std.mem.Allocator;
    writer: BitWriter;
    block_type: BlockType;
    block_size: usize;
    raw_buf: std.ArrayListUnmanaged(u8);
    lz77: Lz77Encoder;
    lz_codes: std.ArrayListUnmanaged(Lz77Code);
    sym_buf: std.ArrayListUnmanaged(DeflateSymbol);
    original_size: usize;
    finished: bool;

    /// Makes a new `DeflateEncoder` with default options writing to an internal `ByteWriter`.
    pub static fn new(alloc: std.mem.Allocator): DeflateEncoder {
        return DeflateEncoder.withOptions(alloc, DeflateEncodeOptions.new());
    }

    /// Makes a new `DeflateEncoder` with custom `DeflateEncodeOptions`.
    pub static fn withOptions(alloc: std.mem.Allocator, options: DeflateEncodeOptions): DeflateEncoder {
        const lz = if (@intFromEnum(options.lz77_mode) == @intFromEnum(Lz77EncoderMode.NoCompression))
            Lz77Encoder.noCompressionNew(alloc)
        else
            Lz77Encoder.withWindowSize(alloc, options.lz77_window_size);

        return DeflateEncoder {
            alloc: alloc,
            writer: BitWriter.new(ByteWriter.init(alloc)),
            block_type: options.getBlockType(),
            block_size: options.getBlockSize(),
            raw_buf: .empty,
            lz77: lz,
            lz_codes: .empty,
            sym_buf: .empty,
            original_size: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        if (!_.finished) {
            _.writer.deinit();
        }
        _.raw_buf.deinit(_.alloc);
        _.lz77.deinit();
        _.lz_codes.deinit(_.alloc);
        _.sym_buf.deinit(_.alloc);
    }

    /// Writes `buf` into the DEFLATE encoder, flushing full blocks as needed.
    pub fn writeAll(*_, buf: []const u8): FlateError {
        if (@intFromEnum(_.block_type) == @intFromEnum(BlockType.Raw)) {
            _.raw_buf.appendSlice(_.alloc, buf) catch return FlateError.outOfMemory();
            while (_.raw_buf.items.len >= _.block_size) {
                const err = _.flushBlock(false);
                if (err.isErr()) return err;
            }
            return FlateError.ok();
        }
        _.original_size += buf.len;
        _.lz_codes.clearRetainingCapacity();
        _.lz77.encode(buf, &_.lz_codes);
        let i: usize = 0;
        while (i < _.lz_codes.items.len) {
            _.sym_buf.append(_.alloc, DeflateSymbol.fromCode(_.lz_codes.items[i])) catch return FlateError.outOfMemory();
            i += 1;
        }
        while (_.original_size >= _.block_size) {
            const err = _.flushBlock(false);
            if (err.isErr()) return err;
        }
        return FlateError.ok();
    }

    /// Flushes buffered data as a non-final DEFLATE block.
    pub fn flush(*_): FlateError {
        const err = _.flushBlock(false);
        if (err.isErr()) return err;
        return _.writer.asInnerMut().flush();
    }

    /// Performs a `Z_SYNC_FLUSH` (flushes current block + appends an empty raw block `00 00 FF FF`).
    pub fn zlibSyncFlush(*_): FlateError {
        let err = _.flushBlock(false);
        if (err.isErr()) return err;
        err = _.writer.writeBit(false);
        if (err.isErr()) return err;
        err = _.writer.writeBits(2, blockTypeBits(BlockType.Raw));
        if (err.isErr()) return err;
        err = _.writer.flush();
        if (err.isErr()) return err;
        const sync_tail: [4]u8 = [0, 0, 255, 255];
        err = _.writer.writeRawBytes(sync_tail[0..4]);
        if (err.isErr()) return err;
        return _.writer.asInnerMut().flush();
    }

    fn flushBlock(*_, is_final: bool): FlateError {
        let err = _.writer.writeBit(is_final);
        if (err.isErr()) return err;
        err = _.writer.writeBits(2, blockTypeBits(_.block_type));
        if (err.isErr()) return err;

        if (@intFromEnum(_.block_type) == @intFromEnum(BlockType.Raw)) {
            const size: usize = if (_.raw_buf.items.len < MAX_NON_COMPRESSED_BLOCK_SIZE)
                _.raw_buf.items.len
            else
                MAX_NON_COMPRESSED_BLOCK_SIZE;
            err = _.writer.flush();
            if (err.isErr()) return err;
            const len16: u16 = @as(u16, @intCast(size));
            const nlen16: u16 = ~len16;
            const hdr: [4]u8 = [
                @as(u8, @truncate(len16)),
                @as(u8, @truncate(len16 >> 8)),
                @as(u8, @truncate(nlen16)),
                @as(u8, @truncate(nlen16 >> 8)),
            ];
            err = _.writer.writeRawBytes(hdr[0..4]);
            if (err.isErr()) return err;
            if (size > 0) {
                err = _.writer.writeRawBytes(_.raw_buf.items[0..size]);
                if (err.isErr()) return err;
                const rem = _.raw_buf.items.len - size;
                let k: usize = 0;
                while (k < rem) {
                    _.raw_buf.items[k] = _.raw_buf.items[size + k];
                    k += 1;
                }
                _.raw_buf.items.len = rem;
            }
            return FlateError.ok();
        }

        // Fixed or Dynamic compressed block
        _.lz_codes.clearRetainingCapacity();
        _.lz77.flush(&_.lz_codes);
        let c_idx: usize = 0;
        while (c_idx < _.lz_codes.items.len) {
            _.sym_buf.append(_.alloc, DeflateSymbol.fromCode(_.lz_codes.items[c_idx])) catch return FlateError.outOfMemory();
            c_idx += 1;
        }
        _.sym_buf.append(_.alloc, DeflateSymbol.endOfBlock()) catch return FlateError.outOfMemory();

        const is_dynamic = @intFromEnum(_.block_type) == @intFromEnum(BlockType.Dynamic);
        const enc_res = if (is_dynamic)
            dynamicHuffmanBuild(_.alloc, _.sym_buf.items)
        else
            fixedHuffmanBuild(_.alloc);
        if (enc_res.isErr()) return enc_res.err;
        let sym_enc = enc_res.encoder;
        defer sym_enc.deinit();

        if (is_dynamic) {
            err = dynamicHuffmanSave(_.alloc, &_.writer, &sym_enc);
            if (err.isErr()) return err;
        }

        let s_idx: usize = 0;
        while (s_idx < _.sym_buf.items.len) {
            err = sym_enc.encode(&_.writer, _.sym_buf.items[s_idx]);
            if (err.isErr()) return err;
            s_idx += 1;
        }
        _.sym_buf.clearRetainingCapacity();
        _.original_size = 0;
        return FlateError.ok();
    }

    /// Finishes the DEFLATE stream (emitting the final block and flushing bits)
    /// and returns a `Finish` owning the encoded `ByteWriter`.
    pub fn finish(*_): Finish {
        let err = _.flushBlock(true);
        if (err.isOk()) {
            err = _.writer.flush();
        }
        _.finished = true;
        return Finish.new(_.writer.intoInner(), err);
    }
}

/// DEFLATE decoder (RFC 1951).
pub struct DeflateDecoder {
    alloc: std.mem.Allocator;
    bit_reader: BitReader;
    lz77_decoder: Lz77Decoder;
    has_block_decoder: bool;
    block_decoder: SymbolDecoder;
    eos: bool;

    /// Makes a new `DeflateDecoder` reading from a borrowed slice `data`.
    pub static fn new(alloc: std.mem.Allocator, data: []const u8): DeflateDecoder {
        return DeflateDecoder.fromBitReader(alloc, BitReader.new(ByteReader.fromSlice(alloc, data)));
    }

    /// Makes a new `DeflateDecoder` wrapping an existing `BitReader`.
    pub static fn fromBitReader(alloc: std.mem.Allocator, br: BitReader): DeflateDecoder {
        return DeflateDecoder {
            alloc: alloc,
            bit_reader: br,
            lz77_decoder: Lz77Decoder.new(alloc),
            has_block_decoder: false,
            block_decoder: SymbolDecoder {
                literal: undefined,
                distance: undefined,
            },
            eos: false,
        };
    }

    pub fn deinit(*_) {
        if (_.has_block_decoder) {
            _.block_decoder.deinit();
            _.has_block_decoder = false;
        }
        _.lz77_decoder.deinit();
        _.bit_reader.deinit();
    }

    /// Returns the data that has been decoded but has not yet been read.
    pub fn unreadDecodedData(): []const u8 {
        return _.lz77_decoder.buffer();
    }

    /// Resets the decoder state (used by `gzip.MultiDecoder` between members).
    pub fn reset(*_) {
        _.bit_reader.reset();
        _.lz77_decoder.clear();
        if (_.has_block_decoder) {
            _.block_decoder.deinit();
            _.has_block_decoder = false;
        }
        _.eos = false;
    }

    /// Returns a mutable pointer to the inner `ByteReader`.
    pub fn asInnerMut(*_): *ByteReader {
        return _.bit_reader.asInnerMut();
    }

    fn readNonCompressedBlock(*_): FlateError {
        _.bit_reader.reset();
        let hdr: [4]u8 = [0; 4];
        const err = _.bit_reader.asInnerMut().readExact(hdr[0..4]);
        if (err.isErr()) return err;
        const len: u16 = @as(u16, hdr[0]) | (@as(u16, hdr[1]) << 8);
        const nlen: u16 = @as(u16, hdr[2]) | (@as(u16, hdr[3]) << 8);
        if (~len != nlen) {
            return FlateError.invalidData("LEN is not the one's complement of NLEN");
        }
        if (len > 0) {
            const count: usize = @as(usize, len);
            let tmp = unsafe { _.alloc.alloc(u8, count) } catch return FlateError.outOfMemory();
            defer { unsafe { _.alloc.free(tmp); } }
            const r_err = _.bit_reader.asInnerMut().readExact(tmp);
            if (r_err.isErr()) return r_err;
            _.lz77_decoder.extendFromSlice(tmp);
        }
        return FlateError.ok();
    }

    fn readCompressedBlock(*_): FlateError {
        while (true) {
            const s = _.block_decoder.decodeUnchecked(&_.bit_reader);
            const br_err = _.bit_reader.checkLastError();
            if (br_err.isErr()) return br_err;
            if (s.is_eob) {
                _.block_decoder.deinit();
                _.has_block_decoder = false;
                break;
            }
            const lz_err = _.lz77_decoder.decode(s.lz_code);
            if (lz_err.isErr()) return lz_err;
            if (_.lz77_decoder.buffer().len >= MAX_INTERNAL_BUFFER) {
                break;
            }
        }
        return FlateError.ok();
    }

    /// Reads up to `out.len` decompressed bytes into `out`.
    pub fn read(*_, out: []u8): ReadResult {
        while (true) {
            if (_.lz77_decoder.buffer().len > 0) {
                return _.lz77_decoder.read(out);
            }
            if (_.has_block_decoder) {
                const err = _.readCompressedBlock();
                if (err.isErr()) return ReadResult.fail(err);
                continue;
            }
            if (_.eos) {
                return ReadResult.ok(0);
            }
            const r_final = _.bit_reader.readBit();
            if (r_final.isErr()) return ReadResult.fail(r_final.err);
            const r_btype = _.bit_reader.readBits(2);
            if (r_btype.isErr()) return ReadResult.fail(r_btype.err);
            _.eos = r_final.value != 0;

            if (r_btype.value == 0b00) {
                const err = _.readNonCompressedBlock();
                if (err.isErr()) return ReadResult.fail(err);
            } else if (r_btype.value == 0b01) {
                const dec_res = fixedHuffmanLoad(_.alloc);
                if (dec_res.isErr()) return ReadResult.fail(dec_res.err);
                _.block_decoder = dec_res.decoder;
                _.has_block_decoder = true;
                const err = _.readCompressedBlock();
                if (err.isErr()) return ReadResult.fail(err);
            } else if (r_btype.value == 0b10) {
                const dec_res = dynamicHuffmanLoad(_.alloc, &_.bit_reader);
                if (dec_res.isErr()) return ReadResult.fail(dec_res.err);
                _.block_decoder = dec_res.decoder;
                _.has_block_decoder = true;
                const err = _.readCompressedBlock();
                if (err.isErr()) return ReadResult.fail(err);
            } else {
                return ReadResult.fail(FlateError.invalidData("btype 0b11 of DEFLATE is reserved (error) value"));
            }
        }
    }

    /// Reads all remaining decompressed bytes into `out_buf`.
    pub fn readToEnd(*_, out_buf: *std.ArrayListUnmanaged(u8)): FlateError {
        let chunk: [4096]u8 = [0; 4096];
        while (true) {
            const rr = _.read(chunk[0..4096]);
            if (rr.isErr()) return rr.err;
            if (rr.n == 0) break;
            out_buf.appendSlice(_.alloc, chunk[0..rr.n]) catch return FlateError.outOfMemory();
        }
        return FlateError.ok();
    }
}

/// One-shot convenience helper: compresses `input` using default DEFLATE options.
pub fn deflateCompress(alloc: std.mem.Allocator, input: []const u8): Finish {
    return deflateCompressWithOptions(alloc, input, DeflateEncodeOptions.new());
}

/// One-shot convenience helper: compresses `input` using custom `DeflateEncodeOptions`.
pub fn deflateCompressWithOptions(
    alloc: std.mem.Allocator,
    input: []const u8,
    options: DeflateEncodeOptions,
): Finish {
    let enc = DeflateEncoder.withOptions(alloc, options);
    defer enc.deinit();
    const w_err = enc.writeAll(input);
    if (w_err.isErr()) {
        let fin = enc.finish();
        fin.err = w_err;
        return fin;
    }
    return enc.finish();
}

/// One-shot convenience helper: decompresses a raw DEFLATE stream into `out_buf`.
pub fn deflateDecompress(
    alloc: std.mem.Allocator,
    input: []const u8,
    out_buf: *std.ArrayListUnmanaged(u8),
): FlateError {
    let ddec = DeflateDecoder.new(alloc, input);
    defer ddec.deinit();
    return ddec.readToEnd(out_buf);
}
