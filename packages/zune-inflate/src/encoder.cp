// Simple Deflate / Zlib / Gzip Encoder (Uncompressed Stored Blocks).
// 1:1 port of `zune-inflate/src/encoder.rs` + `fast_match_finder.rs` + gzip wrapper.

import { CpVec } from "cap:col";
import {
    DEFLATE_BLOCKTYPE_UNCOMPRESSED,
    GZIP_ID1,
    GZIP_ID2,
    GZIP_CM_DEFLATE,
} from "./constants.cp";
import { calcAdlerHash, gzipCrc32 } from "./crc.cp";

const SEQ_LENGTH_SHIFT: u32 = 23;
const SEQ_LITRUNLEN_MASK: u32 = ((1 as u32) << (SEQ_LENGTH_SHIFT as u5)) - 1;

/// Sequence entry representing a literal run followed by a match length.
/// Mirrors `zune_inflate::encoder::_Sequence`.
pub struct Sequence {
    /// Bits 0..22: literal run length; Bits 23..31: match length (0 if last).
    pub litrunlen_and_length: u32 = 0;

    pub fn literalRunLen(): u32 {
        return _.litrunlen_and_length & SEQ_LITRUNLEN_MASK;
    }

    pub fn matchLen(): u32 {
        return _.litrunlen_and_length >> SEQ_LENGTH_SHIFT;
    }
}

/// Encoding strategy for `DeflateEncoder`.
/// Mirrors `zune_inflate::encoder::DeflateEncodingStrategy`.
pub enum DeflateEncodingStrategy {
    NoCompression,

    pub fn toLevel(): u8 {
        return switch (_) {
            DeflateEncodingStrategy.NoCompression => 0,
        };
    }
}

/// Options controlling `DeflateEncoder`.
/// Mirrors `zune_inflate::encoder::DeflateEncodingOptions`.
pub struct DeflateEncodingOptions {
    pub strategy: DeflateEncodingStrategy = DeflateEncodingStrategy.NoCompression;

    pub static fn default(): DeflateEncodingOptions {
        return DeflateEncodingOptions {
            strategy: DeflateEncodingStrategy.NoCompression,
        };
    }
}

/// A pure-CP Deflate / Zlib / Gzip encoder producing RFC 1951 / 1950 / 1952
/// compliant streams (uncompressed stored blocks, matching upstream `DeflateEncoder`).
pub struct DeflateEncoder {
    pub data: []const u8;
    pub options: DeflateEncodingOptions;
    pub output_position: usize = 0;
    pub input_position: usize = 0;
    pub output: CpVec<u8>;

    /// Creates a new `DeflateEncoder` with default options (`NoCompression`).
    pub static fn init(data: []const u8): DeflateEncoder {
        return DeflateEncoder.newWithOptions(data, DeflateEncodingOptions.default());
    }

    /// Creates a new `DeflateEncoder` with explicit `DeflateEncodingOptions`.
    pub static fn newWithOptions(
        data: []const u8,
        options: DeflateEncodingOptions
    ): DeflateEncoder {
        return DeflateEncoder {
            data: data,
            options: options,
            output_position: 0,
            input_position: 0,
            output: CpVec<u8>.new(),
        };
    }

    /// Writes the 2-byte RFC 1950 Zlib header (CM=8, CINFO=7, FLEVEL, FCHECK).
    fn writeZlibHeader(*_) {
        const ZLIB_CM_DEFLATE: u16 = 8;
        const ZLIB_CINFO_32K_WINDOW: u16 = 7;

        const level_hint: u16 = _.options.strategy.toLevel() as u16;
        let hdr: u16 = (ZLIB_CM_DEFLATE << 8) | (ZLIB_CINFO_32K_WINDOW << 12);
        hdr = hdr | (level_hint << 6);
        hdr = hdr | (31 - (hdr % 31));

        _.output.push(((hdr >> 8) & 0xFF) as u8);
        _.output.push((hdr & 0xFF) as u8);
        _.output_position += 2;
    }

    /// Writes a minimal 10-byte RFC 1952 Gzip header.
    fn writeGzipHeader(*_) {
        _.output.push(GZIP_ID1);
        _.output.push(GZIP_ID2);
        _.output.push(GZIP_CM_DEFLATE);
        _.output.push(0); // FLG
        _.output.push(0); // MTIME[0]
        _.output.push(0); // MTIME[1]
        _.output.push(0); // MTIME[2]
        _.output.push(0); // MTIME[3]
        _.output.push(0); // XFL
        _.output.push(255); // OS = unknown
        _.output_position += 10;
    }

    /// Encodes `bytes` from `data` as RFC 1951 uncompressed stored blocks (BTYPE=00).
    fn encodeNoCompression(*_, bytes: usize) {
        const final_position = _.input_position + bytes;

        // Zero-length input still requires one empty stored block for a valid DEFLATE stream.
        if (_.data.len == 0) {
            _.output.push((1 | (DEFLATE_BLOCKTYPE_UNCOMPRESSED << 1)) as u8);
            // LEN = 0x0000, NLEN = 0xFFFF (little-endian)
            _.output.push(0x00);
            _.output.push(0x00);
            _.output.push(0xFF);
            _.output.push(0xFF);
            _.output_position += 5;
            return;
        }

        while (true) {
            let bfinal: u64 = 0;
            let len: usize = 65535;
            const remaining = final_position - _.input_position;
            if (remaining <= 65535) {
                bfinal = 1;
                len = remaining;
            }

            // BFINAL (1 bit) | BTYPE=00 (2 bits)
            _.output.push((bfinal | (DEFLATE_BLOCKTYPE_UNCOMPRESSED << 1)) as u8);
            _.output_position += 1;

            const len_u16: u16 = len as u16;
            const nlen_u16: u16 = ~len_u16;

            // LEN (little-endian)
            _.output.push((len_u16 & 0xFF) as u8);
            _.output.push(((len_u16 >> 8) & 0xFF) as u8);
            // NLEN (little-endian)
            _.output.push((nlen_u16 & 0xFF) as u8);
            _.output.push(((nlen_u16 >> 8) & 0xFF) as u8);
            _.output_position += 4;

            let i: usize = 0;
            while (i < len) {
                _.output.push(_.data[_.input_position + i]);
                i += 1;
            }
            _.output_position += len;
            _.input_position += len;

            if (_.input_position >= final_position) {
                break;
            }
        }
    }

    /// Encodes `data` as a raw RFC 1951 Deflate stream into `_.output`.
    pub fn encodeDeflate(*_) {
        switch (_.options.strategy) {
            DeflateEncodingStrategy.NoCompression => {
                _.encodeNoCompression(_.data.len);
            },
        }
    }

    /// Encodes `data` as a raw RFC 1951 Deflate stream and returns the encoded `CpVec<u8>`.
    pub fn encodeDeflateToVec(*_): CpVec<u8> {
        _.output.clear();
        _.output_position = 0;
        _.input_position = 0;
        _.encodeDeflate();
        let res: CpVec<u8> = CpVec<u8>.new();
        const s = _.output.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            res.push(s[i]);
            i += 1;
        }
        return res;
    }

    /// Encodes `data` as an RFC 1950 Zlib stream (2-byte header + deflate + 4-byte Adler-32).
    pub fn encodeZlib(*_): CpVec<u8> {
        _.output.clear();
        _.output_position = 0;
        _.input_position = 0;

        _.writeZlibHeader();
        _.encodeDeflate();

        const hash = calcAdlerHash(_.data);
        _.output.push(((hash >> 24) & 0xFF) as u8);
        _.output.push(((hash >> 16) & 0xFF) as u8);
        _.output.push(((hash >> 8) & 0xFF) as u8);
        _.output.push((hash & 0xFF) as u8);
        _.output_position += 4;

        let res: CpVec<u8> = CpVec<u8>.new();
        const s = _.output.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            res.push(s[i]);
            i += 1;
        }
        return res;
    }

    /// Encodes `data` as an RFC 1952 Gzip stream (10-byte header + deflate + CRC-32 + ISIZE).
    pub fn encodeGzip(*_): CpVec<u8> {
        _.output.clear();
        _.output_position = 0;
        _.input_position = 0;

        _.writeGzipHeader();
        _.encodeDeflate();

        const crc = gzipCrc32(_.data);
        _.output.push((crc & 0xFF) as u8);
        _.output.push(((crc >> 8) & 0xFF) as u8);
        _.output.push(((crc >> 16) & 0xFF) as u8);
        _.output.push(((crc >> 24) & 0xFF) as u8);

        const isize_val: u32 = (_.data.len & 0xFFFFFFFF) as u32;
        _.output.push((isize_val & 0xFF) as u8);
        _.output.push(((isize_val >> 8) & 0xFF) as u8);
        _.output.push(((isize_val >> 16) & 0xFF) as u8);
        _.output.push(((isize_val >> 24) & 0xFF) as u8);
        _.output_position += 8;

        let res: CpVec<u8> = CpVec<u8>.new();
        const s = _.output.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            res.push(s[i]);
            i += 1;
        }
        return res;
    }

    /// Releases the encoder's internal staging buffer.
    pub fn deinit(*_) {
        _.output.deinit();
    }
}
