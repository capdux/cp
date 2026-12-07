// GZIP (RFC 1952) encoder, single-member decoder, and MultiDecoder.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/gzip.rs`).

const std = @import("std");
import { FlateError, ReadResult, ByteReader, ByteWriter } from "./error.cp";
import { Finish } from "./finish.cp";
import { Crc32 } from "./checksum.cp";
import { BitReader } from "./bit.cp";
import { Lz77CompressionLevel, Lz77EncoderMode } from "./lz77.cp";
import { DeflateEncodeOptions, DeflateEncoder, DeflateDecoder } from "./deflate.cp";

pub const GZIP_ID_0: u8 = 31;
pub const GZIP_ID_1: u8 = 139;
pub const GZIP_COMPRESSION_METHOD_DEFLATE: u8 = 8;

pub const OS_FAT: u8 = 0;
pub const OS_AMIGA: u8 = 1;
pub const OS_VMS: u8 = 2;
pub const OS_UNIX: u8 = 3;
pub const OS_VM_CMS: u8 = 4;
pub const OS_ATARI_TOS: u8 = 5;
pub const OS_HPFS: u8 = 6;
pub const OS_MACINTOSH: u8 = 7;
pub const OS_Z_SYSTEM: u8 = 8;
pub const OS_CPM: u8 = 9;
pub const OS_TOPS20: u8 = 10;
pub const OS_NTFS: u8 = 11;
pub const OS_QDOS: u8 = 12;
pub const OS_ACORN_RISCOS: u8 = 13;
pub const OS_UNKNOWN: u8 = 255;

pub const F_TEXT: u8 = 0b00_0001;
pub const F_HCRC: u8 = 0b00_0010;
pub const F_EXTRA: u8 = 0b00_0100;
pub const F_NAME: u8 = 0b00_1000;
pub const F_COMMENT: u8 = 0b01_0000;

/// Maximum length of a GZIP header `FNAME` or `FCOMMENT` string (64 KiB cap, issue #91).
pub const MAX_HEADER_STRING_LEN: usize = 64 * 1024;

/// Compression levels defined by the GZIP format (`XFL`).
pub enum GzipCompressionLevel {
    /// Compressor used fastest algorithm (`XFL = 4`).
    Fastest,
    /// Compressor used maximum compression, slowest algorithm (`XFL = 2`).
    Slowest,
    /// No information about compression method (`XFL = 0`).
    Unknown,
}

pub fn gzipLevelToU8(lvl: GzipCompressionLevel): u8 {
    return match (lvl) {
        GzipCompressionLevel.Fastest => 4,
        GzipCompressionLevel.Slowest => 2,
        GzipCompressionLevel.Unknown => 0,
    };
}

pub fn gzipLevelFromU8(x: u8): GzipCompressionLevel {
    if (x == 4) return GzipCompressionLevel.Fastest;
    if (x == 2) return GzipCompressionLevel.Slowest;
    return GzipCompressionLevel.Unknown;
}

pub fn gzipLevelFromLz77(f: Lz77CompressionLevel): GzipCompressionLevel {
    return match (f) {
        Lz77CompressionLevel.Fast => GzipCompressionLevel.Fastest,
        Lz77CompressionLevel.Best => GzipCompressionLevel.Slowest,
        Lz77CompressionLevel.None => GzipCompressionLevel.Unknown,
        Lz77CompressionLevel.Balance => GzipCompressionLevel.Unknown,
    };
}

/// GZIP OS identifier (RFC 1952).
pub enum OsKind {
    Fat,
    Amiga,
    Vms,
    Unix,
    VmCms,
    AtariTos,
    Hpfs,
    Macintosh,
    ZSystem,
    CpM,
    Tops20,
    Ntfs,
    Qdos,
    AcornRiscos,
    Unknown,
    Undefined,
}

pub struct Os {
    kind: OsKind;
    raw_code: u8;

    pub static fn fromU8(x: u8): Os {
        if (x == OS_FAT) return Os { kind: OsKind.Fat, raw_code: x };
        if (x == OS_AMIGA) return Os { kind: OsKind.Amiga, raw_code: x };
        if (x == OS_VMS) return Os { kind: OsKind.Vms, raw_code: x };
        if (x == OS_UNIX) return Os { kind: OsKind.Unix, raw_code: x };
        if (x == OS_VM_CMS) return Os { kind: OsKind.VmCms, raw_code: x };
        if (x == OS_ATARI_TOS) return Os { kind: OsKind.AtariTos, raw_code: x };
        if (x == OS_HPFS) return Os { kind: OsKind.Hpfs, raw_code: x };
        if (x == OS_MACINTOSH) return Os { kind: OsKind.Macintosh, raw_code: x };
        if (x == OS_Z_SYSTEM) return Os { kind: OsKind.ZSystem, raw_code: x };
        if (x == OS_CPM) return Os { kind: OsKind.CpM, raw_code: x };
        if (x == OS_TOPS20) return Os { kind: OsKind.Tops20, raw_code: x };
        if (x == OS_NTFS) return Os { kind: OsKind.Ntfs, raw_code: x };
        if (x == OS_QDOS) return Os { kind: OsKind.Qdos, raw_code: x };
        if (x == OS_ACORN_RISCOS) return Os { kind: OsKind.AcornRiscos, raw_code: x };
        if (x == OS_UNKNOWN) return Os { kind: OsKind.Unknown, raw_code: x };
        return Os { kind: OsKind.Undefined, raw_code: x };
    }

    pub static fn unix(): Os { return Os.fromU8(OS_UNIX); }
    pub static fn ntfs(): Os { return Os.fromU8(OS_NTFS); }
    pub static fn unknown(): Os { return Os.fromU8(OS_UNKNOWN); }

    pub fn toU8(): u8 {
        return _.raw_code;
    }

    pub fn eql(other: Os): bool {
        return _.raw_code == other.raw_code;
    }
}

/// A sub-field inside a GZIP header's `FEXTRA` field.
pub struct ExtraSubField {
    id: [2]u8;
    data: std.ArrayListUnmanaged(u8);

    pub static fn new(alloc: std.mem.Allocator, id: [2]u8, payload: []const u8): ExtraSubField {
        let d: std.ArrayListUnmanaged(u8) = .empty;
        if (payload.len > 0) {
            d.appendSlice(alloc, payload) catch @panic("libflate: out of memory");
        }
        return ExtraSubField { id: id, data: d };
    }

    pub fn clone(alloc: std.mem.Allocator): ExtraSubField {
        return ExtraSubField.new(alloc, _.id, _.data.items);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
    }

    pub fn writeLen(): usize {
        return 4 + _.data.items.len;
    }

    pub fn writeTo(writer: *ByteWriter): FlateError {
        let err = writer.writeAll(_.id[0..2]);
        if (err.isErr()) return err;
        const len16: u16 = @as(u16, @intCast(_.data.items.len));
        const len_bytes: [2]u8 = [@as(u8, @truncate(len16)), @as(u8, @truncate(len16 >> 8))];
        err = writer.writeAll(len_bytes[0..2]);
        if (err.isErr()) return err;
        return writer.writeAll(_.data.items);
    }
}

/// Extra field (`FEXTRA`) of a GZIP header.
pub struct ExtraField {
    subfields: std.ArrayListUnmanaged(ExtraSubField);

    pub static fn new(): ExtraField {
        return ExtraField { subfields: .empty };
    }

    pub fn push(*_, alloc: std.mem.Allocator, sf: ExtraSubField) {
        _.subfields.append(alloc, sf) catch @panic("libflate: out of memory");
    }

    pub fn clone(alloc: std.mem.Allocator): ExtraField {
        let out = ExtraField.new();
        let i: usize = 0;
        while (i < _.subfields.items.len) {
            out.push(alloc, _.subfields.items[i].clone(alloc));
            i += 1;
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.subfields.items.len) {
            _.subfields.items[i].deinit(alloc);
            i += 1;
        }
        _.subfields.deinit(alloc);
    }

    pub fn writeTo(writer: *ByteWriter): FlateError {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.subfields.items.len) {
            total += _.subfields.items[i].writeLen();
            i += 1;
        }
        if (total > 0xFFFF) {
            return FlateError.invalidData("GZIP extra field too long (> 65535 bytes)");
        }
        const len16: u16 = @as(u16, @intCast(total));
        const hdr: [2]u8 = [@as(u8, @truncate(len16)), @as(u8, @truncate(len16 >> 8))];
        const err = writer.writeAll(hdr[0..2]);
        if (err.isErr()) return err;
        let k: usize = 0;
        while (k < _.subfields.items.len) {
            const se = _.subfields.items[k].writeTo(writer);
            if (se.isErr()) return se;
            k += 1;
        }
        return FlateError.ok();
    }
}

fn readExtraField(alloc: std.mem.Allocator, reader: *ByteReader, out: *ExtraField): FlateError {
    let hdr: [2]u8 = [0, 0];
    const err = reader.readExact(hdr[0..2]);
    if (err.isErr()) return err;
    let remaining: usize = @as(usize, hdr[0]) | (@as(usize, hdr[1]) << 8);
    while (remaining > 0) {
        if (remaining < 4) {
            return FlateError.unexpectedEof("Truncated GZIP extra subfield header");
        }
        let sf_hdr: [4]u8 = [0, 0, 0, 0];
        const se = reader.readExact(sf_hdr[0..4]);
        if (se.isErr()) return se;
        const sf_len: usize = @as(usize, sf_hdr[2]) | (@as(usize, sf_hdr[3]) << 8);
        if (4 + sf_len > remaining) {
            return FlateError.unexpectedEof("Truncated GZIP extra subfield data");
        }
        let data_buf: std.ArrayListUnmanaged(u8) = .empty;
        if (sf_len > 0) {
            let tmp = alloc.alloc(u8, sf_len) catch return FlateError.outOfMemory();
            defer alloc.free(tmp);
            const de = reader.readExact(tmp);
            if (de.isErr()) {
                data_buf.deinit(alloc);
                return de;
            }
            data_buf.appendSlice(alloc, tmp) catch {
                data_buf.deinit(alloc);
                return FlateError.outOfMemory();
            };
        }
        const sf_id: [2]u8 = [sf_hdr[0], sf_hdr[1]];
        out.push(alloc, ExtraSubField { id: sf_id, data: data_buf });
        remaining -= 4 + sf_len;
    }
    return FlateError.ok();
}

fn readCString(alloc: std.mem.Allocator, reader: *ByteReader, out: *std.ArrayListUnmanaged(u8)): FlateError {
    while (true) {
        let b: u8 = 0;
        const err = reader.readByte(&b);
        if (err.isErr()) return err;
        if (b == 0) return FlateError.ok();
        if (out.items.len >= MAX_HEADER_STRING_LEN) {
            return FlateError.invalidData("GZIP header string exceeds 64 KiB limit");
        }
        out.append(alloc, b) catch return FlateError.outOfMemory();
    }
}

/// GZIP trailer (4-byte little-endian CRC-32 + 4-byte little-endian ISIZE).
pub struct GzipTrailer {
    crc32: u32;
    input_size: u32;

    pub static fn readFrom(reader: *ByteReader, out: *GzipTrailer): FlateError {
        let buf: [8]u8 = [0; 8];
        const err = reader.readExact(buf[0..8]);
        if (err.isErr()) return err;
        const c: u32 = @as(u32, buf[0]) |
            (@as(u32, buf[1]) << 8) |
            (@as(u32, buf[2]) << 16) |
            (@as(u32, buf[3]) << 24);
        const sz: u32 = @as(u32, buf[4]) |
            (@as(u32, buf[5]) << 8) |
            (@as(u32, buf[6]) << 16) |
            (@as(u32, buf[7]) << 24);
        out.* = GzipTrailer { crc32: c, input_size: sz };
        return FlateError.ok();
    }

    pub fn writeTo(writer: *ByteWriter): FlateError {
        const buf: [8]u8 = [
            @as(u8, @truncate(_.crc32)),
            @as(u8, @truncate(_.crc32 >> 8)),
            @as(u8, @truncate(_.crc32 >> 16)),
            @as(u8, @truncate(_.crc32 >> 24)),
            @as(u8, @truncate(_.input_size)),
            @as(u8, @truncate(_.input_size >> 8)),
            @as(u8, @truncate(_.input_size >> 16)),
            @as(u8, @truncate(_.input_size >> 24)),
        ];
        return writer.writeAll(buf[0..8]);
    }
}

/// GZIP Header (RFC 1952).
pub struct GzipHeader {
    modification_time: u32;
    compression_level: GzipCompressionLevel;
    os: Os;
    is_text: bool;
    is_verified: bool;
    has_extra: bool;
    extra_field: ExtraField;
    has_filename: bool;
    filename: std.ArrayListUnmanaged(u8);
    has_comment: bool;
    comment: std.ArrayListUnmanaged(u8);

    pub static fn defaultNew(): GzipHeader {
        return GzipHeader {
            modification_time: 0,
            compression_level: GzipCompressionLevel.Unknown,
            os: Os.unix(),
            is_text: false,
            is_verified: false,
            has_extra: false,
            extra_field: ExtraField.new(),
            has_filename: false,
            filename: .empty,
            has_comment: false,
            comment: .empty,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): GzipHeader {
        let fn_copy: std.ArrayListUnmanaged(u8) = .empty;
        if (_.has_filename && _.filename.items.len > 0) {
            fn_copy.appendSlice(alloc, _.filename.items) catch @panic("libflate: out of memory");
        }
        let cm_copy: std.ArrayListUnmanaged(u8) = .empty;
        if (_.has_comment && _.comment.items.len > 0) {
            cm_copy.appendSlice(alloc, _.comment.items) catch @panic("libflate: out of memory");
        }
        return GzipHeader {
            modification_time: _.modification_time,
            compression_level: _.compression_level,
            os: _.os,
            is_text: _.is_text,
            is_verified: _.is_verified,
            has_extra: _.has_extra,
            extra_field: if (_.has_extra) _.extra_field.clone(alloc) else ExtraField.new(),
            has_filename: _.has_filename,
            filename: fn_copy,
            has_comment: _.has_comment,
            comment: cm_copy,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.extra_field.deinit(alloc);
        _.filename.deinit(alloc);
        _.comment.deinit(alloc);
    }

    pub fn getModificationTime(): u32 { return _.modification_time; }
    pub fn getCompressionLevel(): GzipCompressionLevel { return _.compression_level; }
    pub fn getOs(): Os { return _.os; }
    pub fn isText(): bool { return _.is_text; }
    pub fn isVerified(): bool { return _.is_verified; }

    pub fn getFilename(): ([]const u8)? {
        if (!_.has_filename) return null;
        return _.filename.items;
    }

    pub fn getComment(): ([]const u8)? {
        if (!_.has_comment) return null;
        return _.comment.items;
    }

    fn flags(): u8 {
        let f: u8 = 0;
        if (_.is_text) f |= F_TEXT;
        if (_.is_verified) f |= F_HCRC;
        if (_.has_extra) f |= F_EXTRA;
        if (_.has_filename) f |= F_NAME;
        if (_.has_comment) f |= F_COMMENT;
        return f;
    }

    fn computeCrc16(alloc: std.mem.Allocator): u16 {
        let tmp = ByteWriter.init(alloc);
        defer tmp.deinit();
        let copy = _.clone(alloc);
        defer copy.deinit(alloc);
        copy.is_verified = false;
        * = copy.writeTo(alloc, &tmp);
        let c = Crc32.new();
        c.update(tmp.asSlice());
        return c.value16();
    }

    pub fn writeTo(alloc: std.mem.Allocator, writer: *ByteWriter): FlateError {
        const hdr: [10]u8 = [
            GZIP_ID_0,
            GZIP_ID_1,
            GZIP_COMPRESSION_METHOD_DEFLATE,
            _.flags(),
            @as(u8, @truncate(_.modification_time)),
            @as(u8, @truncate(_.modification_time >> 8)),
            @as(u8, @truncate(_.modification_time >> 16)),
            @as(u8, @truncate(_.modification_time >> 24)),
            gzipLevelToU8(_.compression_level),
            _.os.toU8(),
        ];
        let err = writer.writeAll(hdr[0..10]);
        if (err.isErr()) return err;
        if (_.has_extra) {
            err = _.extra_field.writeTo(writer);
            if (err.isErr()) return err;
        }
        if (_.has_filename) {
            err = writer.writeAll(_.filename.items);
            if (err.isErr()) return err;
            err = writer.writeByte(0);
            if (err.isErr()) return err;
        }
        if (_.has_comment) {
            err = writer.writeAll(_.comment.items);
            if (err.isErr()) return err;
            err = writer.writeByte(0);
            if (err.isErr()) return err;
        }
        if (_.is_verified) {
            const crc16 = _.computeCrc16(alloc);
            const cbuf: [2]u8 = [@as(u8, @truncate(crc16)), @as(u8, @truncate(crc16 >> 8))];
            err = writer.writeAll(cbuf[0..2]);
            if (err.isErr()) return err;
        }
        return FlateError.ok();
    }

    pub static fn readFrom(alloc: std.mem.Allocator, reader: *ByteReader, out: *GzipHeader): FlateError {
        let hdr = GzipHeader.defaultNew();
        let buf: [10]u8 = [0; 10];
        let err = reader.readExact(buf[0..10]);
        if (err.isErr()) return err;
        if (buf[0] != GZIP_ID_0 || buf[1] != GZIP_ID_1) {
            return FlateError.invalidData("Unexpected GZIP ID bytes (expected 0x1F 0x8B)");
        }
        if (buf[2] != GZIP_COMPRESSION_METHOD_DEFLATE) {
            return FlateError.invalidData("Unsupported GZIP compression method (expected DEFLATE=8)");
        }
        const flg = buf[3];
        hdr.is_text = (flg & F_TEXT) != 0;
        hdr.modification_time = @as(u32, buf[4]) |
            (@as(u32, buf[5]) << 8) |
            (@as(u32, buf[6]) << 16) |
            (@as(u32, buf[7]) << 24);
        hdr.compression_level = gzipLevelFromU8(buf[8]);
        hdr.os = Os.fromU8(buf[9]);

        if ((flg & F_EXTRA) != 0) {
            hdr.has_extra = true;
            err = readExtraField(alloc, reader, &hdr.extra_field);
            if (err.isErr()) {
                hdr.deinit(alloc);
                return err;
            }
        }
        if ((flg & F_NAME) != 0) {
            hdr.has_filename = true;
            err = readCString(alloc, reader, &hdr.filename);
            if (err.isErr()) {
                hdr.deinit(alloc);
                return err;
            }
        }
        if ((flg & F_COMMENT) != 0) {
            hdr.has_comment = true;
            err = readCString(alloc, reader, &hdr.comment);
            if (err.isErr()) {
                hdr.deinit(alloc);
                return err;
            }
        }
        if ((flg & F_HCRC) != 0) {
            let cbuf: [2]u8 = [0, 0];
            err = reader.readExact(cbuf[0..2]);
            if (err.isErr()) {
                hdr.deinit(alloc);
                return err;
            }
            const crc_val: u16 = @as(u16, cbuf[0]) | (@as(u16, cbuf[1]) << 8);
            const expected = hdr.computeCrc16(alloc);
            if (crc_val != expected) {
                hdr.deinit(alloc);
                return FlateError.invalidData("CRC16 of GZIP header mismatched");
            }
            hdr.is_verified = true;
        }
        out.* = hdr;
        return FlateError.ok();
    }
}

/// Fluent builder for `GzipHeader`.
pub struct GzipHeaderBuilder {
    alloc: std.mem.Allocator;
    header: GzipHeader;

    pub static fn new(alloc: std.mem.Allocator): GzipHeaderBuilder {
        return GzipHeaderBuilder {
            alloc: alloc,
            header: GzipHeader.defaultNew(),
        };
    }

    pub fn deinit(*_) {
        _.header.deinit(_.alloc);
    }

    pub fn modificationTime(*_, mtime: u32) {
        _.header.modification_time = mtime;
    }

    pub fn os(*_, os_val: Os) {
        _.header.os = os_val;
    }

    pub fn text(*_) {
        _.header.is_text = true;
    }

    pub fn verify(*_) {
        _.header.is_verified = true;
    }

    pub fn extraField(*_, extra: ExtraField) {
        _.header.extra_field.deinit(_.alloc);
        _.header.extra_field = extra;
        _.header.has_extra = true;
    }

    pub fn filename(*_, name: []const u8) {
        _.header.filename.clearRetainingCapacity();
        _.header.filename.appendSlice(_.alloc, name) catch @panic("libflate: out of memory");
        _.header.has_filename = true;
    }

    pub fn comment(*_, text_val: []const u8) {
        _.header.comment.clearRetainingCapacity();
        _.header.comment.appendSlice(_.alloc, text_val) catch @panic("libflate: out of memory");
        _.header.has_comment = true;
    }

    /// Clones and returns the configured `GzipHeader`.
    pub fn finish(): GzipHeader {
        return _.header.clone(_.alloc);
    }
}

/// Options for a GZIP encoder.
pub struct GzipEncodeOptions {
    alloc: std.mem.Allocator;
    header: GzipHeader;
    deflate_options: DeflateEncodeOptions;

    pub static fn new(alloc: std.mem.Allocator): GzipEncodeOptions {
        return GzipEncodeOptions {
            alloc: alloc,
            header: GzipHeader.defaultNew(),
            deflate_options: DeflateEncodeOptions.new(),
        };
    }

    pub fn deinit(*_) {
        _.header.deinit(_.alloc);
    }

    pub fn noCompression(*_) {
        _.deflate_options = _.deflate_options.noCompression();
        _.header.compression_level = GzipCompressionLevel.Unknown;
    }

    pub fn setHeader(*_, hdr: GzipHeader) {
        _.header.deinit(_.alloc);
        _.header = hdr;
    }

    pub fn blockSize(*_, size: usize) {
        _.deflate_options = _.deflate_options.blockSize(size);
    }

    pub fn fixedHuffmanCodes(*_) {
        _.deflate_options = _.deflate_options.fixedHuffmanCodes();
    }
}

/// GZIP encoder (RFC 1952).
pub struct GzipEncoder {
    alloc: std.mem.Allocator;
    header: GzipHeader;
    crc32: Crc32;
    input_size: u32;
    writer: DeflateEncoder;
    init_err: FlateError;

    pub static fn new(alloc: std.mem.Allocator): GzipEncoder {
        let opts = GzipEncodeOptions.new(alloc);
        defer opts.deinit();
        return GzipEncoder.withOptions(alloc, &opts);
    }

    pub static fn withOptions(alloc: std.mem.Allocator, options: *const GzipEncodeOptions): GzipEncoder {
        let def = DeflateEncoder.withOptions(alloc, options.deflate_options);
        const hdr_copy = options.header.clone(alloc);
        const h_err = hdr_copy.writeTo(alloc, def.writer.asInnerMut());
        return GzipEncoder {
            alloc: alloc,
            header: hdr_copy,
            crc32: Crc32.new(),
            input_size: 0,
            writer: def,
            init_err: h_err,
        };
    }

    pub fn deinit(*_) {
        _.header.deinit(_.alloc);
        _.writer.deinit();
    }

    pub fn getHeader(*_): *const GzipHeader {
        return &_.header;
    }

    pub fn writeAll(*_, buf: []const u8): FlateError {
        if (_.init_err.isErr()) return _.init_err;
        const err = _.writer.writeAll(buf);
        if (err.isErr()) return err;
        _.crc32.update(buf);
        _.input_size +%= @as(u32, @truncate(buf.len));
        return FlateError.ok();
    }

    pub fn flush(*_): FlateError {
        if (_.init_err.isErr()) return _.init_err;
        return _.writer.flush();
    }

    /// Writes the final DEFLATE block and 8-byte GZIP trailer (CRC-32 + ISIZE).
    pub fn finish(*_): Finish {
        let fin = _.writer.finish();
        if (_.init_err.isErr()) {
            fin.err = _.init_err;
            return fin;
        }
        if (fin.isErr()) return fin;
        const trailer = GzipTrailer {
            crc32: _.crc32.value(),
            input_size: _.input_size,
        };
        const t_err = trailer.writeTo(&fin.value);
        if (t_err.isErr()) {
            fin.err = t_err;
        }
        return fin;
    }
}

/// Result of constructing a `GzipDecoder`.
pub struct GzipDecoderResult {
    decoder: GzipDecoder;
    err: FlateError;

    pub static fn ok(decoder_val: GzipDecoder): GzipDecoderResult {
        return GzipDecoderResult { decoder: decoder_val, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): GzipDecoderResult {
        return GzipDecoderResult {
            decoder: GzipDecoder {
                alloc: alloc,
                header: GzipHeader.defaultNew(),
                reader: DeflateDecoder.new(alloc, ""),
                crc32: Crc32.new(),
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

/// Single-member GZIP decoder (RFC 1952).
pub struct GzipDecoder {
    alloc: std.mem.Allocator;
    header: GzipHeader;
    reader: DeflateDecoder;
    crc32: Crc32;
    eos: bool;

    pub static fn new(alloc: std.mem.Allocator, data: []const u8): GzipDecoderResult {
        let br = ByteReader.fromSlice(alloc, data);
        let hdr = GzipHeader.defaultNew();
        const err = GzipHeader.readFrom(alloc, &br, &hdr);
        if (err.isErr()) {
            br.deinit();
            return GzipDecoderResult.fail(alloc, err);
        }
        return GzipDecoderResult.ok(GzipDecoder {
            alloc: alloc,
            header: hdr,
            reader: DeflateDecoder.fromBitReader(alloc, BitReader.new(br)),
            crc32: Crc32.new(),
            eos: false,
        });
    }

    pub fn deinit(*_) {
        _.header.deinit(_.alloc);
        _.reader.deinit();
    }

    pub fn getHeader(*_): *const GzipHeader {
        return &_.header;
    }

    pub fn unreadDecodedData(): []const u8 {
        return _.reader.unreadDecodedData();
    }

    pub fn resetWithHeader(*_, hdr: GzipHeader) {
        _.header.deinit(_.alloc);
        _.header = hdr;
        _.reader.reset();
        _.crc32.reset();
        _.eos = false;
    }

    pub fn read(*_, out: []u8): ReadResult {
        if (_.eos) return ReadResult.ok(0);
        const rr = _.reader.read(out);
        if (rr.isErr()) return rr;
        if (rr.n > 0) {
            _.crc32.update(out[0..rr.n]);
            return rr;
        }
        if (out.len == 0) return ReadResult.ok(0);
        _.eos = true;
        let trailer = GzipTrailer { crc32: 0, input_size: 0 };
        const t_err = GzipTrailer.readFrom(_.reader.asInnerMut(), &trailer);
        if (t_err.isErr()) return ReadResult.fail(t_err);
        if (trailer.crc32 != _.crc32.value()) {
            return ReadResult.fail(FlateError.invalidData("GZIP CRC32 checksum mismatched"));
        }
        return ReadResult.ok(0);
    }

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

/// Result of constructing a `MultiDecoder`.
pub struct MultiDecoderResult {
    decoder: MultiDecoder;
    err: FlateError;

    pub static fn ok(decoder_val: MultiDecoder): MultiDecoderResult {
        return MultiDecoderResult { decoder: decoder_val, err: FlateError.ok() };
    }

    pub static fn fail(alloc: std.mem.Allocator, err: FlateError): MultiDecoderResult {
        return MultiDecoderResult {
            decoder: MultiDecoder {
                alloc: alloc,
                decoder: GzipDecoderResult.fail(alloc, err).decoder,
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

/// Multi-member GZIP decoder that transparently decodes concatenated GZIP members.
pub struct MultiDecoder {
    alloc: std.mem.Allocator;
    decoder: GzipDecoder;
    eos: bool;

    pub static fn new(alloc: std.mem.Allocator, data: []const u8): MultiDecoderResult {
        const res = GzipDecoder.new(alloc, data);
        if (res.isErr()) return MultiDecoderResult.fail(alloc, res.err);
        return MultiDecoderResult.ok(MultiDecoder {
            alloc: alloc,
            decoder: res.decoder,
            eos: false,
        });
    }

    pub fn deinit(*_) {
        _.decoder.deinit();
    }

    pub fn getHeader(*_): *const GzipHeader {
        return _.decoder.getHeader();
    }

    pub fn read(*_, out: []u8): ReadResult {
        while (true) {
            if (_.eos) return ReadResult.ok(0);
            const rr = _.decoder.read(out);
            if (rr.isErr()) return rr;
            if (rr.n != 0) return rr;

            let next_hdr = GzipHeader.defaultNew();
            const h_err = GzipHeader.readFrom(_.alloc, _.decoder.reader.asInnerMut(), &next_hdr);
            if (h_err.isErr()) {
                if (h_err.isUnexpectedEof()) {
                    _.eos = true;
                    return ReadResult.ok(0);
                }
                return ReadResult.fail(h_err);
            }
            _.decoder.resetWithHeader(next_hdr);
        }
    }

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

/// One-shot convenience helper: compresses `input` into a GZIP stream.
pub fn gzipCompress(alloc: std.mem.Allocator, input: []const u8): Finish {
    let enc = GzipEncoder.new(alloc);
    defer enc.deinit();
    const w_err = enc.writeAll(input);
    if (w_err.isErr()) {
        let fin = enc.finish();
        fin.err = w_err;
        return fin;
    }
    return enc.finish();
}

/// One-shot convenience helper: decompresses a single-member GZIP stream.
pub fn gzipDecompress(
    alloc: std.mem.Allocator,
    input: []const u8,
    out_buf: *std.ArrayListUnmanaged(u8),
): FlateError {
    const res = GzipDecoder.new(alloc, input);
    if (res.isErr()) return res.err;
    let gdec = res.decoder;
    defer gdec.deinit();
    return gdec.readToEnd(out_buf);
}

/// One-shot convenience helper: decompresses a concatenated multi-member GZIP stream.
pub fn gzipDecompressMulti(
    alloc: std.mem.Allocator,
    input: []const u8,
    out_buf: *std.ArrayListUnmanaged(u8),
): FlateError {
    const res = MultiDecoder.new(alloc, input);
    if (res.isErr()) return res.err;
    let gdec = res.decoder;
    defer gdec.deinit();
    return gdec.readToEnd(out_buf);
}
