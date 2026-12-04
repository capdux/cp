// Source: crates.io/object (https://github.com/gimli-rs/object)
// GNU-style `.zdebug_*` compressed section parsing mirroring
// `object::read::gnu_compression`.

import { CompressionFormat } from "../common.cp";
import { u64FromBeBytes } from "../endian.cp";
import { CompressedData, CompressedFileRange, ReadObjError, bytesStartsWith } from "./mod.cp";

const FEATURE_OBJECT_COMPRESSION: bool = true;

/// Magic header prefix for GNU-style zlib-compressed debug sections (`"ZLIB"`).
pub const GNU_ZLIB_MAGIC: [4]u8 = [0x5A, 0x4C, 0x49, 0x42];

/// Byte length of the GNU compression header (`"ZLIB"` + 8-byte big-endian uncompressed size).
pub const GNU_COMPRESSION_HEADER_LEN: usize = 12;

/// Parsed GNU compression header (`"ZLIB"` + 64-bit big-endian uncompressed length).
@cfg(FEATURE_OBJECT_COMPRESSION)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct GnuCompressionHeader {
    /// 4-byte magic (`"ZLIB"`).
    pub magic: [4]u8,
    /// Uncompressed section length in bytes.
    pub uncompressed_size: u64 = 0,

    /// Parse a GNU compression header from the start of `data`.
    pub static fn parse(data: []const u8): ReadObjError!GnuCompressionHeader {
        if (data.len < GNU_COMPRESSION_HEADER_LEN) {
            return ReadObjError.InvalidCompression;
        }
        if (data[0] != 0x5A || data[1] != 0x4C || data[2] != 0x49 || data[3] != 0x42) {
            return ReadObjError.InvalidCompression;
        }
        const sz_bytes: [8]u8 = [
            data[4], data[5], data[6], data[7],
            data[8], data[9], data[10], data[11],
        ];
        const magic_arr: [4]u8 = [data[0], data[1], data[2], data[3]];
        return GnuCompressionHeader {
            magic: magic_arr,
            uncompressed_size: u64FromBeBytes(sz_bytes),
        };
    }
}

/// Return true if a section name uses the GNU compressed debug prefix (`.zdebug_` or `__zdebug_`).
@cfg(FEATURE_OBJECT_COMPRESSION)
pub fn isGnuCompressedSectionName(name: []const u8): bool {
    const dot_zdebug: [8]u8 = [0x2E, 0x7A, 0x64, 0x65, 0x62, 0x75, 0x67, 0x5F];
    const mach_zdebug: [9]u8 = [0x5F, 0x5F, 0x7A, 0x64, 0x65, 0x62, 0x75, 0x67, 0x5F];
    return bytesStartsWith(name, dot_zdebug[0..8]) || bytesStartsWith(name, mach_zdebug[0..9]);
}

/// Inspect a GNU-compressed section at file offset `section_offset` and return its `CompressedFileRange`.
@cfg(FEATURE_OBJECT_COMPRESSION)
pub fn gnuCompressedFileRange(file_data: []const u8, section_offset: u64, section_size: u64): ReadObjError!CompressedFileRange {
    const start = section_offset as usize;
    const len = section_size as usize;
    if (start > file_data.len || len > file_data.len - start || len < GNU_COMPRESSION_HEADER_LEN) {
        return ReadObjError.InvalidCompression;
    }
    const hdr = GnuCompressionHeader.parse(file_data[start..(start + GNU_COMPRESSION_HEADER_LEN)])?;
    return CompressedFileRange {
        format: CompressionFormat.Zlib,
        offset: section_offset + (GNU_COMPRESSION_HEADER_LEN as u64),
        compressed_size: section_size - (GNU_COMPRESSION_HEADER_LEN as u64),
        uncompressed_size: hdr.uncompressed_size,
    };
}

/// Inspect a GNU-compressed section byte slice and return its `CompressedData`.
@cfg(FEATURE_OBJECT_COMPRESSION)
pub fn gnuCompressedData(section_data: []const u8): ReadObjError!CompressedData {
    if (section_data.len < GNU_COMPRESSION_HEADER_LEN) {
        return ReadObjError.InvalidCompression;
    }
    const hdr = GnuCompressionHeader.parse(section_data[0..GNU_COMPRESSION_HEADER_LEN])?;
    return CompressedData {
        format: CompressionFormat.Zlib,
        data: section_data[GNU_COMPRESSION_HEADER_LEN..section_data.len],
        uncompressed_size: hdr.uncompressed_size,
    };
}
