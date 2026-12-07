// ZLIB (RFC 1950) encoder and decoder.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/zlib.rs`).

const std = @import("std");
import { FlateError, ReadResult, ByteReader, ByteWriter } from "./error.cp";
import { Finish } from "./finish.cp";
import { Adler32 } from "./checksum.cp";
import { BitReader } from "./bit.cp";
import { Lz77CompressionLevel, Lz77EncoderMode, MAX_WINDOW_SIZE } from "./lz77.cp";
import { DeflateEncodeOptions, DeflateEncoder, DeflateDecoder } from "./deflate.cp";

pub const COMPRESSION_METHOD_DEFLATE: u8 = 8;

/// Compression levels defined by the ZLIB format (RFC 1950 `FLEVEL`).
pub enum ZlibCompressionLevel {
    /// Compressor used fastest algorithm (0).
    Fastest,
    /// Compressor used fast algorithm (1).
    Fast,
    /// Compressor used default algorithm (2).
    Default,
    /// Compressor used maximum compression, slowest algorithm (3).
    Slowest,
}

pub fn zlibLevelFromU2(level: u8): ZlibCompressionLevel {
    if (level == 0) return ZlibCompressionLevel.Fastest;
    if (level == 1) return ZlibCompressionLevel.Fast;
    if (level == 2) return ZlibCompressionLevel.Default;
    return ZlibCompressionLevel.Slowest;
}

pub fn zlibLevelAsU2(level: ZlibCompressionLevel): u8 {
    return match (level) {
        ZlibCompressionLevel.Fastest => 0,
        ZlibCompressionLevel.Fast => 1,
        ZlibCompressionLevel.Default => 2,
        ZlibCompressionLevel.Slowest => 3,
    };
}

pub fn zlibLevelFromLz77(f: Lz77CompressionLevel): ZlibCompressionLevel {
    return match (f) {
        Lz77CompressionLevel.None => ZlibCompressionLevel.Fastest,
        Lz77CompressionLevel.Fast => ZlibCompressionLevel.Fast,
        Lz77CompressionLevel.Balance => ZlibCompressionLevel.Default,
        Lz77CompressionLevel.Best => ZlibCompressionLevel.Slowest,
    };
}

/// LZ77 Window sizes defined by the ZLIB format (`CINFO = log2(window) - 8`).
pub enum Lz77WindowSize {
    /// 256 bytes (0)
    B256,
    /// 512 bytes (1)
    B512,
    /// 1 KiB (2)
    KB1,
    /// 2 KiB (3)
    KB2,
    /// 4 KiB (4)
    KB4,
    /// 8 KiB (5)
    KB8,
    /// 16 KiB (6)
    KB16,
    /// 32 KiB (7)
    KB32,
}

pub fn windowSizeFromU4(cinfo: u8): Lz77WindowSize? {
    if (cinfo == 0) return Lz77WindowSize.B256;
    if (cinfo == 1) return Lz77WindowSize.B512;
    if (cinfo == 2) return Lz77WindowSize.KB1;
    if (cinfo == 3) return Lz77WindowSize.KB2;
    if (cinfo == 4) return Lz77WindowSize.KB4;
    if (cinfo == 5) return Lz77WindowSize.KB8;
    if (cinfo == 6) return Lz77WindowSize.KB16;
    if (cinfo == 7) return Lz77WindowSize.KB32;
    return null;
}

pub fn windowSizeAsU4(ws: Lz77WindowSize): u8 {
    return match (ws) {
        Lz77WindowSize.B256 => 0,
        Lz77WindowSize.B512 => 1,
        Lz77WindowSize.KB1 => 2,
        Lz77WindowSize.KB2 => 3,
        Lz77WindowSize.KB4 => 4,
        Lz77WindowSize.KB8 => 5,
        Lz77WindowSize.KB16 => 6,
        Lz77WindowSize.KB32 => 7,
    };
}

/// Rounds `size` up to the next `Lz77WindowSize` (clamped at 32 KiB).
pub fn windowSizeFromU16(size: u16): Lz77WindowSize {
    if (16_384 < size) return Lz77WindowSize.KB32;
    if (8192 < size) return Lz77WindowSize.KB16;
    if (4096 < size) return Lz77WindowSize.KB8;
    if (2048 < size) return Lz77WindowSize.KB4;
    if (1024 < size) return Lz77WindowSize.KB2;
    if (512 < size) return Lz77WindowSize.KB1;
    if (256 < size) return Lz77WindowSize.B512;
    return Lz77WindowSize.B256;
}

/// Converts an `Lz77WindowSize` to its byte count (`256..=32768`).
pub fn windowSizeToU16(ws: Lz77WindowSize): u16 {
    return match (ws) {
        Lz77WindowSize.B256 => 256,
        Lz77WindowSize.B512 => 512,
        Lz77WindowSize.KB1 => 1024,
        Lz77WindowSize.KB2 => 2048,
        Lz77WindowSize.KB4 => 4096,
        Lz77WindowSize.KB8 => 8192,
        Lz77WindowSize.KB16 => 16_384,
        Lz77WindowSize.KB32 => 32_768,
    };
}

/// ZLIB flush mode (`Z_NO_FLUSH` vs `Z_SYNC_FLUSH`).
pub enum FlushMode {
    /// `Z_NO_FLUSH` (default).
    None,
    /// `Z_SYNC_FLUSH` (appends empty stored block `00 00 FF FF`).
    Sync,
}

/// Result of reading a `ZlibHeader`.
pub struct ZlibHeaderResult {
    header: ZlibHeader;
    err: FlateError;

    pub static fn ok(h: ZlibHeader): ZlibHeaderResult {
        return ZlibHeaderResult { header: h, err: FlateError.ok() };
    }

    pub static fn fail(err: FlateError): ZlibHeaderResult {
        return ZlibHeaderResult {
            header: ZlibHeader {
                window_size: Lz77WindowSize.KB32,
                compression_level: ZlibCompressionLevel.Default,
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

/// ZLIB 2-byte header (RFC 1950 `CMF` + `FLG`).
pub struct ZlibHeader {
    window_size: Lz77WindowSize;
    compression_level: ZlibCompressionLevel;

    pub static fn new(ws: Lz77WindowSize, level: ZlibCompressionLevel): ZlibHeader {
        return ZlibHeader { window_size: ws, compression_level: level };
    }

    pub fn windowSize(): Lz77WindowSize {
        return _.window_size;
    }

    pub fn compressionLevel(): ZlibCompressionLevel {
        return _.compression_level;
    }

    /// Reads and validates a 2-byte ZLIB header from `reader`.
    pub static fn readFrom(reader: *ByteReader): ZlibHeaderResult {
        let buf: [2]u8 = [0, 0];
        const err = reader.readExact(buf[0..2]);
        if (err.isErr()) return ZlibHeaderResult.fail(err);
        const cmf = buf[0];
        const flg = buf[1];
        const check: u16 = (@as(u16, cmf) << 8) + @as(u16, flg);
        if ((check % 31) != 0) {
            return ZlibHeaderResult.fail(FlateError.invalidData("Inconsistent ZLIB check bits: CMF*256+FLG must be multiple of 31"));
        }
        const compression_method = cmf & 0b1111;
        const compression_info = cmf >> 4;
        if (compression_method != COMPRESSION_METHOD_DEFLATE) {
            return ZlibHeaderResult.fail(FlateError.invalidData("Compression methods other than DEFLATE(8) are unsupported"));
        }
        const ws = windowSizeFromU4(compression_info) orelse
            return ZlibHeaderResult.fail(FlateError.invalidData("CINFO above 7 is not allowed in ZLIB header"));

        const dict_flag = (flg & 0b10_0000) != 0;
        if (dict_flag) {
            let dict_buf: [4]u8 = [0, 0, 0, 0];
            const d_err = reader.readExact(dict_buf[0..4]);
            if (d_err.isErr()) return ZlibHeaderResult.fail(d_err);
            return ZlibHeaderResult.fail(FlateError.invalidData("Preset dictionaries are not supported"));
        }

        const level = zlibLevelFromU2(flg >> 6);
        return ZlibHeaderResult.ok(ZlibHeader {
            window_size: ws,
            compression_level: level,
        });
    }

    /// Serializes the 2-byte ZLIB header into `writer`.
    pub fn writeTo(writer: *ByteWriter): FlateError {
        const cmf: u8 = (windowSizeAsU4(_.window_size) << 4) | COMPRESSION_METHOD_DEFLATE;
        let flg: u8 = zlibLevelAsU2(_.compression_level) << 6;
        const check: u16 = (@as(u16, cmf) << 8) + @as(u16, flg);
        if ((check % 31) != 0) {
            flg += @as(u8, @intCast(31 - (check % 31)));
        }
        const pair: [2]u8 = [cmf, flg];
        return writer.writeAll(pair[0..2]);
    }
}

/// Options for a ZLIB encoder.
pub struct ZlibEncodeOptions {
    header: ZlibHeader;
    deflate_options: DeflateEncodeOptions;
    flush_mode: FlushMode;

    pub static fn new(): ZlibEncodeOptions {
        return ZlibEncodeOptions {
            header: ZlibHeader.new(Lz77WindowSize.KB32, ZlibCompressionLevel.Default),
            deflate_options: DeflateEncodeOptions.new(),
            flush_mode: FlushMode.None,
        };
    }

    pub static fn withLz77(mode: Lz77EncoderMode, window_size: u16): ZlibEncodeOptions {
        const lvl = if (@intFromEnum(mode) == @intFromEnum(Lz77EncoderMode.NoCompression))
            ZlibCompressionLevel.Fastest
        else
            ZlibCompressionLevel.Default;
        return ZlibEncodeOptions {
            header: ZlibHeader.new(windowSizeFromU16(window_size), lvl),
            deflate_options: DeflateEncodeOptions.withLz77(mode, window_size),
            flush_mode: FlushMode.None,
        };
    }

    pub fn noCompression(): ZlibEncodeOptions {
        return ZlibEncodeOptions {
            header: ZlibHeader.new(_.header.window_size, ZlibCompressionLevel.Fastest),
            deflate_options: _.deflate_options.noCompression(),
            flush_mode: _.flush_mode,
        };
    }

    pub fn blockSize(size: usize): ZlibEncodeOptions {
        return ZlibEncodeOptions {
            header: _.header,
            deflate_options: _.deflate_options.blockSize(size),
            flush_mode: _.flush_mode,
        };
    }

    pub fn fixedHuffmanCodes(): ZlibEncodeOptions {
        return ZlibEncodeOptions {
            header: _.header,
            deflate_options: _.deflate_options.fixedHuffmanCodes(),
            flush_mode: _.flush_mode,
        };
    }

    pub fn flushMode(mode: FlushMode): ZlibEncodeOptions {
        return ZlibEncodeOptions {
            header: _.header,
            deflate_options: _.deflate_options,
            flush_mode: mode,
        };
    }
}

/// ZLIB encoder (RFC 1950).
pub struct ZlibEncoder {
    header: ZlibHeader;
    flush_mode: FlushMode;
    writer: DeflateEncoder;
    adler32: Adler32;
    init_err: FlateError;

    pub static fn new(alloc: std.mem.Allocator): ZlibEncoder {
        return ZlibEncoder.withOptions(alloc, ZlibEncodeOptions.new());
    }

    pub static fn withOptions(alloc: std.mem.Allocator, options: ZlibEncodeOptions): ZlibEncoder {
        let def = DeflateEncoder.withOptions(alloc, options.deflate_options);
        const h_err = options.header.writeTo(def.writer.asInnerMut());
        return ZlibEncoder {
            header: options.header,
            flush_mode: options.flush_mode,
            writer: def,
            adler32: Adler32.new(),
            init_err: h_err,
        };
    }

    pub fn deinit(*_) {
        _.writer.deinit();
    }

    pub fn getHeader(): ZlibHeader {
        return _.header;
    }

    pub fn writeAll(*_, buf: []const u8): FlateError {
        if (_.init_err.isErr()) return _.init_err;
        const err = _.writer.writeAll(buf);
        if (err.isErr()) return err;
        _.adler32.update(buf);
        return FlateError.ok();
    }

    pub fn flush(*_): FlateError {
        if (_.init_err.isErr()) return _.init_err;
        if (@intFromEnum(_.flush_mode) == @intFromEnum(FlushMode.Sync)) {
            return _.writer.zlibSyncFlush();
        }
        return _.writer.flush();
    }

    /// Writes the final DEFLATE block and big-endian 4-byte Adler-32 trailer.
    pub fn finish(*_): Finish {
        let fin = _.writer.finish();
        if (_.init_err.isErr()) {
            fin.err = _.init_err;
            return fin;
        }
        if (fin.isErr()) return fin;
        const csum = _.adler32.value();
        const trailer: [4]u8 = [
            @as(u8, @truncate(csum >> 24)),
            @as(u8, @truncate(csum >> 16)),
            @as(u8, @truncate(csum >> 8)),
            @as(u8, @truncate(csum)),
        ];
        const err = fin.value.writeAll(trailer[0..4]);
        if (err.isErr()) {
            fin.err = err;
        }
        return fin;
    }
}

/// Result of constructing a `ZlibDecoder`.
pub struct ZlibDecoderResult {
    decoder: ZlibDecoder;
    err: FlateError;

    pub static fn ok(decoder_val: ZlibDecoder): ZlibDecoderResult {
        return ZlibDecoderResult { decoder: decoder_val, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): ZlibDecoderResult {
        return ZlibDecoderResult {
            decoder: ZlibDecoder {
                header: ZlibHeader.new(Lz77WindowSize.KB32, ZlibCompressionLevel.Default),
                reader: DeflateDecoder.new(alloc, ""),
                adler32: Adler32.new(),
                eos: true,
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

/// ZLIB decoder (RFC 1950).
pub struct ZlibDecoder {
    header: ZlibHeader;
    reader: DeflateDecoder;
    adler32: Adler32;
    eos: bool;

    /// Parses the ZLIB header from `data` and creates a `ZlibDecoder`.
    pub static fn new(alloc: std.mem.Allocator, data: []const u8): ZlibDecoderResult {
        let br = ByteReader.fromSlice(alloc, data);
        const h_res = ZlibHeader.readFrom(&br);
        if (h_res.isErr()) {
            br.deinit();
            return ZlibDecoderResult.fail(alloc, h_res.err);
        }
        return ZlibDecoderResult.ok(ZlibDecoder {
            header: h_res.header,
            reader: DeflateDecoder.fromBitReader(alloc, BitReader.new(br)),
            adler32: Adler32.new(),
            eos: false,
        });
    }

    pub fn deinit(*_) {
        _.reader.deinit();
    }

    pub fn getHeader(): ZlibHeader {
        return _.header;
    }

    pub fn unreadDecodedData(): []const u8 {
        return _.reader.unreadDecodedData();
    }

    /// Reads decompressed bytes and verifies the Adler-32 trailer at end of stream.
    pub fn read(*_, out: []u8): ReadResult {
        if (_.eos) return ReadResult.ok(0);
        const rr = _.reader.read(out);
        if (rr.isErr()) return rr;
        if (rr.n == 0) {
            if (out.len == 0) return ReadResult.ok(0);
            _.eos = true;
            let tbuf: [4]u8 = [0, 0, 0, 0];
            const t_err = _.reader.asInnerMut().readExact(tbuf[0..4]);
            if (t_err.isErr()) return ReadResult.fail(t_err);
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

    pub fn readToEnd(*_, alloc: std.mem.Allocator, out_buf: *std.ArrayListUnmanaged(u8)): FlateError {
        let chunk: [4096]u8 = [0; 4096];
        while (true) {
            const rr = _.read(chunk[0..4096]);
            if (rr.isErr()) return rr.err;
            if (rr.n == 0) break;
            out_buf.appendSlice(alloc, chunk[0..rr.n]) catch return FlateError.outOfMemory();
        }
        return FlateError.ok();
    }
}

/// One-shot convenience helper: compresses `input` into a ZLIB stream.
pub fn zlibCompress(alloc: std.mem.Allocator, input: []const u8): Finish {
    let enc = ZlibEncoder.new(alloc);
    defer enc.deinit();
    const w_err = enc.writeAll(input);
    if (w_err.isErr()) {
        let fin = enc.finish();
        fin.err = w_err;
        return fin;
    }
    return enc.finish();
}

/// One-shot convenience helper: decompresses a ZLIB stream into `out_buf`.
pub fn zlibDecompress(
    alloc: std.mem.Allocator,
    input: []const u8,
    out_buf: *std.ArrayListUnmanaged(u8),
): FlateError {
    const dec_res = ZlibDecoder.new(alloc, input);
    if (dec_res.isErr()) return dec_res.err;
    let zdec = dec_res.decoder;
    defer zdec.deinit();
    return zdec.readToEnd(alloc, out_buf);
}
