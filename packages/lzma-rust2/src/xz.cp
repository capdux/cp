// lzma-rust2/src/xz.cp
// XZ container format codec (VLI, Stream Header/Footer, FilterId/FilterConfig,
// BlockHeader, XzIndex, multi-stream scanner, XzReader, XzReaderMt, XzWriter,
// XzWriterMt, and one-shot encode/decode APIs)
// matching crates.io/lzma-rust2@0.26.0:
//   - src/xz.rs
//   - src/xz/reader.rs
//   - src/xz/reader_mt.rs
//   - src/xz/writer.rs
//   - src/xz/writer_mt.rs

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { readU32LE, readU64LE, writeU32LE, writeU64LE } from "cap:bin";
import { LzmaErrorKind, LzmaErrorSet, LzmaError } from "./error.cp";
import {
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    DEFAULT_DICT_SIZE,
    decodeLzma2DictSize,
    encodeLzma2DictSize,
} from "./state.cp";
import {
    CheckType,
    Crc32Hasher,
    crc32,
    Crc64Hasher,
    crc64,
    ChecksumState,
} from "./crc.cp";
import { LzmaOptions } from "./lzma_encoder.cp";
import { decodeLzma2WithDictAlloc } from "./lzma2_decoder.cp";
import { Lzma2Options, encodeLzma2Alloc } from "./lzma2_encoder.cp";
import { DeltaCoder } from "./filter_delta.cp";
import { BcjKind, bcjEncodeAlloc, bcjDecodeAlloc } from "./filter_bcj.cp";

// ============================================================================
// Constants
// ============================================================================

/// 6-byte XZ Stream Header magic (`\xFD7zXZ\x00`).
pub const XZ_HEADER_MAGIC: [6]u8 = [0xFD, 0x37, 0x7A, 0x58, 0x5A, 0x00];

/// 2-byte XZ Stream Footer magic (`"YZ"`).
pub const XZ_FOOTER_MAGIC: [2]u8 = [0x59, 0x5A];

/// Fixed size of an XZ Stream Header in bytes.
pub const XZ_STREAM_HEADER_SIZE: usize = 12;

/// Fixed size of an XZ Stream Footer in bytes.
pub const XZ_STREAM_FOOTER_SIZE: usize = 12;

/// Minimum size of a valid XZ stream (12 header + 8 empty index + 12 footer).
pub const XZ_MIN_STREAM_SIZE: usize = 32;

/// Maximum number of filters allowed in an XZ block filter chain.
pub const XZ_MAX_FILTERS: usize = 4;

/// Maximum number of pre-filters (excluding the mandatory trailing LZMA2 filter).
pub const XZ_MAX_PRE_FILTERS: usize = 3;

/// Minimum and maximum XZ Block Header sizes in bytes.
pub const XZ_BLOCK_HEADER_MIN_SIZE: usize = 8;
pub const XZ_BLOCK_HEADER_MAX_SIZE: usize = 1024;

/// Maximum 63-bit value representable as an XZ Variable-Length Integer (VLI).
pub const XZ_VLI_MAX: u64 = 0x7FFFFFFFFFFFFFFF;

/// Maximum encoded byte length of an XZ VLI.
pub const XZ_VLI_MAX_BYTES: usize = 9;

/// Maximum worker count cap for MT readers/writers.
pub const XZ_MAX_WORKERS: u32 = 256;

/// Sentinel value indicating no memory limit in KiB.
pub const XZ_MEM_LIMIT_UNLIMITED: u32 = 0xFFFFFFFF;

/// Progress increment granularity for MT writer (64 KiB).
pub const XZ_MT_PROGRESS_CHUNK_SIZE: usize = 64 * 1024;

// ============================================================================
// XZ Variable-Length Integer (VLI, 63-bit) Codec
// ============================================================================

/// Result of decoding an XZ variable-length integer.
pub struct VliDecodeResult {
    pub value: u64,
    pub bytes_read: usize,
}

/// Returns the number of bytes required to encode `value` as an XZ VLI (1..=9).
pub fn vliSize(value: u64): usize {
    if (value == 0) return 1;
    let v = value;
    let count: usize = 0;
    while (v > 0) {
        count += 1;
        v >>= 7;
    }
    return count;
}

/// Counts the byte length of an encoded VLI prefix in `data`.
pub fn vliEncodedLen(data: []const u8): usize {
    let i: usize = 0;
    while (i < data.len and i < XZ_VLI_MAX_BYTES) {
        if ((data[i] & 0x80) == 0) {
            return i + 1;
        }
        i += 1;
    }
    return data.len;
}

/// Encodes a 63-bit unsigned integer `value` into `out` as an XZ VLI.
/// Returns the number of bytes written (`1..=9`).
pub fn encodeVli(value: u64, out: []u8): !usize {
    if (value > XZ_VLI_MAX) {
        return LzmaErrorSet.InvalidInput;
    }
    const needed = vliSize(value);
    if (out.len < needed) {
        return LzmaErrorSet.BufferTooSmall;
    }

    let v = value;
    let i: usize = 0;
    while (v >= 0x80) {
        out[i] = ((v & 0x7F) as u8) | 0x80;
        v >>= 7;
        i += 1;
    }
    out[i] = (v & 0x7F) as u8;
    return i + 1;
}

/// Decodes an XZ 63-bit VLI from the beginning of `data`.
pub fn decodeVli(data: []const u8): !VliDecodeResult {
    if (data.len == 0) {
        return LzmaErrorSet.UnexpectedEof;
    }

    let result: u64 = 0;
    let shift: u32 = 0;
    let i: usize = 0;

    while (i < data.len) {
        if (i >= XZ_VLI_MAX_BYTES or shift >= 63) {
            return LzmaErrorSet.InvalidData;
        }
        const b = data[i];
        const s: u6 = @intCast(shift);
        result |= ((b & 0x7F) as u64) << s;
        i += 1;
        shift += 7;

        if ((b & 0x80) == 0) {
            return VliDecodeResult {
                value: result,
                bytes_read: i,
            };
        }
    }

    return LzmaErrorSet.UnexpectedEof;
}

/// Decodes an XZ VLI and returns only its numeric value.
pub fn decodeVliValue(data: []const u8): !u64 {
    const res = decodeVli(data) ?;
    return res.value;
}

/// Appends an encoded VLI to a byte list.
fn appendVli(allocator: std.mem.Allocator, out: *std.ArrayList(u8), value: u64): !usize {
    let tmp: [9]u8 = [0; 9];
    const n = encodeVli(value, tmp[0..]) ?;
    out.appendSlice(allocator, tmp[0..n]) catch return LzmaErrorSet.OutOfMemory;
    return n;
}

/// Computes the 0..=3 zero padding bytes needed to align `len` to a 4-byte boundary.
pub fn pad4Remainder(len: u64): usize {
    return ((4 - (len % 4)) % 4) as usize;
}

/// Rounds `len` up to the next multiple of 4.
pub fn alignUp4(len: u64): u64 {
    return len + (pad4Remainder(len) as u64);
}

/// Updates a CRC-32 hasher with `count` zero bytes (0..=3).
fn updateCrc32ZeroPad(hasher: *Crc32Hasher, count: usize) {
    const zeros: [4]u8 = [0, 0, 0, 0];
    if (count > 0 and count <= 4) {
        hasher.update(zeros[0..count]);
    }
}

/// Appends `count` zero bytes (0..=3) to `out`.
fn appendZeroPad(allocator: std.mem.Allocator, out: *std.ArrayList(u8), count: usize): !void {
    const zeros: [4]u8 = [0, 0, 0, 0];
    if (count > 0 and count <= 4) {
        out.appendSlice(allocator, zeros[0..count]) catch return LzmaErrorSet.OutOfMemory;
    }
}

/// Returns true if `bytes` starts with the 6-byte XZ header magic.
pub fn hasXzHeaderMagic(bytes: []const u8): bool {
    if (bytes.len < 6) return false;
    return bytes[0] == XZ_HEADER_MAGIC[0] and
        bytes[1] == XZ_HEADER_MAGIC[1] and
        bytes[2] == XZ_HEADER_MAGIC[2] and
        bytes[3] == XZ_HEADER_MAGIC[3] and
        bytes[4] == XZ_HEADER_MAGIC[4] and
        bytes[5] == XZ_HEADER_MAGIC[5];
}

/// Returns true if `bytes` equals the 2-byte XZ footer magic (`"YZ"`).
pub fn hasXzFooterMagic(bytes: []const u8): bool {
    if (bytes.len < 2) return false;
    return bytes[0] == XZ_FOOTER_MAGIC[0] and bytes[1] == XZ_FOOTER_MAGIC[1];
}

// ============================================================================
// StreamFlags (12-byte Stream Header & 12-byte Stream Footer)
// ============================================================================

/// Represents XZ Stream Header / Stream Footer metadata with CRC-32 validation.
pub struct StreamFlags {
    pub check_type: CheckType,
    pub backward_size: u32,

    /// Constructs StreamFlags for a stream header with the given check type.
    pub static fn init(check_type: CheckType): StreamFlags {
        return StreamFlags {
            check_type: check_type,
            backward_size: 0,
        };
    }

    /// Constructs StreamFlags for a stream footer from `check_type` and `index_size`.
    pub static fn initFooter(check_type: CheckType, index_size: u64): !StreamFlags {
        if (index_size < 8 or (index_size % 4) != 0) {
            return LzmaErrorSet.InvalidFooter;
        }
        const blocks4 = (index_size / 4) - 1;
        if (blocks4 > 0xFFFFFFFF) {
            return LzmaErrorSet.InvalidFooter;
        }
        return StreamFlags {
            check_type: check_type,
            backward_size: blocks4 as u32,
        };
    }

    /// Returns the 2-byte raw stream flags `[0x00, check_type_id]`.
    pub fn rawFlagsBytes(): [2]u8 {
        const b1: u8 = @intFromEnum(_.check_type);
        const out: [2]u8 = [0, b1];
        return out;
    }

    /// Returns the declared Index byte size `((backward_size + 1) * 4)`.
    pub fn indexSizeBytes(): u64 {
        return ((_.backward_size as u64) + 1) * 4;
    }

    /// Returns true if two `StreamFlags` agree on their check type (header vs footer).
    pub fn matches(other: StreamFlags): bool {
        return _.check_type == other.check_type;
    }

    /// Parses and validates a 12-byte XZ Stream Header:
    /// `[magic(6) | flags(2) | crc32(4)]`.
    pub static fn parseHeader(bytes: []const u8): !StreamFlags {
        if (bytes.len < XZ_STREAM_HEADER_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (!hasXzHeaderMagic(bytes[0..6])) {
            return LzmaErrorSet.InvalidHeader;
        }
        const flags = bytes[6..8];
        const expected_crc = readU32LE(bytes, 8) ?? return LzmaErrorSet.InvalidHeader;
        const actual_crc = crc32(flags);
        if (expected_crc != actual_crc) {
            return LzmaErrorSet.ChecksumMismatch;
        }
        // Reserved bits check comes after CRC32 verification.
        if (flags[0] != 0x00 or (flags[1] & 0xF0) != 0) {
            return LzmaErrorSet.UnsupportedCheck;
        }
        const ct = CheckType.fromId(flags[1]) ?? return LzmaErrorSet.UnsupportedCheck;
        return StreamFlags {
            check_type: ct,
            backward_size: 0,
        };
    }

    /// Encodes a 12-byte XZ Stream Header into `out`.
    pub fn encodeHeader(out: *[12]u8) {
        let i: usize = 0;
        while (i < 6) {
            out[i] = XZ_HEADER_MAGIC[i];
            i += 1;
        }
        const flags = _.rawFlagsBytes();
        out[6] = flags[0];
        out[7] = flags[1];
        const c = crc32(flags[0..]);
        * = writeU32LE(out[0..], 8, c);
    }

    /// Returns the 12-byte encoded XZ Stream Header.
    pub fn toHeaderBytes(): [12]u8 {
        let buf: [12]u8 = [0; 12];
        _.encodeHeader(&buf);
        return buf;
    }

    /// Parses and validates a 12-byte XZ Stream Footer:
    /// `[crc32(4) | backward_size(4) | flags(2) | "YZ"(2)]`.
    pub static fn parseFooter(bytes: []const u8): !StreamFlags {
        if (bytes.len < XZ_STREAM_FOOTER_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (!hasXzFooterMagic(bytes[10..12])) {
            return LzmaErrorSet.InvalidFooter;
        }
        const expected_crc = readU32LE(bytes, 0) ?? return LzmaErrorSet.InvalidFooter;
        const actual_crc = crc32(bytes[4..10]);
        if (expected_crc != actual_crc) {
            return LzmaErrorSet.ChecksumMismatch;
        }
        const backward_size = readU32LE(bytes, 4) ?? return LzmaErrorSet.InvalidFooter;
        if (bytes[8] != 0x00 or (bytes[9] & 0xF0) != 0) {
            return LzmaErrorSet.UnsupportedCheck;
        }
        const ct = CheckType.fromId(bytes[9]) ?? return LzmaErrorSet.UnsupportedCheck;
        return StreamFlags {
            check_type: ct,
            backward_size: backward_size,
        };
    }

    /// Encodes a 12-byte XZ Stream Footer into `out` using `index_size`.
    pub fn encodeFooter(out: *[12]u8, index_size: u64): !void {
        const footer_flags = StreamFlags.initFooter(_.check_type, index_size) ?;
        * = writeU32LE(out[0..], 4, footer_flags.backward_size);
        const raw = footer_flags.rawFlagsBytes();
        out[8] = raw[0];
        out[9] = raw[1];
        out[10] = XZ_FOOTER_MAGIC[0];
        out[11] = XZ_FOOTER_MAGIC[1];
        const c = crc32(out[4..10]);
        * = writeU32LE(out[0..], 0, c);
    }

    /// Returns the 12-byte encoded XZ Stream Footer for `index_size`.
    pub fn toFooterBytes(index_size: u64): ![12]u8 {
        let buf: [12]u8 = [0; 12];
        _.encodeFooter(&buf, index_size) ?;
        return buf;
    }
}

// ============================================================================
// FilterId & FilterConfig
// ============================================================================

/// Standard XZ filter identifiers matching the XZ 1.0.4 specification.
pub enum FilterId: u8 {
    Delta = 0x03,
    X86 = 0x04,
    PowerPc = 0x05,
    Ia64 = 0x06,
    Arm = 0x07,
    ArmThumb = 0x08,
    Sparc = 0x09,
    Arm64 = 0x0A,
    RiscV = 0x0B,
    Lzma2 = 0x21,

    /// Converts a raw XZ VLI filter ID into `FilterId`.
    pub static fn fromId(id: u64): !FilterId {
        return switch (id) {
            0x03 => FilterId.Delta,
            0x04 => FilterId.X86,
            0x05 => FilterId.PowerPc,
            0x06 => FilterId.Ia64,
            0x07 => FilterId.Arm,
            0x08 => FilterId.ArmThumb,
            0x09 => FilterId.Sparc,
            0x0A => FilterId.Arm64,
            0x0B => FilterId.RiscV,
            0x21 => FilterId.Lzma2,
            else => LzmaErrorSet.UnsupportedFilter,
        };
    }

    /// Returns the numeric XZ filter ID as `u64`.
    pub fn toId(): u64 {
        return @intFromEnum(_) as u64;
    }

    /// Returns true if this filter is the mandatory final LZMA2 filter.
    pub fn isLzma2(): bool {
        return _ == FilterId.Lzma2;
    }

    /// Returns true if this filter is the Delta pre-filter.
    pub fn isDelta(): bool {
        return _ == FilterId.Delta;
    }

    /// Returns true if this filter is one of the 8 BCJ executable pre-filters.
    pub fn isBcj(): bool {
        return switch (_) {
            FilterId.X86,
            FilterId.PowerPc,
            FilterId.Ia64,
            FilterId.Arm,
            FilterId.ArmThumb,
            FilterId.Sparc,
            FilterId.Arm64,
            FilterId.RiscV => true,
            else => false,
        };
    }

    /// Required start-offset alignment in bytes for BCJ filters (`1` for non-BCJ).
    pub fn bcjAlignment(): u32 {
        return switch (_) {
            FilterId.X86 => 1,
            FilterId.PowerPc => 4,
            FilterId.Ia64 => 16,
            FilterId.Arm => 4,
            FilterId.ArmThumb => 2,
            FilterId.Sparc => 4,
            FilterId.Arm64 => 4,
            FilterId.RiscV => 2,
            else => 1,
        };
    }

    /// Converts a BCJ `FilterId` to its corresponding `BcjKind`, or `null` otherwise.
    pub fn toBcjKind(): BcjKind? {
        return switch (_) {
            FilterId.X86 => BcjKind.X86,
            FilterId.PowerPc => BcjKind.PowerPc,
            FilterId.Ia64 => BcjKind.Ia64,
            FilterId.Arm => BcjKind.Arm,
            FilterId.ArmThumb => BcjKind.ArmThumb,
            FilterId.Sparc => BcjKind.Sparc,
            FilterId.Arm64 => BcjKind.Arm64,
            FilterId.RiscV => BcjKind.RiscV,
            else => null,
        };
    }

    /// Returns a human-readable filter name.
    pub fn name(): []const u8 {
        return switch (_) {
            FilterId.Delta => "Delta",
            FilterId.X86 => "BCJ-x86",
            FilterId.PowerPc => "BCJ-PowerPC",
            FilterId.Ia64 => "BCJ-IA64",
            FilterId.Arm => "BCJ-ARM",
            FilterId.ArmThumb => "BCJ-ARMThumb",
            FilterId.Sparc => "BCJ-SPARC",
            FilterId.Arm64 => "BCJ-ARM64",
            FilterId.RiscV => "BCJ-RISCV",
            FilterId.Lzma2 => "LZMA2",
        };
    }
}

/// Configuration for a single filter in an XZ block filter chain (up to 4 per block).
pub struct FilterConfig {
    pub id: FilterId,
    /// Filter-specific property:
    /// - `Delta`: distance in bytes (`1..=256`)
    /// - `BCJ`:   start offset (must be aligned to `id.bcjAlignment()`)
    /// - `Lzma2`: dictionary size in bytes (`4096..=0xFFFFFFFF`)
    pub property: u32,

    /// Creates a Delta filter configuration with distance `1..=256`.
    pub static fn delta(distance: u32): FilterConfig {
        return FilterConfig { id: FilterId.Delta, property: distance };
    }

    /// Creates a BCJ filter configuration with optional start offset.
    pub static fn bcj(id: FilterId, start_offset: u32): FilterConfig {
        return FilterConfig { id: id, property: start_offset };
    }

    /// Creates an LZMA2 filter configuration with the specified dictionary size.
    pub static fn lzma2(dict_size: u32): FilterConfig {
        return FilterConfig { id: FilterId.Lzma2, property: dict_size };
    }

    /// Validates this filter's property constraints.
    pub fn validate(): !void {
        if (_.id == FilterId.Delta) {
            if (_.property < 1 or _.property > 256) {
                return LzmaErrorSet.UnsupportedProperties;
            }
            return;
        }
        if (_.id == FilterId.Lzma2) {
            if (_.property < DICT_SIZE_MIN) {
                return LzmaErrorSet.DictSizeTooSmall;
            }
            return;
        }
        const align_req = _.id.bcjAlignment();
        if (align_req > 1 and (_.property % align_req) != 0) {
            return LzmaErrorSet.UnsupportedProperties;
        }
    }

    /// Encodes this filter's ID, property size, and property payload into `out`.
    pub fn encodeInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        _.validate() ?;
        * = appendVli(allocator, out, _.id.toId()) ?;

        if (_.id == FilterId.Delta) {
            * = appendVli(allocator, out, 1) ?;
            const dist_byte: u8 = (_.property - 1) as u8;
            out.append(allocator, dist_byte) catch return LzmaErrorSet.OutOfMemory;
        } else if (_.id == FilterId.Lzma2) {
            * = appendVli(allocator, out, 1) ?;
            const dict_prop = encodeLzma2DictSize(_.property);
            out.append(allocator, dict_prop) catch return LzmaErrorSet.OutOfMemory;
        } else {
            // BCJ filter: 0 bytes if start_offset == 0, else 4-byte LE start_offset.
            if (_.property == 0) {
                * = appendVli(allocator, out, 0) ?;
            } else {
                * = appendVli(allocator, out, 4) ?;
                let off_buf: [4]u8 = [0; 4];
                * = writeU32LE(off_buf[0..], 0, _.property);
                out.appendSlice(allocator, off_buf[0..]) catch return LzmaErrorSet.OutOfMemory;
            }
        }
    }
}

/// Validates a complete XZ filter chain: `1..=4` filters, last filter must be
/// `Lzma2`, and no earlier filter may be `Lzma2`.
pub fn validateFilterChain(filters: []const FilterConfig): !void {
    if (filters.len == 0 or filters.len > XZ_MAX_FILTERS) {
        return LzmaErrorSet.InvalidInput;
    }
    let i: usize = 0;
    while (i < filters.len) {
        filters[i].validate() ?;
        const is_last = (i + 1 == filters.len);
        if (is_last and filters[i].id != FilterId.Lzma2) {
            return LzmaErrorSet.UnsupportedFilter;
        }
        if (!is_last and filters[i].id == FilterId.Lzma2) {
            return LzmaErrorSet.UnsupportedFilter;
        }
        i += 1;
    }
}

/// Estimates decoder memory usage in KiB for an LZMA2 dictionary size.
pub fn estimateXzBlockMemoryKb(dict_size: u32): u32 {
    const base_kb: u64 = 32;
    const dict_kb: u64 = ((dict_size as u64) + 1023) / 1024;
    const total = base_kb + dict_kb;
    if (total > 0xFFFFFFFF) return 0xFFFFFFFF;
    return total as u32;
}

// ============================================================================
// BlockHeader (encode / decode with 4-byte padding & CRC-32)
// ============================================================================

/// Parsed or constructed XZ Block Header.
pub struct BlockHeader {
    pub header_size: usize,
    pub compressed_size: u64?,
    pub uncompressed_size: u64?,
    pub filter_count: usize,
    pub filters: [4]FilterConfig,

    /// Constructs a validated `BlockHeader` from a slice of 1..=4 filter configs.
    pub static fn init(
        filter_slice: []const FilterConfig,
        compressed_size: u64?,
        uncompressed_size: u64?,
    ): !BlockHeader {
        validateFilterChain(filter_slice) ?;

        let arr: [4]FilterConfig = [
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
        ];
        let i: usize = 0;
        while (i < filter_slice.len) {
            arr[i] = filter_slice[i];
            i += 1;
        }

        // Compute exact encoded header size (1 size byte + body + padding + 4 CRC32).
        let body_len: usize = 1; // block_flags
        if (cs := compressed_size) {
            if (cs > XZ_VLI_MAX) return LzmaErrorSet.InvalidInput;
            body_len += vliSize(cs);
        }
        if (us := uncompressed_size) {
            if (us > XZ_VLI_MAX) return LzmaErrorSet.InvalidInput;
            body_len += vliSize(us);
        }
        let fi: usize = 0;
        while (fi < filter_slice.len) {
            const fc = filter_slice[fi];
            body_len += vliSize(fc.id.toId());
            if (fc.id == FilterId.Delta or fc.id == FilterId.Lzma2) {
                body_len += 2; // props_size(1) + prop_byte(1)
            } else if (fc.property == 0) {
                body_len += 1; // props_size(0)
            } else {
                body_len += 5; // props_size(4) + 4-byte LE offset
            }
            fi += 1;
        }

        const raw_total: u64 = (1 + body_len + 4) as u64;
        const aligned_size: usize = alignUp4(raw_total) as usize;
        if (aligned_size < XZ_BLOCK_HEADER_MIN_SIZE or aligned_size > XZ_BLOCK_HEADER_MAX_SIZE) {
            return LzmaErrorSet.InvalidHeader;
        }

        return BlockHeader {
            header_size: aligned_size,
            compressed_size: compressed_size,
            uncompressed_size: uncompressed_size,
            filter_count: filter_slice.len,
            filters: arr,
        };
    }

    /// Parses an XZ Block Header from `bytes`.
    /// Returns `null` if `bytes[0] == 0x00` (which marks the start of the XZ Index).
    pub static fn parse(bytes: []const u8): !BlockHeader? {
        if (bytes.len == 0) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const size_encoded = bytes[0];
        if (size_encoded == 0) {
            return null;
        }

        const header_size: usize = ((size_encoded as usize) + 1) * 4;
        if (header_size < XZ_BLOCK_HEADER_MIN_SIZE or header_size > XZ_BLOCK_HEADER_MAX_SIZE) {
            return LzmaErrorSet.InvalidHeader;
        }
        if (bytes.len < header_size) {
            return LzmaErrorSet.UnexpectedEof;
        }

        // Verify header CRC-32 first so corrupt headers are reported as ChecksumMismatch.
        const crc_offset = header_size - 4;
        const expected_crc = readU32LE(bytes, crc_offset) ?? return LzmaErrorSet.InvalidHeader;
        const actual_crc = crc32(bytes[0..crc_offset]);
        if (expected_crc != actual_crc) {
            return LzmaErrorSet.ChecksumMismatch;
        }

        const block_flags = bytes[1];
        if ((block_flags & 0x3C) != 0) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        const num_filters: usize = ((block_flags & 0x03) + 1) as usize;
        const has_compressed_size = (block_flags & 0x40) != 0;
        const has_uncompressed_size = (block_flags & 0x80) != 0;

        let offset: usize = 2;
        let comp_size: u64? = null;
        let uncomp_size: u64? = null;

        if (has_compressed_size) {
            if (offset >= crc_offset) return LzmaErrorSet.InvalidHeader;
            const res = decodeVli(bytes[offset..crc_offset]) ?;
            comp_size = res.value;
            offset += res.bytes_read;
        }

        if (has_uncompressed_size) {
            if (offset >= crc_offset) return LzmaErrorSet.InvalidHeader;
            const res = decodeVli(bytes[offset..crc_offset]) ?;
            uncomp_size = res.value;
            offset += res.bytes_read;
        }

        let filters: [4]FilterConfig = [
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE),
        ];

        let fi: usize = 0;
        while (fi < num_filters) {
            if (offset >= crc_offset) return LzmaErrorSet.InvalidHeader;
            const id_res = decodeVli(bytes[offset..crc_offset]) ?;
            offset += id_res.bytes_read;
            const fid = FilterId.fromId(id_res.value) ?;

            if (offset >= crc_offset) return LzmaErrorSet.InvalidHeader;
            const psize_res = decodeVli(bytes[offset..crc_offset]) ?;
            offset += psize_res.bytes_read;
            const props_size = psize_res.value;

            let prop_val: u32 = 0;
            if (fid == FilterId.Delta) {
                if (props_size != 1 or offset + 1 > crc_offset) {
                    return LzmaErrorSet.InvalidHeader;
                }
                prop_val = (bytes[offset] as u32) + 1;
                offset += 1;
            } else if (fid == FilterId.Lzma2) {
                if (props_size != 1 or offset + 1 > crc_offset) {
                    return LzmaErrorSet.InvalidHeader;
                }
                const dict_prop = bytes[offset];
                offset += 1;
                prop_val = decodeLzma2DictSize(dict_prop) ?;
            } else {
                // BCJ filter
                if (props_size == 0) {
                    prop_val = 0;
                } else if (props_size == 4) {
                    if (offset + 4 > crc_offset) {
                        return LzmaErrorSet.InvalidHeader;
                    }
                    const start_off = readU32LE(bytes, offset) ?? return LzmaErrorSet.InvalidHeader;
                    offset += 4;
                    const align_req = fid.bcjAlignment();
                    if (align_req > 1 and (start_off % align_req) != 0) {
                        return LzmaErrorSet.InvalidHeader;
                    }
                    prop_val = start_off;
                } else {
                    return LzmaErrorSet.InvalidHeader;
                }
            }

            filters[fi] = FilterConfig { id: fid, property: prop_val };
            fi += 1;
        }

        validateFilterChain(filters[0..num_filters]) ?;

        // Remaining bytes up to crc_offset must all be zero padding.
        while (offset < crc_offset) {
            if (bytes[offset] != 0) {
                return LzmaErrorSet.InvalidHeader;
            }
            offset += 1;
        }

        return BlockHeader {
            header_size: header_size,
            compressed_size: comp_size,
            uncompressed_size: uncomp_size,
            filter_count: num_filters,
            filters: filters,
        };
    }

    /// Encodes this block header (with 4-byte zero padding and CRC-32) into `out`.
    /// Returns the total number of bytes written (`header_size`).
    pub fn encodeInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !usize {
        validateFilterChain(_.filters[0.._.filter_count]) ?;

        let body = std.ArrayList(u8).empty;
        defer body.deinit(allocator);

        let block_flags: u8 = (_.filter_count - 1) as u8;
        if (_.compressed_size != null) block_flags |= 0x40;
        if (_.uncompressed_size != null) block_flags |= 0x80;
        body.append(allocator, block_flags) catch return LzmaErrorSet.OutOfMemory;

        if (cs := _.compressed_size) {
            * = appendVli(allocator, &body, cs) ?;
        }
        if (us := _.uncompressed_size) {
            * = appendVli(allocator, &body, us) ?;
        }

        let fi: usize = 0;
        while (fi < _.filter_count) {
            _.filters[fi].encodeInto(allocator, &body) ?;
            fi += 1;
        }

        const total_needed: u64 = (1 + body.items.len + 4) as u64;
        const aligned_size: usize = alignUp4(total_needed) as usize;
        if (aligned_size < XZ_BLOCK_HEADER_MIN_SIZE or aligned_size > XZ_BLOCK_HEADER_MAX_SIZE) {
            return LzmaErrorSet.InvalidHeader;
        }

        const size_encoded: u8 = ((aligned_size / 4) - 1) as u8;
        const pad_len: usize = aligned_size - 1 - body.items.len - 4;

        let hasher = Crc32Hasher.init();
        const size_arr: [1]u8 = [size_encoded];
        hasher.update(size_arr[0..]);
        hasher.update(body.items);
        updateCrc32ZeroPad(&hasher, pad_len);
        const header_crc = hasher.finalize();

        out.append(allocator, size_encoded) catch return LzmaErrorSet.OutOfMemory;
        out.appendSlice(allocator, body.items) catch return LzmaErrorSet.OutOfMemory;
        appendZeroPad(allocator, out, pad_len) ?;

        let crc_buf: [4]u8 = [0; 4];
        * = writeU32LE(crc_buf[0..], 0, header_crc);
        out.appendSlice(allocator, crc_buf[0..]) catch return LzmaErrorSet.OutOfMemory;

        return aligned_size;
    }

    /// Encodes this block header into a newly allocated byte slice.
    pub fn encodeAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        * = _.encodeInto(allocator, &out) ?;
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    /// Returns the dictionary size of the trailing LZMA2 filter.
    pub fn lzma2DictSize(): !u32 {
        if (_.filter_count == 0 or _.filter_count > XZ_MAX_FILTERS) {
            return LzmaErrorSet.InvalidHeader;
        }
        const last = _.filters[_.filter_count - 1];
        if (last.id != FilterId.Lzma2) {
            return LzmaErrorSet.UnsupportedFilter;
        }
        return last.property;
    }

    /// Returns a slice of the active filter configurations (`1..=4`).
    pub fn activeFilters(): []const FilterConfig {
        return _.filters[0.._.filter_count];
    }

    /// Returns the estimated decoder memory usage in KiB for this block.
    pub fn estimatedMemoryKb(): u32 {
        const ds = _.lzma2DictSize() catch DEFAULT_DICT_SIZE;
        return estimateXzBlockMemoryKb(ds);
    }
}

// ============================================================================
// IndexRecord & XzIndex (encode / decode with 4-byte padding & CRC-32)
// ============================================================================

/// A single block record stored inside an XZ Index.
pub struct IndexRecord {
    /// Unpadded block size = `block_header_size + compressed_size + check_size`.
    pub unpadded_size: u64,
    /// Uncompressed size of the block in bytes.
    pub uncompressed_size: u64,

    pub static fn init(unpadded_size: u64, uncompressed_size: u64): IndexRecord {
        return IndexRecord {
            unpadded_size: unpadded_size,
            uncompressed_size: uncompressed_size,
        };
    }

    /// Returns the total byte span occupied by the block in the stream (4-byte aligned).
    pub fn paddedBlockSize(): u64 {
        return alignUp4(_.unpadded_size);
    }

    /// Validates that `unpadded_size` is non-zero and both values fit in 63-bit VLI.
    pub fn validate(): !void {
        if (_.unpadded_size == 0 or _.unpadded_size > XZ_VLI_MAX) {
            return LzmaErrorSet.InvalidIndex;
        }
        if (_.uncompressed_size > XZ_VLI_MAX) {
            return LzmaErrorSet.InvalidIndex;
        }
    }
}

/// XZ Index section (indicator 0x00 + record count + records + 4-byte padding + CRC-32).
pub struct XzIndex {
    allocator: std.mem.Allocator,
    records: std.ArrayList(IndexRecord),

    pub static fn init(allocator: std.mem.Allocator): XzIndex {
        return XzIndex {
            allocator: allocator,
            records: std.ArrayList(IndexRecord).empty,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.records.clearRetainingCapacity();
    }

    /// Appends a validated block record to the index.
    pub fn addRecord(*_, unpadded_size: u64, uncompressed_size: u64): !void {
        const rec = IndexRecord.init(unpadded_size, uncompressed_size);
        rec.validate() ?;
        _.records.append(_.allocator, rec) catch return LzmaErrorSet.OutOfMemory;
    }

    /// Returns the number of block records in this index.
    pub fn recordCount(): usize {
        return _.records.items.len;
    }

    /// Returns the record at `idx`, or `null` if out of bounds.
    pub fn recordAt(idx: usize): IndexRecord? {
        if (idx >= _.records.items.len) return null;
        return _.records.items[idx];
    }

    /// Returns the slice of all index records.
    pub fn recordsSlice(): []const IndexRecord {
        return _.records.items;
    }

    /// Returns the sum of `uncompressed_size` across all records (overflow checked).
    pub fn totalUncompressedSize(): !u64 {
        let total: u64 = 0;
        for (rec of _.records.items) {
            if (total > XZ_VLI_MAX - rec.uncompressed_size) {
                return LzmaErrorSet.InvalidIndex;
            }
            total += rec.uncompressed_size;
        }
        return total;
    }

    /// Returns the sum of 4-byte-aligned padded block sizes across all records.
    pub fn totalBlocksPaddedSize(): !u64 {
        let total: u64 = 0;
        for (rec of _.records.items) {
            const padded = rec.paddedBlockSize();
            if (total > XZ_VLI_MAX - padded) {
                return LzmaErrorSet.InvalidIndex;
            }
            total += padded;
        }
        return total;
    }

    /// Computes the exact encoded byte size of this Index (always a multiple of 4, >= 8).
    pub fn encodedSize(): u64 {
        let raw: u64 = 1; // 0x00 indicator
        raw += vliSize(_.records.items.len as u64) as u64;
        for (rec of _.records.items) {
            raw += vliSize(rec.unpadded_size) as u64;
            raw += vliSize(rec.uncompressed_size) as u64;
        }
        const pad = pad4Remainder(raw) as u64;
        return raw + pad + 4; // + CRC-32
    }

    /// Computes the 32-bit `backward_size` field stored in the XZ Stream Footer.
    pub fn backwardSize(): !u32 {
        const sz = _.encodedSize();
        const blocks4 = (sz / 4) - 1;
        if (blocks4 > 0xFFFFFFFF) {
            return LzmaErrorSet.InvalidIndex;
        }
        return blocks4 as u32;
    }

    /// Encodes the full Index (0x00 + count + records + zero padding + CRC-32) into `out`.
    /// Returns the number of bytes written.
    pub fn encodeInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !u64 {
        let payload = std.ArrayList(u8).empty;
        defer payload.deinit(allocator);

        payload.append(allocator, 0x00) catch return LzmaErrorSet.OutOfMemory;
        * = appendVli(allocator, &payload, _.records.items.len as u64) ?;

        for (rec of _.records.items) {
            rec.validate() ?;
            * = appendVli(allocator, &payload, rec.unpadded_size) ?;
            * = appendVli(allocator, &payload, rec.uncompressed_size) ?;
        }

        const pad_len = pad4Remainder(payload.items.len as u64);
        appendZeroPad(allocator, &payload, pad_len) ?;

        const idx_crc = crc32(payload.items);
        out.appendSlice(allocator, payload.items) catch return LzmaErrorSet.OutOfMemory;

        let crc_buf: [4]u8 = [0; 4];
        * = writeU32LE(crc_buf[0..], 0, idx_crc);
        out.appendSlice(allocator, crc_buf[0..]) catch return LzmaErrorSet.OutOfMemory;

        return (payload.items.len + 4) as u64;
    }

    /// Encodes this Index into a newly allocated byte slice.
    pub fn encodeAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        * = _.encodeInto(allocator, &out) ?;
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    /// Parses an XZ Index starting at `bytes[0]` (which must be the 0x00 indicator)
    /// into this `XzIndex`, verifying zero padding and CRC-32.
    /// Returns the total byte length of the parsed Index.
    pub fn parseFromBytes(*_, bytes: []const u8): !usize {
        _.reset();
        if (bytes.len < 8) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (bytes[0] != 0x00) {
            return LzmaErrorSet.InvalidIndex;
        }

        let offset: usize = 1;
        const count_res = decodeVli(bytes[offset..]) ?;
        offset += count_res.bytes_read;
        const num_records = count_res.value;

        let ri: u64 = 0;
        while (ri < num_records) {
            if (offset >= bytes.len) return LzmaErrorSet.UnexpectedEof;
            const unpadded_res = decodeVli(bytes[offset..]) ?;
            offset += unpadded_res.bytes_read;

            if (offset >= bytes.len) return LzmaErrorSet.UnexpectedEof;
            const uncomp_res = decodeVli(bytes[offset..]) ?;
            offset += uncomp_res.bytes_read;

            _.addRecord(unpadded_res.value, uncomp_res.value) ?;
            ri += 1;
        }

        const pad_len = pad4Remainder(offset as u64);
        if (offset + pad_len + 4 > bytes.len) {
            return LzmaErrorSet.UnexpectedEof;
        }

        let pi: usize = 0;
        while (pi < pad_len) {
            if (bytes[offset + pi] != 0) {
                return LzmaErrorSet.InvalidIndex;
            }
            pi += 1;
        }
        offset += pad_len;

        const expected_crc = readU32LE(bytes, offset) ?? return LzmaErrorSet.InvalidIndex;
        const actual_crc = crc32(bytes[0..offset]);
        if (expected_crc != actual_crc) {
            return LzmaErrorSet.ChecksumMismatch;
        }

        return offset + 4;
    }
}

// ============================================================================
// Filter Chain Execution Helpers (Delta + BCJ + LZMA2)
// ============================================================================

/// Applies pre-filters in forward order (`0 .. n-2`) and then LZMA2 compression
/// (filter `n-1`), returning the owned compressed block payload.
fn encodeBlockPayloadAlloc(
    allocator: std.mem.Allocator,
    plain: []const u8,
    filters: []const FilterConfig,
    lzma_options: LzmaOptions,
): ![]u8 {
    validateFilterChain(filters) ?;

    let owned_buf: []u8 = undefined;
    let has_owned: bool = false;
    errdefer {
        if (has_owned) {
            unsafe { allocator.free(owned_buf); }
        }
    }

    // Apply pre-filters 0 .. filters.len - 1 in forward order.
    let i: usize = 0;
    while (i + 1 < filters.len) {
        const fc = filters[i];
        const src: []const u8 = if (has_owned) owned_buf else plain;

        let next_buf: []u8 = undefined;
        if (fc.id == FilterId.Delta) {
            let delta = DeltaCoder.init(fc.property as usize) ?;
            next_buf = delta.encodeAlloc(allocator, src) ?;
        } else if (kind := fc.id.toBcjKind()) {
            next_buf = bcjEncodeAlloc(allocator, kind, fc.property as usize, src) ?;
        } else {
            return LzmaErrorSet.UnsupportedFilter;
        }

        if (has_owned) {
            unsafe { allocator.free(owned_buf); }
        }
        owned_buf = next_buf;
        has_owned = true;
        i += 1;
    }

    const lzma2_input: []const u8 = if (has_owned) owned_buf else plain;
    const opts = LzmaOptions {
        dict_size: filters[filters.len - 1].property,
        lc: lzma_options.lc,
        lp: lzma_options.lp,
        pb: lzma_options.pb,
        mode: lzma_options.mode,
        nice_len: lzma_options.nice_len,
        mf: lzma_options.mf,
        depth_limit: lzma_options.depth_limit,
        preset_dict: lzma_options.preset_dict,
    };

    const lz2_opts = Lzma2Options {
        lzma_options: opts,
        chunk_size: null,
    };
    const compressed = encodeLzma2Alloc(allocator, lzma2_input, lz2_opts) ?;

    if (has_owned) {
        unsafe { allocator.free(owned_buf); }
    }
    return compressed;
}

/// Decodes an LZMA2 payload (filter `n-1`) and then applies all pre-filters in
/// reverse order (`n-2 .. 0`), returning the owned uncompressed block data.
fn decodeBlockPayloadAlloc(
    allocator: std.mem.Allocator,
    compressed: []const u8,
    filters: []const FilterConfig,
): ![]u8 {
    validateFilterChain(filters) ?;

    const dict_size = filters[filters.len - 1].property;
    let current = decodeLzma2WithDictAlloc(allocator, compressed, dict_size, null) ?;
    errdefer { unsafe { allocator.free(current); } }

    if (filters.len <= 1) {
        return current;
    }

    // Apply pre-filters in reverse order: filters.len - 2 down to 0.
    let idx: usize = filters.len - 1;
    while (idx > 0) {
        idx -= 1;
        const fc = filters[idx];
        let next_buf: []u8 = undefined;

        if (fc.id == FilterId.Delta) {
            let delta = DeltaCoder.init(fc.property as usize) ?;
            next_buf = delta.decodeAlloc(allocator, current) ?;
        } else if (kind := fc.id.toBcjKind()) {
            next_buf = bcjDecodeAlloc(allocator, kind, fc.property as usize, current) ?;
        } else {
            return LzmaErrorSet.UnsupportedFilter;
        }

        unsafe { allocator.free(current); }
        current = next_buf;
    }

    return current;
}

/// Computes and verifies a block's integrity checksum (`None` / `Crc32` / `Crc64` / `Sha256`).
fn verifyBlockChecksum(check_type: CheckType, plain: []const u8, expected: []const u8): !void {
    const check_len = check_type.size();
    if (expected.len != check_len) {
        return LzmaErrorSet.ChecksumMismatch;
    }
    if (check_len == 0) return;

    let state = ChecksumState.init(check_type);
    state.update(plain);
    let computed: [32]u8 = [0; 32];
    const written = state.finalize(&computed);
    if (written != check_len) {
        return LzmaErrorSet.ChecksumMismatch;
    }

    let i: usize = 0;
    while (i < check_len) {
        if (computed[i] != expected[i]) {
            return LzmaErrorSet.ChecksumMismatch;
        }
        i += 1;
    }
}

/// Computes a block's integrity checksum and appends it to `out`.
fn appendBlockChecksum(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    check_type: CheckType,
    plain: []const u8,
): !usize {
    const check_len = check_type.size();
    if (check_len == 0) return 0;

    let state = ChecksumState.init(check_type);
    state.update(plain);
    let computed: [32]u8 = [0; 32];
    const written = state.finalize(&computed);
    out.appendSlice(allocator, computed[0..written]) catch return LzmaErrorSet.OutOfMemory;
    return written;
}

// ============================================================================
// XzOptions
// ============================================================================

/// Configuration options for XZ compression (`XzWriter` / `XzWriterMt`).
pub struct XzOptions {
    /// Underlying LZMA2 compression options.
    pub lzma_options: LzmaOptions,
    /// Integrity check algorithm (defaults to `CheckType.Crc64`).
    pub check_type: CheckType,
    /// Optional maximum uncompressed block size (`null` = single block).
    /// Clamped to at least `lzma_options.dict_size`.
    pub block_size: u64?,
    /// Up to 3 pre-filters applied before the mandatory trailing LZMA2 filter.
    pub pre_filters: [3]FilterConfig,
    pub pre_filter_count: usize,
    /// Worker count hint for multi-threaded encoding (clamped to `[1, 256]`).
    pub num_workers: u32,

    /// Returns default XZ options (preset 6, CRC64, single block, no pre-filters).
    pub static fn defaultOptions(): XzOptions {
        return XzOptions.withPreset(6);
    }

    /// Creates XZ options for a compression preset `0..=9`.
    pub static fn withPreset(preset: u32): XzOptions {
        return XzOptions {
            lzma_options: LzmaOptions.withPreset(preset),
            check_type: CheckType.Crc64,
            block_size: null,
            pre_filters: [
                FilterConfig.delta(1),
                FilterConfig.delta(1),
                FilterConfig.delta(1),
            ],
            pre_filter_count: 0,
            num_workers: 1,
        };
    }

    /// Sets the XZ integrity check type (`None`, `Crc32`, `Crc64`, or `Sha256`).
    pub fn setCheckType(*_, check_type: CheckType) {
        _.check_type = check_type;
    }

    /// Sets the maximum uncompressed size per block (`null` for single block).
    pub fn setBlockSize(*_, block_size: u64?) {
        if (bs := block_size) {
            if (bs == 0) {
                _.block_size = null;
            } else {
                _.block_size = bs;
            }
        } else {
            _.block_size = null;
        }
    }

    /// Sets the LZMA2 dictionary size (clamped to `[DICT_SIZE_MIN, DICT_SIZE_MAX]`).
    pub fn setDictSize(*_, dict_size: u32) {
        if (dict_size < DICT_SIZE_MIN) {
            _.lzma_options.dict_size = DICT_SIZE_MIN;
        } else if (dict_size > DICT_SIZE_MAX) {
            _.lzma_options.dict_size = DICT_SIZE_MAX;
        } else {
            _.lzma_options.dict_size = dict_size;
        }
    }

    /// Sets the worker count hint (clamped to `[1, 256]`).
    pub fn setNumWorkers(*_, workers: u32) {
        if (workers < 1) {
            _.num_workers = 1;
        } else if (workers > XZ_MAX_WORKERS) {
            _.num_workers = XZ_MAX_WORKERS;
        } else {
            _.num_workers = workers;
        }
    }

    /// Prepends a pre-filter to the filter chain (at most 3 pre-filters allowed).
    pub fn prependPreFilter(*_, config: FilterConfig): !void {
        if (_.pre_filter_count >= XZ_MAX_PRE_FILTERS) {
            return LzmaErrorSet.InvalidInput;
        }
        if (config.id == FilterId.Lzma2) {
            return LzmaErrorSet.UnsupportedFilter;
        }
        config.validate() ?;

        let i: usize = _.pre_filter_count;
        while (i > 0) {
            _.pre_filters[i] = _.pre_filters[i - 1];
            i -= 1;
        }
        _.pre_filters[0] = config;
        _.pre_filter_count += 1;
    }

    /// Appends a pre-filter before the trailing LZMA2 filter (at most 3 allowed).
    pub fn appendPreFilter(*_, config: FilterConfig): !void {
        if (_.pre_filter_count >= XZ_MAX_PRE_FILTERS) {
            return LzmaErrorSet.InvalidInput;
        }
        if (config.id == FilterId.Lzma2) {
            return LzmaErrorSet.UnsupportedFilter;
        }
        config.validate() ?;

        _.pre_filters[_.pre_filter_count] = config;
        _.pre_filter_count += 1;
    }

    /// Removes all configured pre-filters.
    pub fn clearPreFilters(*_) {
        _.pre_filter_count = 0;
    }

    /// Builds the full 1..=4 filter chain (pre-filters + trailing LZMA2) into `out_buf`
    /// and returns the number of active filters.
    pub fn buildFilterChain(out_buf: *[4]FilterConfig): !usize {
        if (_.pre_filter_count > XZ_MAX_PRE_FILTERS) {
            return LzmaErrorSet.InvalidInput;
        }
        let i: usize = 0;
        while (i < _.pre_filter_count) {
            _.pre_filters[i].validate() ?;
            out_buf[i] = _.pre_filters[i];
            i += 1;
        }
        let ds = _.lzma_options.dict_size;
        if (ds < DICT_SIZE_MIN) ds = DICT_SIZE_MIN;
        out_buf[_.pre_filter_count] = FilterConfig.lzma2(ds);
        return _.pre_filter_count + 1;
    }

    /// Returns a normalized copy with `block_size >= dict_size` (when set) and
    /// clamped dictionary size and worker count.
    pub fn normalized(): XzOptions {
        let ds = _.lzma_options.dict_size;
        if (ds < DICT_SIZE_MIN) {
            ds = DICT_SIZE_MIN;
        } else if (ds > DICT_SIZE_MAX) {
            ds = DICT_SIZE_MAX;
        }
        const lz = LzmaOptions {
            dict_size: ds,
            lc: _.lzma_options.lc,
            lp: _.lzma_options.lp,
            pb: _.lzma_options.pb,
            mode: _.lzma_options.mode,
            nice_len: _.lzma_options.nice_len,
            mf: _.lzma_options.mf,
            depth_limit: _.lzma_options.depth_limit,
            preset_dict: _.lzma_options.preset_dict,
        };
        let bs_out = _.block_size;
        if (bs := bs_out) {
            const min_bs: u64 = ds as u64;
            if (bs < min_bs) {
                bs_out = min_bs;
            }
        }
        let nw = _.num_workers;
        if (nw < 1) {
            nw = 1;
        } else if (nw > XZ_MAX_WORKERS) {
            nw = XZ_MAX_WORKERS;
        }
        return XzOptions {
            lzma_options: lz,
            check_type: _.check_type,
            block_size: bs_out,
            pre_filters: _.pre_filters,
            pre_filter_count: _.pre_filter_count,
            num_workers: nw,
        };
    }
}

// ============================================================================
// Multi-Stream XZ Scanner (ports uncompressed_size & scan_blocks)
// ============================================================================

/// Byte location and metadata of a single block within a scanned XZ archive.
pub struct XzBlockLocation {
    pub stream_index: usize,
    pub block_index: usize,
    pub start_offset: u64,
    pub unpadded_size: u64,
    pub padded_size: u64,
    pub uncompressed_size: u64,
    pub check_type: CheckType,

    pub fn endOffset(): u64 {
        return _.start_offset + _.padded_size;
    }
}

/// Metadata for a single XZ stream within a possibly concatenated multi-stream buffer.
pub struct XzStreamInfo {
    pub stream_index: usize,
    pub start_offset: u64,
    pub end_offset: u64,
    pub index_offset: u64,
    pub index_size: u64,
    pub check_type: CheckType,
    pub block_count: usize,
    pub uncompressed_size: u64,
}

/// Skips trailing 4-byte-aligned zero stream padding backwards from `end_pos` down to `start_pos`.
fn skipTrailingStreamPadding(data: []const u8, start_pos: usize, end_pos: usize): usize {
    let pos = end_pos;
    while (pos >= start_pos + 4) {
        if (data[pos - 1] == 0 and
            data[pos - 2] == 0 and
            data[pos - 3] == 0 and
            data[pos - 4] == 0)
        {
            pos -= 4;
        } else {
            break;
        }
    }
    return pos;
}

/// Multi-stream XZ archive scanner.
///
/// Walks backwards over Stream Padding, Stream Footer, Index, and Stream Header
/// for every concatenated stream in the input buffer, recording exact block
/// byte offsets, sizes, and check types in forward stream order.
pub struct XzStreamScanner {
    allocator: std.mem.Allocator,
    streams: std.ArrayList(XzStreamInfo),
    blocks: std.ArrayList(XzBlockLocation),
    total_uncompressed: u64,

    pub static fn init(allocator: std.mem.Allocator): XzStreamScanner {
        return XzStreamScanner {
            allocator: allocator,
            streams: std.ArrayList(XzStreamInfo).empty,
            blocks: std.ArrayList(XzBlockLocation).empty,
            total_uncompressed: 0,
        };
    }

    pub fn deinit(*_) {
        _.streams.deinit(_.allocator);
        _.blocks.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.streams.clearRetainingCapacity();
        _.blocks.clearRetainingCapacity();
        _.total_uncompressed = 0;
    }

    /// Scans all concatenated XZ streams in `data`.
    /// When `allow_multiple_streams` is `false`, returns an error if more than
    /// one stream is present.
    pub fn scan(*_, data: []const u8, allow_multiple_streams: bool): !void {
        _.reset();
        if (data.len < XZ_MIN_STREAM_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }

        // First collect streams in reverse order (from end of buffer to start).
        let rev_streams = ManagedVec<XzStreamInfo>.init(_.allocator);

        let stream_end: usize = data.len;

        while (true) {
            const after_pad = skipTrailingStreamPadding(data, 0, stream_end);
            // If trailing padding existed before the very first stream, that's invalid.
            if (after_pad < XZ_MIN_STREAM_SIZE) {
                return LzmaErrorSet.InvalidData;
            }
            stream_end = after_pad;

            const footer_start = stream_end - XZ_STREAM_FOOTER_SIZE;
            const footer = StreamFlags.parseFooter(data[footer_start..stream_end]) ?;
            const index_size_u64 = footer.indexSizeBytes();
            if (index_size_u64 > (footer_start as u64)) {
                return LzmaErrorSet.InvalidIndex;
            }
            const index_size: usize = index_size_u64 as usize;
            const index_start: usize = footer_start - index_size;

            let idx = XzIndex.init(_.allocator);
            defer idx.deinit();

            const parsed_index_len = idx.parseFromBytes(data[index_start..footer_start]) ?;
            if (parsed_index_len != index_size) {
                return LzmaErrorSet.InvalidIndex;
            }

            const blocks_total_u64 = idx.totalBlocksPaddedSize() ?;
            const stream_uncomp = idx.totalUncompressedSize() ?;

            if (blocks_total_u64 + (XZ_STREAM_HEADER_SIZE as u64) > (index_start as u64)) {
                return LzmaErrorSet.InvalidIndex;
            }
            const blocks_total: usize = blocks_total_u64 as usize;
            const stream_start: usize = index_start - blocks_total - XZ_STREAM_HEADER_SIZE;

            const header = StreamFlags.parseHeader(data[stream_start..stream_start + XZ_STREAM_HEADER_SIZE]) ?;
            if (!header.matches(footer)) {
                return LzmaErrorSet.InvalidFooter;
            }

            const sinfo = XzStreamInfo {
                stream_index: 0,
                start_offset: stream_start as u64,
                end_offset: stream_end as u64,
                index_offset: index_start as u64,
                index_size: index_size_u64,
                check_type: header.check_type,
                block_count: idx.recordCount(),
                uncompressed_size: stream_uncomp,
            };
            rev_streams.push(sinfo) catch return LzmaErrorSet.OutOfMemory;

            if (stream_start == 0) {
                break;
            }
            stream_end = stream_start;
        }

        if (!allow_multiple_streams and rev_streams.items.len > 1) {
            return LzmaErrorSet.InvalidData;
        }

        // Rebuild streams and block locations in forward order.
        let s_idx: usize = 0;
        let rev_i: usize = rev_streams.items.len;
        while (rev_i > 0) {
            rev_i -= 1;
            let s = rev_streams.items[rev_i];
            s.stream_index = s_idx;

            if (_.total_uncompressed > XZ_VLI_MAX - s.uncompressed_size) {
                return LzmaErrorSet.InvalidIndex;
            }
            _.total_uncompressed += s.uncompressed_size;
            _.streams.append(_.allocator, s) catch return LzmaErrorSet.OutOfMemory;

            // Re-parse this stream's index to emit block locations in forward order.
            const idx_start: usize = s.index_offset as usize;
            const idx_end: usize = idx_start + (s.index_size as usize);
            let idx = XzIndex.init(_.allocator);
            defer idx.deinit();
            * = idx.parseFromBytes(data[idx_start..idx_end]) ?;

            let cur_block_off: u64 = s.start_offset + (XZ_STREAM_HEADER_SIZE as u64);
            let bi: usize = 0;
            while (bi < idx.recordCount()) {
                const rec = idx.recordAt(bi) ?? return LzmaErrorSet.InvalidIndex;
                const padded = rec.paddedBlockSize();
                const loc = XzBlockLocation {
                    stream_index: s_idx,
                    block_index: bi,
                    start_offset: cur_block_off,
                    unpadded_size: rec.unpadded_size,
                    padded_size: padded,
                    uncompressed_size: rec.uncompressed_size,
                    check_type: s.check_type,
                };
                _.blocks.append(_.allocator, loc) catch return LzmaErrorSet.OutOfMemory;
                cur_block_off += padded;
                bi += 1;
            }

            s_idx += 1;
        }
    }

    pub fn streamCount(): usize {
        return _.streams.items.len;
    }

    pub fn blockCount(): usize {
        return _.blocks.items.len;
    }

    pub fn streamAt(idx: usize): XzStreamInfo? {
        if (idx >= _.streams.items.len) return null;
        return _.streams.items[idx];
    }

    pub fn blockAt(idx: usize): XzBlockLocation? {
        if (idx >= _.blocks.items.len) return null;
        return _.blocks.items[idx];
    }

    pub fn totalUncompressedSize(): u64 {
        return _.total_uncompressed;
    }
}

// ============================================================================
// Single-Block Decode & Encode Core
// ============================================================================

/// Decodes a single XZ block located at `loc` within `source`, verifying:
/// 1. BlockHeader syntax, filter chain, and CRC-32
/// 2. Optional compressed_size / uncompressed_size header fields vs Index
/// 3. Memory usage limit (`mem_limit_kb`)
/// 4. Filter chain decoding (LZMA2 + reverse Delta/BCJ pre-filters)
/// 5. Block zero padding (0..=3 bytes)
/// 6. Block integrity checksum (None / CRC32 / CRC64 / SHA256)
fn decodeLocatedXzBlockAlloc(
    allocator: std.mem.Allocator,
    source: []const u8,
    loc: XzBlockLocation,
    mem_limit_kb: u32,
): ![]u8 {
    const b_start: usize = loc.start_offset as usize;
    const b_end: usize = loc.endOffset() as usize;
    if (b_end > source.len or b_start >= b_end) {
        return LzmaErrorSet.UnexpectedEof;
    }

    const block_slice = source[b_start..b_end];
    const hdr_opt = BlockHeader.parse(block_slice) ?;
    const hdr = hdr_opt ?? return LzmaErrorSet.InvalidHeader;

    if (mem_limit_kb != XZ_MEM_LIMIT_UNLIMITED) {
        const need_kb = hdr.estimatedMemoryKb();
        if (need_kb > mem_limit_kb) {
            return LzmaErrorSet.OutOfMemory;
        }
    }

    const check_size: u64 = loc.check_type.size() as u64;
    const hdr_size_u64: u64 = hdr.header_size as u64;
    if (loc.unpadded_size < hdr_size_u64 + check_size) {
        return LzmaErrorSet.InvalidData;
    }

    const compressed_size_u64: u64 = loc.unpadded_size - hdr_size_u64 - check_size;
    const compressed_size: usize = compressed_size_u64 as usize;

    // Validate optional header sizes against index values.
    if (hdr_cs := hdr.compressed_size) {
        if (hdr_cs != compressed_size_u64) {
            return LzmaErrorSet.InvalidHeader;
        }
    }
    if (hdr_us := hdr.uncompressed_size) {
        if (hdr_us != loc.uncompressed_size) {
            return LzmaErrorSet.InvalidHeader;
        }
    }

    const payload_start = hdr.header_size;
    const payload_end = payload_start + compressed_size;
    const pad_len = pad4Remainder(compressed_size_u64);
    const check_start = payload_end + pad_len;
    const check_end = check_start + (check_size as usize);

    if (check_end != block_slice.len) {
        return LzmaErrorSet.InvalidData;
    }

    // Verify block padding bytes are all 0x00.
    let pi: usize = 0;
    while (pi < pad_len) {
        if (block_slice[payload_end + pi] != 0) {
            return LzmaErrorSet.InvalidData;
        }
        pi += 1;
    }

    // Decode filter chain (LZMA2 + pre-filters in reverse order).
    const plain = decodeBlockPayloadAlloc(
        allocator,
        block_slice[payload_start..payload_end],
        hdr.activeFilters(),
    ) ?;
    errdefer { unsafe { allocator.free(plain); } }

    if ((plain.len as u64) != loc.uncompressed_size) {
        return LzmaErrorSet.InvalidData;
    }

    // Verify block checksum.
    verifyBlockChecksum(loc.check_type, plain, block_slice[check_start..check_end]) ?;

    return plain;
}

/// Encodes a single XZ block (`BlockHeader | payload | zero_pad | checksum`)
/// into `out` and returns the corresponding `IndexRecord`.
fn encodeSingleXzBlockInto(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    plain: []const u8,
    filters: []const FilterConfig,
    lzma_options: LzmaOptions,
    check_type: CheckType,
): !IndexRecord {
    const hdr = BlockHeader.init(filters, null, null) ?;
    const hdr_bytes_written = hdr.encodeInto(allocator, out) ?;

    const payload = encodeBlockPayloadAlloc(allocator, plain, filters, lzma_options) ?;
    defer { unsafe { allocator.free(payload); } }

    out.appendSlice(allocator, payload) catch return LzmaErrorSet.OutOfMemory;

    const pad_len = pad4Remainder(payload.len as u64);
    appendZeroPad(allocator, out, pad_len) ?;

    const check_written = appendBlockChecksum(allocator, out, check_type, plain) ?;

    const unpadded_size: u64 = (hdr_bytes_written as u64) + (payload.len as u64) + (check_written as u64);
    return IndexRecord.init(unpadded_size, plain.len as u64);
}

// XzReader (Single-Threaded Multi-Block & Multi-Stream Decoder)

/// Single-threaded XZ decompressor matching `lzma_rust2::XzReader`.
pub struct XzReader {
    allocator: std.mem.Allocator,
    source: []const u8,
    scanner: XzStreamScanner,
    scanned: bool,
    allow_multiple_streams: bool,
    mem_limit_kb: u32,
    next_block_idx: usize,
    current_block_buf: std.ArrayList(u8),
    current_block_pos: usize,
    finished: bool,
    total_produced: u64,
    blocks_decoded: usize,

    pub static fn init(allocator: std.mem.Allocator, source: []const u8, allow_multiple_streams: bool): XzReader {
        return XzReader.initWithMemLimit(allocator, source, allow_multiple_streams, XZ_MEM_LIMIT_UNLIMITED);
    }

    pub static fn initWithMemLimit(allocator: std.mem.Allocator, source: []const u8, allow_multiple_streams: bool, mem_limit_kb: u32): XzReader {
        return XzReader {
            allocator: allocator, source: source, scanner: XzStreamScanner.init(allocator),
            scanned: false, allow_multiple_streams: allow_multiple_streams, mem_limit_kb: mem_limit_kb,
            next_block_idx: 0, current_block_buf: std.ArrayList(u8).empty, current_block_pos: 0,
            finished: false, total_produced: 0, blocks_decoded: 0,
        };
    }

    pub fn deinit(*_) {
        _.scanner.deinit();
        _.current_block_buf.deinit(_.allocator);
    }

    fn ensureScanned(*_): !void {
        if (_.scanned) return;
        _.scanner.scan(_.source, _.allow_multiple_streams) ?;
        _.scanned = true;
    }

    fn loadNextBlock(*_): !bool {
        _.ensureScanned() ?;
        if (_.next_block_idx >= _.scanner.blockCount()) {
            _.finished = true;
            return false;
        }
        const loc_opt = _.scanner.blockAt(_.next_block_idx);
        if (loc := loc_opt) {
            const plain = decodeLocatedXzBlockAlloc(_.allocator, _.source, loc, _.mem_limit_kb) ?;
            defer { unsafe { _.allocator.free(plain); } }
            _.current_block_buf.clearRetainingCapacity();
            _.current_block_buf.appendSlice(_.allocator, plain) catch return LzmaErrorSet.OutOfMemory;
            _.current_block_pos = 0;
            _.next_block_idx += 1;
            _.blocks_decoded += 1;
            return true;
        } else {
            _.finished = true;
            return false;
        }
    }

    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0 or _.finished) return 0;
        while (true) {
            if (_.current_block_pos < _.current_block_buf.items.len) {
                const avail = _.current_block_buf.items.len - _.current_block_pos;
                const count = if (avail < buf.len) avail else buf.len;
                @memcpy(buf[0..count], _.current_block_buf.items[_.current_block_pos.._.current_block_pos + count]);
                _.current_block_pos += count;
                _.total_produced += count as u64;
                return count;
            }
            const has_more = _.loadNextBlock() ?;
            if (!has_more) return 0;
        }
    }

    pub fn readAllAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let chunk: [8192]u8 = [0; 8192];
        while (true) {
            const n = _.read(chunk[0..]) ?;
            if (n == 0) break;
            out.appendSlice(chunk[0..n]) catch return LzmaErrorSet.OutOfMemory;
        }
        return out.toOwnedSlice() catch return LzmaErrorSet.OutOfMemory;
    }

    pub fn streamCount(): usize { return _.scanner.streamCount(); }
    pub fn blockCount(): usize { return _.scanner.blockCount(); }
    pub fn blocksDecoded(): usize { return _.blocks_decoded; }
    pub fn totalBytesProduced(): u64 { return _.total_produced; }
    pub fn isFinished(): bool { return _.finished; }
}

// XzReaderMt (Multi-Threaded / Partitioned XZ Decoder, ports src/xz/reader_mt.rs)

pub struct XzReaderMtStats {
    pub stream_count: usize,
    pub block_count: usize,
    pub blocks_completed: usize,
    pub worker_count: u32,
    pub total_uncompressed_bytes: u64,
}

/// Multi-threaded / partitioned XZ decompressor matching `lzma_rust2::XzReaderMt`.
pub struct XzReaderMt {
    allocator: std.mem.Allocator,
    source: []const u8,
    scanner: XzStreamScanner,
    num_workers: u32,
    mem_limit_kb: u32,
    next_block_idx: usize,
    current_chunk: std.ArrayList(u8),
    current_chunk_pos: usize,
    finished: bool,
    total_produced: u64,

    pub static fn init(allocator: std.mem.Allocator, source: []const u8, allow_multiple_streams: bool, num_workers: u32): !XzReaderMt {
        return XzReaderMt.initWithMemLimit(allocator, source, allow_multiple_streams, XZ_MEM_LIMIT_UNLIMITED, num_workers);
    }

    pub static fn initWithMemLimit(allocator: std.mem.Allocator, source: []const u8, allow_multiple_streams: bool, mem_limit_kb: u32, num_workers: u32): !XzReaderMt {
        let scanner = XzStreamScanner.init(allocator);
        errdefer scanner.deinit();
        scanner.scan(source, allow_multiple_streams) ?;
        let workers = num_workers;
        if (workers < 1) workers = 1;
        if (workers > XZ_MAX_WORKERS) workers = XZ_MAX_WORKERS;
        return XzReaderMt {
            allocator: allocator, source: source, scanner: scanner, num_workers: workers,
            mem_limit_kb: mem_limit_kb, next_block_idx: 0,
            current_chunk: std.ArrayList(u8).empty, current_chunk_pos: 0,
            finished: false, total_produced: 0,
        };
    }

    pub fn deinit(*_) {
        _.scanner.deinit();
        _.current_chunk.deinit(_.allocator);
    }

    pub fn blockCount(): usize { return _.scanner.blockCount(); }
    pub fn streamCount(): usize { return _.scanner.streamCount(); }
    pub fn workerCount(): u32 { return _.num_workers; }
    pub fn memLimitKb(): u32 { return _.mem_limit_kb; }

    fn loadNextBlockChunk(*_): !bool {
        if (_.next_block_idx >= _.scanner.blockCount()) {
            _.finished = true;
            return false;
        }
        const loc_opt = _.scanner.blockAt(_.next_block_idx);
        if (loc := loc_opt) {
            const plain = decodeLocatedXzBlockAlloc(_.allocator, _.source, loc, _.mem_limit_kb) ?;
            defer { unsafe { _.allocator.free(plain); } }
            _.current_chunk.clearRetainingCapacity();
            _.current_chunk.appendSlice(_.allocator, plain) catch return LzmaErrorSet.OutOfMemory;
            _.current_chunk_pos = 0;
            _.next_block_idx += 1;
            return true;
        } else {
            _.finished = true;
            return false;
        }
    }

    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0 or _.finished) return 0;
        while (true) {
            if (_.current_chunk_pos < _.current_chunk.items.len) {
                const avail = _.current_chunk.items.len - _.current_chunk_pos;
                const count = if (avail < buf.len) avail else buf.len;
                @memcpy(buf[0..count], _.current_chunk.items[_.current_chunk_pos.._.current_chunk_pos + count]);
                _.current_chunk_pos += count;
                _.total_produced += count as u64;
                return count;
            }
            const has_more = _.loadNextBlockChunk() ?;
            if (!has_more) return 0;
        }
    }

    pub fn readAllAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let chunk: [8192]u8 = [0; 8192];
        while (true) {
            const n = _.read(chunk[0..]) ?;
            if (n == 0) break;
            out.appendSlice(chunk[0..n]) catch return LzmaErrorSet.OutOfMemory;
        }
        return out.toOwnedSlice() catch return LzmaErrorSet.OutOfMemory;
    }

    pub fn stats(): XzReaderMtStats {
        return XzReaderMtStats {
            stream_count: _.scanner.streamCount(), block_count: _.scanner.blockCount(),
            blocks_completed: _.next_block_idx, worker_count: _.num_workers,
            total_uncompressed_bytes: _.total_produced,
        };
    }
}

// XzWriter (Single-Threaded Multi-Block XZ Encoder, ports src/xz/writer.rs)

/// Single-threaded XZ compressor matching `lzma_rust2::XzWriter`.
pub struct XzWriter {
    allocator: std.mem.Allocator,
    options: XzOptions,
    filters: [4]FilterConfig,
    filter_count: usize,
    output: std.ArrayList(u8),
    block_buf: std.ArrayList(u8),
    index: XzIndex,
    header_written: bool,
    finished: bool,
    total_uncompressed: u64,

    pub static fn init(allocator: std.mem.Allocator, options: XzOptions): !XzWriter {
        const norm = options.normalized();
        let filters: [4]FilterConfig = [
            FilterConfig.lzma2(DEFAULT_DICT_SIZE), FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE), FilterConfig.lzma2(DEFAULT_DICT_SIZE),
        ];
        const filter_count = norm.buildFilterChain(&filters) ?;
        return XzWriter {
            allocator: allocator, options: norm, filters: filters, filter_count: filter_count,
            output: std.ArrayList(u8).empty, block_buf: std.ArrayList(u8).empty,
            index: XzIndex.init(allocator), header_written: false, finished: false, total_uncompressed: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.allocator);
        _.block_buf.deinit(_.allocator);
        _.index.deinit();
    }

    fn ensureStreamHeader(*_): !void {
        if (_.header_written) return;
        const sf = StreamFlags.init(_.options.check_type);
        const hdr_bytes = sf.toHeaderBytes();
        _.output.appendSlice(_.allocator, hdr_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;
        _.header_written = true;
    }

    fn flushCurrentBlock(*_): !void {
        if (_.block_buf.items.len == 0) return;
        _.ensureStreamHeader() ?;
        const rec = encodeSingleXzBlockInto(_.allocator, &_.output, _.block_buf.items, _.filters[0.._.filter_count], _.options.lzma_options, _.options.check_type) ?;
        _.index.addRecord(rec.unpadded_size, rec.uncompressed_size) ?;
        _.block_buf.clearRetainingCapacity();
    }

    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) return LzmaErrorSet.InvalidData;
        _.ensureStreamHeader() ?;
        if (buf.len == 0) return 0;
        let remaining = buf;
        let total_written: usize = 0;
        while (remaining.len > 0) {
            if (bs := _.options.block_size) {
                const cap_left: u64 = if ((_.block_buf.items.len as u64) < bs) bs - (_.block_buf.items.len as u64) else 0;
                if (cap_left == 0) {
                    _.flushCurrentBlock() ?;
                    continue;
                }
                const to_take: usize = if ((remaining.len as u64) < cap_left) remaining.len else (cap_left as usize);
                _.block_buf.appendSlice(_.allocator, remaining[0..to_take]) catch return LzmaErrorSet.OutOfMemory;
                _.total_uncompressed += to_take as u64;
                total_written += to_take;
                remaining = remaining[to_take..];
                if ((_.block_buf.items.len as u64) >= bs) _.flushCurrentBlock() ?;
            } else {
                _.block_buf.appendSlice(_.allocator, remaining) catch return LzmaErrorSet.OutOfMemory;
                _.total_uncompressed += remaining.len as u64;
                total_written += remaining.len;
                remaining = remaining[remaining.len..];
            }
        }
        return total_written;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.write(buf[pos..]) ?;
            if (n == 0) return LzmaErrorSet.InvalidData;
            pos += n;
        }
    }

    pub fn flush(*_): !void {
        if (_.finished) return;
        if (_.block_buf.items.len > 0) _.flushCurrentBlock() ?;
    }

    pub fn finish(*_): !void {
        if (_.finished) return;
        _.ensureStreamHeader() ?;
        if (_.block_buf.items.len > 0) _.flushCurrentBlock() ?;
        const index_size = _.index.encodeInto(_.allocator, &_.output) ?;
        const sf = StreamFlags.init(_.options.check_type);
        const footer_bytes = sf.toFooterBytes(index_size) ?;
        _.output.appendSlice(_.allocator, footer_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;
        _.finished = true;
    }

    pub fn finishAlloc(*_): ![]u8 {
        _.finish() ?;
        return _.output.toOwnedSlice(_.allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    pub fn writtenBytes(): []const u8 { return _.output.items; }
    pub fn blockCount(): usize { return _.index.recordCount(); }
    pub fn totalUncompressed(): u64 { return _.total_uncompressed; }
    pub fn isFinished(): bool { return _.finished; }
}

// XzWriterMt (Multi-Threaded / Partitioned XZ Encoder, ports src/xz/writer_mt.rs)

/// Multi-threaded / partitioned XZ compressor matching `lzma_rust2::XzWriterMt`.
pub struct XzWriterMt {
    allocator: std.mem.Allocator,
    options: XzOptions,
    filters: [4]FilterConfig,
    filter_count: usize,
    block_size: usize,
    num_workers: u32,
    output: std.ArrayList(u8),
    current_work_unit: std.ArrayList(u8),
    index: XzIndex,
    header_written: bool,
    finished: bool,
    progress_bytes: u64,

    pub static fn init(allocator: std.mem.Allocator, options: XzOptions, num_workers: u32): !XzWriterMt {
        const raw_bs = options.block_size ?? return LzmaErrorSet.InvalidInput;
        let norm = options.normalized();
        const dict_u64: u64 = norm.lzma_options.dict_size as u64;
        const eff_bs_u64: u64 = if (raw_bs > dict_u64) raw_bs else dict_u64;
        if (eff_bs_u64 > (std.math.maxInt(usize) as u64)) return LzmaErrorSet.InvalidInput;
        let workers = num_workers;
        if (workers < 1) workers = 1;
        if (workers > XZ_MAX_WORKERS) workers = XZ_MAX_WORKERS;
        norm.num_workers = workers;
        let filters: [4]FilterConfig = [
            FilterConfig.lzma2(DEFAULT_DICT_SIZE), FilterConfig.lzma2(DEFAULT_DICT_SIZE),
            FilterConfig.lzma2(DEFAULT_DICT_SIZE), FilterConfig.lzma2(DEFAULT_DICT_SIZE),
        ];
        const filter_count = norm.buildFilterChain(&filters) ?;
        return XzWriterMt {
            allocator: allocator, options: norm, filters: filters, filter_count: filter_count,
            block_size: eff_bs_u64 as usize, num_workers: workers,
            output: std.ArrayList(u8).empty, current_work_unit: std.ArrayList(u8).empty,
            index: XzIndex.init(allocator), header_written: false, finished: false, progress_bytes: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.allocator);
        _.current_work_unit.deinit(_.allocator);
        _.index.deinit();
    }

    fn ensureStreamHeader(*_): !void {
        if (_.header_written) return;
        const sf = StreamFlags.init(_.options.check_type);
        const hdr_bytes = sf.toHeaderBytes();
        _.output.appendSlice(_.allocator, hdr_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;
        _.header_written = true;
    }

    fn dispatchWorkUnit(*_): !void {
        if (_.current_work_unit.items.len == 0) return;
        _.ensureStreamHeader() ?;
        const data = _.current_work_unit.items;
        const rec = encodeSingleXzBlockInto(_.allocator, &_.output, data, _.filters[0.._.filter_count], _.options.lzma_options, _.options.check_type) ?;
        _.index.addRecord(rec.unpadded_size, rec.uncompressed_size) ?;
        let pos: usize = 0;
        while (pos < data.len) {
            const rem = data.len - pos;
            const step = if (rem < XZ_MT_PROGRESS_CHUNK_SIZE) rem else XZ_MT_PROGRESS_CHUNK_SIZE;
            _.progress_bytes += step as u64;
            pos += step;
        }
        _.current_work_unit.clearRetainingCapacity();
    }

    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) return LzmaErrorSet.InvalidData;
        _.ensureStreamHeader() ?;
        if (buf.len == 0) return 0;
        let remaining = buf;
        let total_written: usize = 0;
        while (remaining.len > 0) {
            const cap_left = if (_.current_work_unit.items.len < _.block_size) _.block_size - _.current_work_unit.items.len else 0;
            const to_write = if (remaining.len < cap_left) remaining.len else cap_left;
            if (to_write > 0) {
                _.current_work_unit.appendSlice(_.allocator, remaining[0..to_write]) catch return LzmaErrorSet.OutOfMemory;
                remaining = remaining[to_write..];
                total_written += to_write;
            }
            if (_.current_work_unit.items.len >= _.block_size) _.dispatchWorkUnit() ?;
        }
        return total_written;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.write(buf[pos..]) ?;
            if (n == 0) return LzmaErrorSet.InvalidData;
            pos += n;
        }
    }

    pub fn flush(*_): !void {
        if (_.finished) return;
        if (_.current_work_unit.items.len > 0) _.dispatchWorkUnit() ?;
    }

    pub fn finish(*_): !void {
        if (_.finished) return;
        _.ensureStreamHeader() ?;
        if (_.current_work_unit.items.len > 0) _.dispatchWorkUnit() ?;
        const index_size = _.index.encodeInto(_.allocator, &_.output) ?;
        const sf = StreamFlags.init(_.options.check_type);
        const footer_bytes = sf.toFooterBytes(index_size) ?;
        _.output.appendSlice(_.allocator, footer_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;
        _.finished = true;
    }

    pub fn finishAlloc(*_): ![]u8 {
        _.finish() ?;
        return _.output.toOwnedSlice(_.allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    pub fn writtenBytes(): []const u8 { return _.output.items; }
    pub fn progressBytes(): u64 { return _.progress_bytes; }
    pub fn blockCount(): usize { return _.index.recordCount(); }
    pub fn workerCount(): u32 { return _.num_workers; }
    pub fn isFinished(): bool { return _.finished; }
}

// ============================================================================
// One-Shot Convenience API
// ============================================================================

/// Compresses `input` into a complete XZ 1.0.4 container stream and returns an owned slice.
pub fn encodeXzAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: XzOptions,
): ![]u8 {
    let writer = XzWriter.init(allocator, options) ?;
    defer writer.deinit();

    writer.writeAll(input) ?;
    return writer.finishAlloc();
}

/// Decompresses a single-stream or concatenated multi-stream XZ archive into an owned slice,
/// verifying all headers, indexes, footers, padding, and integrity checks.
pub fn decodeXzAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]u8 {
    let reader = XzReader.init(allocator, input, true);
    defer reader.deinit();

    return reader.readAllAlloc(allocator);
}

/// Decompresses strictly a single XZ stream (rejects concatenated multi-stream archives).
pub fn decodeXzSingleStreamAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]u8 {
    let reader = XzReader.init(allocator, input, false);
    defer reader.deinit();

    return reader.readAllAlloc(allocator);
}

/// Computes the total declared uncompressed size of an XZ archive (including
/// concatenated streams and stream padding) by reading only Headers, Indexes, and Footers.
pub fn xzUncompressedSize(
    allocator: std.mem.Allocator,
    input: []const u8,
): !u64 {
    let scanner = XzStreamScanner.init(allocator);
    defer scanner.deinit();

    scanner.scan(input, true) ?;
    return scanner.totalUncompressedSize();
}

/// Verifies the full cryptographic/checksum integrity of an XZ archive by
/// decompressing all blocks and validating all headers, indexes, footers, and checks.
pub fn verifyXzIntegrity(
    allocator: std.mem.Allocator,
    input: []const u8,
): !bool {
    const plain = decodeXzAlloc(allocator, input) catch return false;
    unsafe { allocator.free(plain); }
    return true;
}

// ============================================================================
// Exports
// ============================================================================

export {
    XZ_HEADER_MAGIC,
    XZ_FOOTER_MAGIC,
    XZ_STREAM_HEADER_SIZE,
    XZ_STREAM_FOOTER_SIZE,
    XZ_MIN_STREAM_SIZE,
    XZ_MAX_FILTERS,
    XZ_MAX_PRE_FILTERS,
    XZ_BLOCK_HEADER_MIN_SIZE,
    XZ_BLOCK_HEADER_MAX_SIZE,
    XZ_VLI_MAX,
    XZ_VLI_MAX_BYTES,
    XZ_MAX_WORKERS,
    XZ_MEM_LIMIT_UNLIMITED,
    XZ_MT_PROGRESS_CHUNK_SIZE,
    VliDecodeResult,
    vliSize,
    vliEncodedLen,
    encodeVli,
    decodeVli,
    decodeVliValue,
    pad4Remainder,
    alignUp4,
    hasXzHeaderMagic,
    hasXzFooterMagic,
    StreamFlags,
    FilterId,
    FilterConfig,
    validateFilterChain,
    estimateXzBlockMemoryKb,
    BlockHeader,
    IndexRecord,
    XzIndex,
    XzOptions,
    XzBlockLocation,
    XzStreamInfo,
    XzStreamScanner,
    XzReader,
    XzReaderMtStats,
    XzReaderMt,
    XzWriter,
    XzWriterMt,
    encodeXzAlloc,
    decodeXzAlloc,
    decodeXzSingleStreamAlloc,
    xzUncompressedSize,
    verifyXzIntegrity,
};
