// Non-blocking transactional DEFLATE, ZLIB, and GZIP decoders.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/non_blocking/*`).

const std = @import("std");
import { FlateError, ReadResult, ByteReader } from "./error.cp";
import { Adler32, Crc32 } from "./checksum.cp";
import { BitReader, BitReaderState } from "./bit.cp";
import { Lz77Decoder } from "./lz77.cp";
import { SymbolDecoder, fixedHuffmanLoad, dynamicHuffmanLoad } from "./deflate_symbol.cp";
import { MAX_INTERNAL_BUFFER } from "./deflate.cp";
import { ZlibHeader, ZlibHeaderResult, Lz77WindowSize, ZlibCompressionLevel } from "./zlib.cp";
import { GzipHeader, GzipTrailer } from "./gzip.cp";

/// Transactional bit reader supporting atomic rollback on `WouldBlock`.
///
/// When `startTransaction()` is called, both the `BitReaderState` and the
/// underlying `ByteReader` read cursor (`pos`) are saved. If a multi-bit or
/// multi-byte read hits `WouldBlock`, `abortTransaction()` rewinds both to
/// the exact savepoint so the next `read()` call retries cleanly once more
/// input bytes are fed via `feed()`.
pub struct TransactionalBitReader {
    bit_reader: BitReader;
    saved_bit_state: BitReaderState;
    saved_byte_pos: usize;
    in_transaction: bool;

    pub static fn new(alloc: std.mem.Allocator): TransactionalBitReader {
        const br = BitReader.new(ByteReader.streaming(alloc));
        return TransactionalBitReader {
            bit_reader: br,
            saved_bit_state: br.state(),
            saved_byte_pos: 0,
            in_transaction: false,
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): TransactionalBitReader {
        const br = BitReader.new(ByteReader.fromSlice(alloc, data));
        return TransactionalBitReader {
            bit_reader: br,
            saved_bit_state: br.state(),
            saved_byte_pos: 0,
            in_transaction: false,
        };
    }

    pub fn deinit(*_) {
        _.bit_reader.deinit();
    }

    pub fn feed(*_, chunk: []const u8) {
        _.bit_reader.asInnerMut().feed(chunk);
    }

    pub fn setEof(*_) {
        _.bit_reader.asInnerMut().setEof();
    }

    pub fn startTransaction(*_) {
        std.debug.assert(!_.in_transaction);
        _.in_transaction = true;
        _.saved_bit_state = _.bit_reader.state();
        _.saved_byte_pos = _.bit_reader.asInnerMut().pos;
    }

    pub fn commitTransaction(*_) {
        _.in_transaction = false;
    }

    pub fn abortTransaction(*_) {
        _.in_transaction = false;
        _.bit_reader.restoreState(_.saved_bit_state);
        _.bit_reader.asInnerMut().pos = _.saved_byte_pos;
    }

    pub fn bitReaderMut(*_): *BitReader {
        return &_.bit_reader;
    }

    pub fn byteReaderMut(*_): *ByteReader {
        return _.bit_reader.asInnerMut();
    }
}

enum NbDeflateState {
    ReadBlockHeader,
    ReadNonCompressedBlockLen,
    ReadNonCompressedBlock,
    LoadFixedHuffmanCode,
    LoadDynamicHuffmanCode,
    DecodeBlock,
}

/// Non-blocking DEFLATE decoder supporting incremental chunk feeding and `WouldBlock`.
pub struct NonBlockingDeflateDecoder {
    alloc: std.mem.Allocator;
    state: NbDeflateState;
    eos: bool;
    raw_len: u16;
    bit_reader: TransactionalBitReader;
    lz77_decoder: Lz77Decoder;
    has_symbol_decoder: bool;
    symbol_decoder: SymbolDecoder;
    block_eob: bool;

    /// Creates a streaming non-blocking DEFLATE decoder (feed chunks via `feed()`, end via `setEof()`).
    pub static fn new(alloc: std.mem.Allocator): NonBlockingDeflateDecoder {
        return NonBlockingDeflateDecoder {
            alloc: alloc,
            state: NbDeflateState.ReadBlockHeader,
            eos: false,
            raw_len: 0,
            bit_reader: TransactionalBitReader.new(alloc),
            lz77_decoder: Lz77Decoder.new(alloc),
            has_symbol_decoder: false,
            symbol_decoder: SymbolDecoder { literal: undefined, distance: undefined },
            block_eob: false,
        };
    }

    /// Creates a non-blocking DEFLATE decoder pre-loaded with a complete slice.
    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): NonBlockingDeflateDecoder {
        return NonBlockingDeflateDecoder {
            alloc: alloc,
            state: NbDeflateState.ReadBlockHeader,
            eos: false,
            raw_len: 0,
            bit_reader: TransactionalBitReader.fromSlice(alloc, data),
            lz77_decoder: Lz77Decoder.new(alloc),
            has_symbol_decoder: false,
            symbol_decoder: SymbolDecoder { literal: undefined, distance: undefined },
            block_eob: false,
        };
    }

    pub fn deinit(*_) {
        if (_.has_symbol_decoder) {
            _.symbol_decoder.deinit();
            _.has_symbol_decoder = false;
        }
        _.lz77_decoder.deinit();
        _.bit_reader.deinit();
    }

    pub fn feed(*_, chunk: []const u8) {
        _.bit_reader.feed(chunk);
    }

    pub fn setEof(*_) {
        _.bit_reader.setEof();
    }

    pub fn txBitReaderMut(*_): *TransactionalBitReader {
        return &_.bit_reader;
    }

    fn decodeSymbolsStep(*_): FlateError {
        if (_.block_eob) return FlateError.ok();
        while (true) {
            _.bit_reader.startTransaction();
            const s = _.symbol_decoder.decodeUnchecked(_.bit_reader.bitReaderMut());
            const err = _.bit_reader.bitReaderMut().checkLastError();
            if (err.isErr()) {
                _.bit_reader.abortTransaction();
                if (err.isWouldBlock()) return FlateError.ok();
                return err;
            }
            _.bit_reader.commitTransaction();

            if (s.is_eob) {
                _.block_eob = true;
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

    /// Reads up to `out.len` decompressed bytes, or returns `WouldBlock` if more input is needed.
    pub fn read(*_, out: []u8): ReadResult {
        while (true) {
            if (@intFromEnum(_.state) == @intFromEnum(NbDeflateState.ReadBlockHeader)) {
                _.bit_reader.startTransaction();
                const rf = _.bit_reader.bitReaderMut().readBit();
                if (rf.isErr()) {
                    _.bit_reader.abortTransaction();
                    return ReadResult.fail(rf.err);
                }
                const rt = _.bit_reader.bitReaderMut().readBits(2);
                if (rt.isErr()) {
                    _.bit_reader.abortTransaction();
                    return ReadResult.fail(rt.err);
                }
                _.bit_reader.commitTransaction();
                _.eos = rf.value != 0;
                _.block_eob = false;
                if (rt.value == 0b00) {
                    _.state = NbDeflateState.ReadNonCompressedBlockLen;
                } else if (rt.value == 0b01) {
                    _.state = NbDeflateState.LoadFixedHuffmanCode;
                } else if (rt.value == 0b10) {
                    _.state = NbDeflateState.LoadDynamicHuffmanCode;
                } else {
                    return ReadResult.fail(FlateError.invalidData("btype 0b11 of DEFLATE is reserved"));
                }
            } else if (@intFromEnum(_.state) == @intFromEnum(NbDeflateState.ReadNonCompressedBlockLen)) {
                _.bit_reader.startTransaction();
                _.bit_reader.bitReaderMut().reset();
                let hdr: [4]u8 = [0; 4];
                const err = _.bit_reader.byteReaderMut().readExact(hdr[0..4]);
                if (err.isErr()) {
                    _.bit_reader.abortTransaction();
                    return ReadResult.fail(err);
                }
                const len: u16 = @as(u16, hdr[0]) | (@as(u16, hdr[1]) << 8);
                const nlen: u16 = @as(u16, hdr[2]) | (@as(u16, hdr[3]) << 8);
                if (~len != nlen) {
                    _.bit_reader.abortTransaction();
                    return ReadResult.fail(FlateError.invalidData("LEN is not one's complement of NLEN"));
                }
                _.bit_reader.commitTransaction();
                _.raw_len = len;
                _.state = NbDeflateState.ReadNonCompressedBlock;
            } else if (@intFromEnum(_.state) == @intFromEnum(NbDeflateState.ReadNonCompressedBlock)) {
                if (_.raw_len == 0) {
                    if (_.eos) return ReadResult.ok(0);
                    _.state = NbDeflateState.ReadBlockHeader;
                } else {
                    const max_take: usize = if (out.len < @as(usize, _.raw_len)) out.len else @as(usize, _.raw_len);
                    const rr = _.bit_reader.byteReaderMut().read(out[0..max_take]);
                    if (rr.isErr()) return rr;
                    if (rr.n > 0) {
                        _.lz77_decoder.extendFromSlice(out[0..rr.n]);
                        * = _.lz77_decoder.read(out[0..rr.n]);
                        _.raw_len -= @as(u16, @intCast(rr.n));
                    }
                    return rr;
                }
            } else if (@intFromEnum(_.state) == @intFromEnum(NbDeflateState.LoadFixedHuffmanCode)) {
                const dec_res = fixedHuffmanLoad(_.alloc);
                if (dec_res.isErr()) return ReadResult.fail(dec_res.err);
                if (_.has_symbol_decoder) _.symbol_decoder.deinit();
                _.symbol_decoder = dec_res.decoder;
                _.has_symbol_decoder = true;
                _.state = NbDeflateState.DecodeBlock;
            } else if (@intFromEnum(_.state) == @intFromEnum(NbDeflateState.LoadDynamicHuffmanCode)) {
                _.bit_reader.startTransaction();
                const dec_res = dynamicHuffmanLoad(_.alloc, _.bit_reader.bitReaderMut());
                if (dec_res.isErr()) {
                    _.bit_reader.abortTransaction();
                    return ReadResult.fail(dec_res.err);
                }
                _.bit_reader.commitTransaction();
                if (_.has_symbol_decoder) _.symbol_decoder.deinit();
                _.symbol_decoder = dec_res.decoder;
                _.has_symbol_decoder = true;
                _.state = NbDeflateState.DecodeBlock;
            } else {
                // DecodeBlock
                if (_.lz77_decoder.buffer().len > 0) {
                    return _.lz77_decoder.read(out);
                }
                const step_err = _.decodeSymbolsStep();
                if (step_err.isErr()) return ReadResult.fail(step_err);
                if (_.lz77_decoder.buffer().len > 0) {
                    return _.lz77_decoder.read(out);
                }
                if (_.block_eob) {
                    if (_.eos) return ReadResult.ok(0);
                    _.state = NbDeflateState.ReadBlockHeader;
                } else {
                    return ReadResult.fail(FlateError.wouldBlock());
                }
            }
        }
    }
}

/// Non-blocking ZLIB decoder supporting incremental chunk feeding and `WouldBlock`.
pub struct NonBlockingZlibDecoder {
    has_header: bool;
    header: ZlibHeader;
    reader: NonBlockingDeflateDecoder;
    adler32: Adler32;
    eos: bool;

    pub static fn new(alloc: std.mem.Allocator): NonBlockingZlibDecoder {
        return NonBlockingZlibDecoder {
            has_header: false,
            header: ZlibHeader.new(Lz77WindowSize.KB32, ZlibCompressionLevel.Default),
            reader: NonBlockingDeflateDecoder.new(alloc),
            adler32: Adler32.new(),
            eos: false,
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): NonBlockingZlibDecoder {
        return NonBlockingZlibDecoder {
            has_header: false,
            header: ZlibHeader.new(Lz77WindowSize.KB32, ZlibCompressionLevel.Default),
            reader: NonBlockingDeflateDecoder.fromSlice(alloc, data),
            adler32: Adler32.new(),
            eos: false,
        };
    }

    pub fn deinit(*_) {
        _.reader.deinit();
    }

    pub fn feed(*_, chunk: []const u8) {
        _.reader.feed(chunk);
    }

    pub fn setEof(*_) {
        _.reader.setEof();
    }

    /// Reads (or returns cached) ZLIB header transactionally.
    pub fn readHeader(*_): ZlibHeaderResult {
        if (_.has_header) return ZlibHeaderResult.ok(_.header);
        const tx = _.reader.txBitReaderMut();
        tx.startTransaction();
        const res = ZlibHeader.readFrom(tx.byteReaderMut());
        if (res.isErr()) {
            tx.abortTransaction();
            return res;
        }
        tx.commitTransaction();
        _.header = res.header;
        _.has_header = true;
        return ZlibHeaderResult.ok(_.header);
    }

    pub fn read(*_, out: []u8): ReadResult {
        if (!_.has_header) {
            const hr = _.readHeader();
            if (hr.isErr()) return ReadResult.fail(hr.err);
        }
        if (_.eos) return ReadResult.ok(0);
        const rr = _.reader.read(out);
        if (rr.isErr()) return rr;
        if (rr.n == 0) {
            const tx = _.reader.txBitReaderMut();
            tx.startTransaction();
            let tbuf: [4]u8 = [0, 0, 0, 0];
            const t_err = tx.byteReaderMut().readExact(tbuf[0..4]);
            if (t_err.isErr()) {
                tx.abortTransaction();
                return ReadResult.fail(t_err);
            }
            tx.commitTransaction();
            _.eos = true;
            const expected: u32 = (@as(u32, tbuf[0]) << 24) |
                (@as(u32, tbuf[1]) << 16) |
                (@as(u32, tbuf[2]) << 8) |
                @as(u32, tbuf[3]);
            if (expected != _.adler32.value()) {
                return ReadResult.fail(FlateError.invalidData("Adler32 checksum mismatched"));
            }
            return ReadResult.ok(0);
        }
        _.adler32.update(out[0..rr.n]);
        return rr;
    }
}

/// Non-blocking GZIP decoder supporting incremental chunk feeding and `WouldBlock`.
pub struct NonBlockingGzipDecoder {
    alloc: std.mem.Allocator;
    has_header: bool;
    header: GzipHeader;
    reader: NonBlockingDeflateDecoder;
    crc32: Crc32;
    eos: bool;

    pub static fn new(alloc: std.mem.Allocator): NonBlockingGzipDecoder {
        return NonBlockingGzipDecoder {
            alloc: alloc,
            has_header: false,
            header: GzipHeader.defaultNew(),
            reader: NonBlockingDeflateDecoder.new(alloc),
            crc32: Crc32.new(),
            eos: false,
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): NonBlockingGzipDecoder {
        return NonBlockingGzipDecoder {
            alloc: alloc,
            has_header: false,
            header: GzipHeader.defaultNew(),
            reader: NonBlockingDeflateDecoder.fromSlice(alloc, data),
            crc32: Crc32.new(),
            eos: false,
        };
    }

    pub fn deinit(*_) {
        _.header.deinit(_.alloc);
        _.reader.deinit();
    }

    pub fn feed(*_, chunk: []const u8) {
        _.reader.feed(chunk);
    }

    pub fn setEof(*_) {
        _.reader.setEof();
    }

    /// Reads (or returns cached) GZIP header transactionally.
    pub fn readHeader(*_): FlateError {
        if (_.has_header) return FlateError.ok();
        const tx = _.reader.txBitReaderMut();
        tx.startTransaction();
        let hdr = GzipHeader.defaultNew();
        const err = GzipHeader.readFrom(_.alloc, tx.byteReaderMut(), &hdr);
        if (err.isErr()) {
            tx.abortTransaction();
            return err;
        }
        tx.commitTransaction();
        _.header.deinit(_.alloc);
        _.header = hdr;
        _.has_header = true;
        return FlateError.ok();
    }

    pub fn getHeader(*_): *const GzipHeader {
        return &_.header;
    }

    pub fn read(*_, out: []u8): ReadResult {
        if (!_.has_header) {
            const h_err = _.readHeader();
            if (h_err.isErr()) return ReadResult.fail(h_err);
        }
        if (_.eos) return ReadResult.ok(0);
        const rr = _.reader.read(out);
        if (rr.isErr()) return rr;
        if (rr.n == 0) {
            const tx = _.reader.txBitReaderMut();
            tx.startTransaction();
            let trailer = GzipTrailer { crc32: 0, input_size: 0 };
            const t_err = GzipTrailer.readFrom(tx.byteReaderMut(), &trailer);
            if (t_err.isErr()) {
                tx.abortTransaction();
                return ReadResult.fail(t_err);
            }
            tx.commitTransaction();
            _.eos = true;
            if (trailer.crc32 != _.crc32.value()) {
                return ReadResult.fail(FlateError.invalidData("GZIP CRC32 checksum mismatched"));
            }
            return ReadResult.ok(0);
        }
        _.crc32.update(out[0..rr.n]);
        return rr;
    }
}
