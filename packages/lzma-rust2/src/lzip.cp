// lzma-rust2/src/lzip.cp
// LZIP container format codec (single-member, multi-member, sans-I/O stream,
// single-threaded and multi-threaded readers/writers, and stream scanner)
// matching crates.io/lzma-rust2@0.26.0:
//   - src/lzip.rs
//   - src/lzip/reader.rs
//   - src/lzip/reader_mt.rs
//   - src/lzip/stream.rs
//   - src/lzip/writer.rs
//   - src/lzip/writer_mt.rs

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readU32LE, readU64LE, writeU32LE, writeU64LE } from "cap:bin";
import { LzmaErrorKind, LzmaErrorSet, LzmaError } from "./error.cp";
import {
    LzmaProps,
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    DEFAULT_DICT_SIZE,
} from "./state.cp";
import { Crc32Hasher, crc32 } from "./crc.cp";
import { decodeLzmaRawAlloc } from "./lzma_decoder.cp";
import { LzmaOptions, encodeLzmaRawAlloc } from "./lzma_encoder.cp";

// ============================================================================
// Constants
// ============================================================================

/// 4-byte LZIP magic header (`"LZIP"`).
pub const LZIP_MAGIC: [4]u8 = [76, 90, 73, 80];

/// Supported LZIP format version (version 1).
pub const LZIP_VERSION: u8 = 1;

/// Fixed size of an LZIP member header in bytes (magic[4] + version[1] + ds[1]).
pub const LZIP_HEADER_SIZE: usize = 6;

/// Fixed size of an LZIP member trailer in bytes (crc32[4] + data_size[8] + member_size[8]).
pub const LZIP_TRAILER_SIZE: usize = 20;

/// Minimum possible LZIP member size (header + trailer, with 0-byte payload).
pub const LZIP_MIN_MEMBER_SIZE: usize = LZIP_HEADER_SIZE + LZIP_TRAILER_SIZE;

/// Minimum dictionary size allowed by LZIP specification (4 KiB = 2^12).
pub const LZIP_MIN_DICT_SIZE: u32 = 4 * 1024;

/// Maximum dictionary size allowed by LZIP specification (512 MiB = 2^29).
pub const LZIP_MAX_DICT_SIZE: u32 = 512 * 1024 * 1024;

/// Fixed LZMA-302eos property parameters mandated by the LZIP specification.
pub const LZIP_LC: u32 = 3;
pub const LZIP_LP: u32 = 0;
pub const LZIP_PB: u32 = 2;

/// Maximum worker count cap matching upstream `WorkPoolConfig`.
pub const LZIP_MAX_WORKERS: u32 = 256;

/// Default chunk size for incremental progress updates in MT writer (64 KiB).
pub const LZIP_MT_PROGRESS_CHUNK_SIZE: usize = 64 * 1024;

/// Sentinel value indicating no memory limit in KiB.
pub const LZIP_MEM_LIMIT_UNLIMITED: u32 = 0xFFFFFFFF;

// ============================================================================
// Dictionary Size Codec & Memory Estimation
// ============================================================================

/// Returns the fixed LZMA properties `(lc=3, lp=0, pb=2)` mandated by LZIP.
pub fn lzipLzmaProps(): LzmaProps {
    return LzmaProps {
        lc: LZIP_LC,
        lp: LZIP_LP,
        pb: LZIP_PB,
    };
}

/// Decodes an LZIP 1-byte dictionary size code into bytes.
///
/// The dictionary size is calculated by taking a power of 2 (the base size)
/// and subtracting from it a fraction between 0/16 and 7/16 of the base size:
/// - Bits 4..0: base-2 logarithm of the base size (`12..=29`).
/// - Bits 7..5: numerator of the fraction (`0..=7`) to subtract.
///
/// Example: `0xD3` => `2^19 - 6 * 2^15 = 512 KiB - 192 KiB = 320 KiB`.
pub fn decodeLzipDictSize(encoded: u8): !u32 {
    const base_log2: u32 = (encoded & 0x1F) as u32;
    const fraction_num: u32 = (encoded >> 5) as u32;

    if (base_log2 < 12 or base_log2 > 29) {
        return LzmaErrorSet.InvalidHeader;
    }
    if (fraction_num > 7) {
        return LzmaErrorSet.InvalidHeader;
    }

    const shift: u5 = @intCast(base_log2);
    const base_size: u32 = (1 as u32) << shift;
    const fraction_size: u32 = (base_size >> 4) * fraction_num;
    const dict_size: u32 = base_size - fraction_size;

    if (dict_size < LZIP_MIN_DICT_SIZE or dict_size > LZIP_MAX_DICT_SIZE) {
        return LzmaErrorSet.InvalidHeader;
    }

    return dict_size;
}

/// Encodes a dictionary size in bytes into the LZIP 1-byte header code.
///
/// Rounds up to the smallest representable LZIP dictionary size >= `dict_size`
/// within `[LZIP_MIN_DICT_SIZE, LZIP_MAX_DICT_SIZE]`.
pub fn encodeLzipDictSize(dict_size: u32): !u8 {
    if (dict_size < LZIP_MIN_DICT_SIZE) {
        return LzmaErrorSet.DictSizeTooSmall;
    }
    if (dict_size > LZIP_MAX_DICT_SIZE) {
        return LzmaErrorSet.DictSizeTooLarge;
    }

    // Find the smallest power of 2 that is >= dict_size.
    const lz: u32 = @clz(dict_size);
    let base_log2: u32 = 31 - lz;
    const initial_shift: u5 = @intCast(base_log2);
    if (((1 as u32) << initial_shift) < dict_size) {
        base_log2 += 1;
    }

    if (base_log2 < 12) {
        base_log2 = 12;
    }
    if (base_log2 > 29) {
        return LzmaErrorSet.DictSizeTooLarge;
    }

    const shift: u5 = @intCast(base_log2);
    const base_size: u32 = (1 as u32) << shift;

    let fraction_num: u32 = 0;
    if (base_size > dict_size) {
        const diff: u32 = base_size - dict_size;
        const fraction_unit: u32 = base_size >> 4;
        if (fraction_unit > 0) {
            // Ceiling division: (diff + fraction_unit - 1) / fraction_unit
            fraction_num = (diff + fraction_unit - 1) / fraction_unit;
            if (fraction_num > 7) {
                base_log2 += 1;
                if (base_log2 > 29) {
                    return LzmaErrorSet.DictSizeTooLarge;
                }
                fraction_num = 0;
            }
        }
    }

    const result: u8 = ((fraction_num << 5) | (base_log2 & 0x1F)) as u8;
    return result;
}

/// Returns true if `encoded` is a valid LZIP dictionary size byte.
pub fn isValidLzipDictByte(encoded: u8): bool {
    const res = decodeLzipDictSize(encoded) catch return false;
    * = res;
    return true;
}

/// Estimates the memory usage in KiB required to decode an LZIP member
/// with the given dictionary size (LZMA-302eos decoder state + dictionary).
pub fn estimateLzipDecoderMemoryKb(dict_size: u32): u32 {
    // Base LZMA decoder probability tables + literal coders for lc=3, lp=0 (~16 KiB)
    // plus dictionary buffer rounded up to KiB.
    const base_state_kb: u64 = 16;
    const dict_kb: u64 = ((dict_size as u64) + 1023) / 1024;
    const total_kb: u64 = base_state_kb + dict_kb;
    if (total_kb > 0xFFFFFFFF) {
        return 0xFFFFFFFF;
    }
    return total_kb as u32;
}

/// Clamps a dictionary size to the legal LZIP range `[4 KiB, 512 MiB]`.
pub fn clampLzipDictSize(dict_size: u32): u32 {
    if (dict_size < LZIP_MIN_DICT_SIZE) return LZIP_MIN_DICT_SIZE;
    if (dict_size > LZIP_MAX_DICT_SIZE) return LZIP_MAX_DICT_SIZE;
    return dict_size;
}

/// Checks whether a byte slice starts with the 4-byte `"LZIP"` magic signature.
pub fn hasLzipMagic(data: []const u8): bool {
    if (data.len < 4) return false;
    return data[0] == LZIP_MAGIC[0] and
        data[1] == LZIP_MAGIC[1] and
        data[2] == LZIP_MAGIC[2] and
        data[3] == LZIP_MAGIC[3];
}

// ============================================================================
// LzipHeader (6-byte member header)
// ============================================================================

/// Parsed or constructed 6-byte LZIP member header.
pub struct LzipHeader {
    pub version: u8,
    pub dict_size_byte: u8,
    pub dict_size: u32,

    /// Constructs a valid LZIP v1 header for the requested dictionary size.
    pub static fn init(dict_size: u32): !LzipHeader {
        const clamped = clampLzipDictSize(dict_size);
        const ds_byte = encodeLzipDictSize(clamped) ?;
        const actual_dict = decodeLzipDictSize(ds_byte) ?;
        return LzipHeader {
            version: LZIP_VERSION,
            dict_size_byte: ds_byte,
            dict_size: actual_dict,
        };
    }

    /// Parses a 6-byte LZIP member header from `bytes`.
    pub static fn parse(bytes: []const u8): !LzipHeader {
        if (bytes.len < LZIP_HEADER_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (!hasLzipMagic(bytes)) {
            return LzmaErrorSet.InvalidHeader;
        }
        const ver = bytes[4];
        if (ver != LZIP_VERSION) {
            return LzmaErrorSet.InvalidHeader;
        }
        const ds_byte = bytes[5];
        const dict_size = decodeLzipDictSize(ds_byte) ?;
        return LzipHeader {
            version: ver,
            dict_size_byte: ds_byte,
            dict_size: dict_size,
        };
    }

    /// Encodes the 6-byte header into `out`.
    pub fn encode(out: *[6]u8) {
        out[0] = LZIP_MAGIC[0];
        out[1] = LZIP_MAGIC[1];
        out[2] = LZIP_MAGIC[2];
        out[3] = LZIP_MAGIC[3];
        out[4] = _.version;
        out[5] = _.dict_size_byte;
    }

    /// Returns the 6-byte encoded representation of this header.
    pub fn toBytes(): [6]u8 {
        let buf: [6]u8 = [0; 6];
        _.encode(&buf);
        return buf;
    }

    /// Validates that this header has version 1 and a legal dictionary size.
    pub fn isValid(): bool {
        if (_.version != LZIP_VERSION) return false;
        if (_.dict_size < LZIP_MIN_DICT_SIZE or _.dict_size > LZIP_MAX_DICT_SIZE) return false;
        const decoded = decodeLzipDictSize(_.dict_size_byte) catch return false;
        return decoded == _.dict_size;
    }

    /// Returns the estimated decoder memory in KiB for this header's dictionary.
    pub fn estimatedMemoryKb(): u32 {
        return estimateLzipDecoderMemoryKb(_.dict_size);
    }
}

// ============================================================================
// LzipTrailer (20-byte member trailer)
// ============================================================================

/// Parsed or constructed 20-byte LZIP member trailer:
/// - bytes `0..4`:   CRC-32 (IEEE 802.3, little-endian) of uncompressed data
/// - bytes `4..12`:  Data size (u64 LE) — uncompressed member length
/// - bytes `12..20`: Member size (u64 LE) — total compressed member length
///                   including the 6-byte header and 20-byte trailer
pub struct LzipTrailer {
    pub crc32: u32,
    pub data_size: u64,
    pub member_size: u64,

    /// Constructs a new LZIP trailer.
    pub static fn init(crc_val: u32, data_size: u64, member_size: u64): LzipTrailer {
        return LzipTrailer {
            crc32: crc_val,
            data_size: data_size,
            member_size: member_size,
        };
    }

    /// Parses a 20-byte LZIP member trailer from `bytes`.
    pub static fn parse(bytes: []const u8): !LzipTrailer {
        if (bytes.len < LZIP_TRAILER_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const crc_val = readU32LE(bytes, 0) ?? return LzmaErrorSet.InvalidFooter;
        const data_size = readU64LE(bytes, 4) ?? return LzmaErrorSet.InvalidFooter;
        const member_size = readU64LE(bytes, 12) ?? return LzmaErrorSet.InvalidFooter;
        return LzipTrailer {
            crc32: crc_val,
            data_size: data_size,
            member_size: member_size,
        };
    }

    /// Encodes the 20-byte trailer into `out`.
    pub fn encode(out: *[20]u8) {
        * = writeU32LE(out[0..], 0, _.crc32);
        * = writeU64LE(out[0..], 4, _.data_size);
        * = writeU64LE(out[0..], 12, _.member_size);
    }

    /// Returns the 20-byte encoded representation of this trailer.
    pub fn toBytes(): [20]u8 {
        let buf: [20]u8 = [0; 20];
        _.encode(&buf);
        return buf;
    }

    /// Verifies that the decoded member matches this trailer's CRC32, data size,
    /// and total member size.
    pub fn validate(computed_crc: u32, actual_data_size: u64, actual_member_size: u64): !void {
        if (computed_crc != _.crc32) {
            return LzmaErrorSet.ChecksumMismatch;
        }
        if (actual_data_size != _.data_size) {
            return LzmaErrorSet.InvalidData;
        }
        if (actual_member_size != _.member_size) {
            return LzmaErrorSet.InvalidData;
        }
    }

    /// Returns the LZMA payload size implied by this trailer, or an error if
    /// `member_size` is smaller than `LZIP_MIN_MEMBER_SIZE`.
    pub fn payloadSize(): !u64 {
        if (_.member_size < (LZIP_MIN_MEMBER_SIZE as u64)) {
            return LzmaErrorSet.InvalidFooter;
        }
        return _.member_size - (LZIP_MIN_MEMBER_SIZE as u64);
    }
}

// ============================================================================
// LzipMemberInfo & LzipStreamScanner
// ============================================================================

/// Metadata describing a single LZIP member located within a multi-member stream.
pub struct LzipMemberInfo {
    pub index: usize,
    pub start_offset: u64,
    pub member_size: u64,
    pub payload_offset: u64,
    pub payload_size: u64,
    pub dict_size: u32,
    pub crc32: u32,
    pub data_size: u64,

    /// Returns the exclusive byte offset immediately following this member.
    pub fn endOffset(): u64 {
        return _.start_offset + _.member_size;
    }

    /// Returns the byte offset of the 20-byte trailer for this member.
    pub fn trailerOffset(): u64 {
        return _.start_offset + _.member_size - (LZIP_TRAILER_SIZE as u64);
    }

    /// Returns the compression ratio (`member_size / data_size`), or `1.0` for empty data.
    pub fn compressionRatio(): f64 {
        if (_.data_size == 0) return 1.0;
        return (@as(f64, @floatFromInt(_.member_size))) / (@as(f64, @floatFromInt(_.data_size)));
    }

    /// Returns the estimated decoder memory usage in KiB for this member.
    pub fn estimatedMemoryKb(): u32 {
        return estimateLzipDecoderMemoryKb(_.dict_size);
    }
}

/// Summary statistics produced by scanning an LZIP stream.
pub struct LzipStreamSummary {
    pub member_count: usize,
    pub total_compressed_size: u64,
    pub total_uncompressed_size: u64,
    pub max_dict_size: u32,
    pub trailing_bytes: usize,
}

/// Multi-member LZIP stream scanner (ports upstream `scan_members` in `src/lzip.rs`).
///
/// Scans from the back of the buffer by reading each 20-byte trailer's `member_size`
/// field and verifying the corresponding 6-byte `LZIP` header, collecting all
/// members in forward order.
pub struct LzipStreamScanner {
    allocator: std.mem.Allocator,
    members: std.ArrayList(LzipMemberInfo),
    total_compressed: u64,
    total_uncompressed: u64,
    max_dict_size: u32,
    trailing_offset: usize,
    total_input_len: usize,

    pub static fn init(allocator: std.mem.Allocator): LzipStreamScanner {
        return LzipStreamScanner {
            allocator: allocator,
            members: std.ArrayList(LzipMemberInfo).empty,
            total_compressed: 0,
            total_uncompressed: 0,
            max_dict_size: 0,
            trailing_offset: 0,
            total_input_len: 0,
        };
    }

    pub fn deinit(*_) {
        _.members.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.members.clearRetainingCapacity();
        _.total_compressed = 0;
        _.total_uncompressed = 0;
        _.max_dict_size = 0;
        _.trailing_offset = 0;
        _.total_input_len = 0;
    }

    /// Scans a complete LZIP buffer from back to front (strict: no trailing garbage).
    /// Populates `members` in forward order and validates every header and trailer.
    pub fn scan(*_, data: []const u8): !void {
        _.reset();
        _.total_input_len = data.len;

        if (data.len < LZIP_MIN_MEMBER_SIZE) {
            return LzmaErrorSet.InvalidData;
        }

        let current_pos: u64 = data.len as u64;

        while (current_pos > 0) {
            if (current_pos < (LZIP_TRAILER_SIZE as u64)) {
                return LzmaErrorSet.InvalidData;
            }

            const trailer_start: usize = (current_pos - (LZIP_TRAILER_SIZE as u64)) as usize;
            const trailer = LzipTrailer.parse(data[trailer_start..trailer_start + LZIP_TRAILER_SIZE]) ?;

            if (trailer.member_size < (LZIP_MIN_MEMBER_SIZE as u64) or trailer.member_size > current_pos) {
                return LzmaErrorSet.InvalidFooter;
            }

            const member_start_u64: u64 = current_pos - trailer.member_size;
            const member_start: usize = member_start_u64 as usize;

            const header = LzipHeader.parse(data[member_start..member_start + LZIP_HEADER_SIZE]) ?;
            const payload_offset: u64 = member_start_u64 + (LZIP_HEADER_SIZE as u64);
            const payload_size: u64 = trailer.member_size - (LZIP_MIN_MEMBER_SIZE as u64);

            const info = LzipMemberInfo {
                index: 0,
                start_offset: member_start_u64,
                member_size: trailer.member_size,
                payload_offset: payload_offset,
                payload_size: payload_size,
                dict_size: header.dict_size,
                crc32: trailer.crc32,
                data_size: trailer.data_size,
            };

            _.members.append(_.allocator, info) catch return LzmaErrorSet.OutOfMemory;
            current_pos = member_start_u64;
        }

        if (_.members.items.len == 0) {
            return LzmaErrorSet.InvalidData;
        }

        // Reverse in place so members are in forward stream order.
        let left: usize = 0;
        let right: usize = _.members.items.len - 1;
        while (left < right) {
            const tmp = _.members.items[left];
            _.members.items[left] = _.members.items[right];
            _.members.items[right] = tmp;
            left += 1;
            right -= 1;
        }

        // Assign sequential indices and compute aggregates.
        let idx: usize = 0;
        while (idx < _.members.items.len) {
            _.members.items[idx].index = idx;
            const m = _.members.items[idx];
            _.total_compressed += m.member_size;
            _.total_uncompressed += m.data_size;
            if (m.dict_size > _.max_dict_size) {
                _.max_dict_size = m.dict_size;
            }
            idx += 1;
        }
        _.trailing_offset = data.len;
    }

    /// Scans an LZIP buffer that may have non-LZIP trailing data after the last member.
    /// First tries exact back-to-front scanning; if that fails, locates the end of
    /// the valid LZIP member chain by searching for valid trailing member boundaries.
    pub fn scanAllowTrailing(*_, data: []const u8): !void {
        // Fast path: try exact scan first.
        let fast_ok = true;
        _.scan(data) catch {
            fast_ok = false;
        };
        if (fast_ok) return;

        _.reset();
        _.total_input_len = data.len;

        if (data.len < LZIP_MIN_MEMBER_SIZE) {
            return LzmaErrorSet.InvalidData;
        }
        if (!hasLzipMagic(data)) {
            return LzmaErrorSet.InvalidHeader;
        }

        // Find the largest prefix `[0..end_pos]` that cleanly parses as 1+ LZIP members.
        // We walk backwards from `data.len` looking for a trailer whose `member_size`
        // lands on offset 0 or another valid `LZIP` header.
        let candidate_end: usize = data.len;
        while (candidate_end >= LZIP_MIN_MEMBER_SIZE) {
            const tr_start = candidate_end - LZIP_TRAILER_SIZE;
            const tr = LzipTrailer.parse(data[tr_start..candidate_end]) catch {
                candidate_end -= 1;
                continue;
            };
            if (tr.member_size >= (LZIP_MIN_MEMBER_SIZE as u64) and tr.member_size <= (candidate_end as u64)) {
                const start_pos: usize = candidate_end - (tr.member_size as usize);
                if (hasLzipMagic(data[start_pos..])) {
                    let prefix_ok = true;
                    _.scan(data[0..candidate_end]) catch {
                        prefix_ok = false;
                    };
                    if (prefix_ok) {
                        _.trailing_offset = candidate_end;
                        _.total_input_len = data.len;
                        return;
                    }
                }
            }
            candidate_end -= 1;
        }

        return LzmaErrorSet.InvalidData;
    }

    /// Returns the number of LZIP members found.
    pub fn memberCount(): usize {
        return _.members.items.len;
    }

    /// Returns the member metadata at `index`, or `null` if out of bounds.
    pub fn memberAt(index: usize): LzipMemberInfo? {
        if (index >= _.members.items.len) return null;
        return _.members.items[index];
    }

    /// Returns the slice of all discovered members in forward order.
    pub fn membersSlice(): []const LzipMemberInfo {
        return _.members.items;
    }

    /// Returns the sum of `data_size` across all members.
    pub fn totalUncompressedSize(): u64 {
        return _.total_uncompressed;
    }

    /// Returns the sum of `member_size` across all members.
    pub fn totalCompressedSize(): u64 {
        return _.total_compressed;
    }

    /// Returns the largest dictionary size across all members.
    pub fn maxDictSize(): u32 {
        return _.max_dict_size;
    }

    /// Returns the number of trailing bytes after the last member.
    pub fn trailingBytes(): usize {
        if (_.total_input_len <= _.trailing_offset) return 0;
        return _.total_input_len - _.trailing_offset;
    }

    /// Returns true if trailing bytes exist after the last valid member.
    pub fn hasTrailingData(): bool {
        return _.trailingBytes() > 0;
    }

    /// Returns a compact summary of the scanned stream.
    pub fn summary(): LzipStreamSummary {
        return LzipStreamSummary {
            member_count: _.members.items.len,
            total_compressed_size: _.total_compressed,
            total_uncompressed_size: _.total_uncompressed,
            max_dict_size: _.max_dict_size,
            trailing_bytes: _.trailingBytes(),
        };
    }
}

// ============================================================================
// LzipOptions
// ============================================================================

/// Configuration options for LZIP compression (`LzipWriter` / `LzipWriterMt`).
pub struct LzipOptions {
    /// Underlying LZMA encoder options (lc/lp/pb will be forced to 3/0/2 by LZIP).
    pub lzma_options: LzmaOptions,
    /// Optional maximum uncompressed size per member.
    /// `null` means emit all input in a single LZIP member.
    /// When set, clamped to at least `lzma_options.dict_size`.
    pub member_size: u64?,
    /// Worker count hint for multi-threaded encoding (capped at 256).
    pub num_workers: u32,

    /// Returns default LZIP options (preset 6, single member).
    pub static fn defaultOptions(): LzipOptions {
        return LzipOptions.withPreset(6);
    }

    /// Creates LZIP options for a compression preset `0..=9`.
    pub static fn withPreset(preset: u32): LzipOptions {
        let lzma_opts = LzmaOptions.withPreset(preset);
        lzma_opts.lc = LZIP_LC;
        lzma_opts.lp = LZIP_LP;
        lzma_opts.pb = LZIP_PB;
        lzma_opts.dict_size = clampLzipDictSize(lzma_opts.dict_size);
        return LzipOptions {
            lzma_options: lzma_opts,
            member_size: null,
            num_workers: 1,
        };
    }

    /// Sets the maximum uncompressed size per member (`null` for single member).
    pub fn setMemberSize(*_, size: u64?) {
        if (s := size) {
            if (s == 0) {
                _.member_size = null;
            } else {
                _.member_size = s;
            }
        } else {
            _.member_size = null;
        }
    }

    /// Sets the dictionary size, clamped to `[4 KiB, 512 MiB]`.
    pub fn setDictSize(*_, dict_size: u32) {
        _.lzma_options.dict_size = clampLzipDictSize(dict_size);
    }

    /// Sets the worker thread count hint (clamped to `[1, 256]`).
    pub fn setNumWorkers(*_, workers: u32) {
        if (workers < 1) {
            _.num_workers = 1;
        } else if (workers > LZIP_MAX_WORKERS) {
            _.num_workers = LZIP_MAX_WORKERS;
        } else {
            _.num_workers = workers;
        }
    }

    /// Returns a normalized copy with LZMA-302eos defaults (`lc=3, lp=0, pb=2`),
    /// clamped dictionary size, and `member_size >= dict_size` (if set).
    pub fn normalized(): LzipOptions {
        let lz = LzmaOptions {
            dict_size: clampLzipDictSize(_.lzma_options.dict_size),
            lc: LZIP_LC,
            lp: LZIP_LP,
            pb: LZIP_PB,
            mode: _.lzma_options.mode,
            nice_len: _.lzma_options.nice_len,
            mf: _.lzma_options.mf,
            depth_limit: _.lzma_options.depth_limit,
            preset_dict: _.lzma_options.preset_dict,
        };
        let ms_out = _.member_size;
        if (ms := ms_out) {
            const min_ms: u64 = lz.dict_size as u64;
            if (ms < min_ms) {
                ms_out = min_ms;
            }
        }
        let nw = _.num_workers;
        if (nw < 1) {
            nw = 1;
        } else if (nw > LZIP_MAX_WORKERS) {
            nw = LZIP_MAX_WORKERS;
        }
        return LzipOptions {
            lzma_options: lz,
            member_size: ms_out,
            num_workers: nw,
        };
    }
}

// ============================================================================
// Internal Member Decode / Encode Helpers
// ============================================================================

/// Decodes a single LZIP member slice `[header(6) | lzma_payload | trailer(20)]`
/// and verifies CRC32, uncompressed data size, and total member size.
fn decodeSingleLzipMemberAlloc(
    allocator: std.mem.Allocator,
    member_bytes: []const u8,
    mem_limit_kb: u32,
): ![]u8 {
    if (member_bytes.len < LZIP_MIN_MEMBER_SIZE) {
        return LzmaErrorSet.UnexpectedEof;
    }

    const header = LzipHeader.parse(member_bytes[0..LZIP_HEADER_SIZE]) ?;

    if (mem_limit_kb != LZIP_MEM_LIMIT_UNLIMITED) {
        const need_kb = header.estimatedMemoryKb();
        if (need_kb > mem_limit_kb) {
            return LzmaErrorSet.OutOfMemory;
        }
    }

    const trailer_start = member_bytes.len - LZIP_TRAILER_SIZE;
    const trailer = LzipTrailer.parse(member_bytes[trailer_start..member_bytes.len]) ?;

    if (trailer.member_size != (member_bytes.len as u64)) {
        return LzmaErrorSet.InvalidFooter;
    }

    const payload = member_bytes[LZIP_HEADER_SIZE..trailer_start];
    const props = lzipLzmaProps();

    // Decode raw LZMA-302eos payload.
    const decoded = decodeLzmaRawAlloc(
        allocator,
        payload,
        trailer.data_size,
        props.lc,
        props.lp,
        props.pb,
        header.dict_size,
        null,
    ) ?;
    errdefer { unsafe { allocator.free(decoded); } }

    const computed_crc = crc32(decoded);
    trailer.validate(computed_crc, decoded.len as u64, member_bytes.len as u64) ?;

    return decoded;
}

/// Encodes a single LZIP member into `out`, returning the total member byte length.
fn encodeSingleLzipMemberInto(
    allocator: std.mem.Allocator,
    out: *std.ArrayList(u8),
    plain: []const u8,
    options: LzipOptions,
): !u64 {
    const norm = options.normalized();
    const header = LzipHeader.init(norm.lzma_options.dict_size) ?;
    const header_bytes = header.toBytes();

    let lzma_opts = norm.lzma_options;
    lzma_opts.dict_size = header.dict_size;
    lzma_opts.lc = LZIP_LC;
    lzma_opts.lp = LZIP_LP;
    lzma_opts.pb = LZIP_PB;

    const payload = encodeLzmaRawAlloc(allocator, plain, lzma_opts, true) ?;
    defer { unsafe { allocator.free(payload); } }

    const computed_crc = crc32(plain);
    const data_size: u64 = plain.len as u64;
    const member_size: u64 = (LZIP_HEADER_SIZE as u64) + (payload.len as u64) + (LZIP_TRAILER_SIZE as u64);

    const trailer = LzipTrailer.init(computed_crc, data_size, member_size);
    const trailer_bytes = trailer.toBytes();

    out.appendSlice(allocator, header_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;
    out.appendSlice(allocator, payload) catch return LzmaErrorSet.OutOfMemory;
    out.appendSlice(allocator, trailer_bytes[0..]) catch return LzmaErrorSet.OutOfMemory;

    return member_size;
}

// ============================================================================
// Sans-I/O LZIP Stream Decoder (ports src/lzip/stream.rs)
// ============================================================================

/// Action passed to `LzipStream.process`.
pub enum LzipStreamAction: u8 {
    Run = 0,
    Finish = 1,
}

/// Status returned by `LzipStream.process`.
pub enum LzipStreamStatus: u8 {
    Ok = 0,
    StreamEnd = 1,
}

/// Result of a single `LzipStream.process` call.
pub struct LzipStreamResult {
    pub bytes_consumed: usize,
    pub bytes_produced: usize,
    pub status: LzipStreamStatus,
}

/// Internal FSM state for `LzipStream`.
pub enum LzipStreamState: u8 {
    Collecting = 0,
    Draining = 1,
    Finished = 2,
}

/// Sans-I/O LZIP stream decompressor matching `lzma_rust2::LzipStream`.
///
/// Pulls no bytes on its own: callers push input chunks via `process(input, output, action)`
/// until `LzipStreamStatus.StreamEnd` is returned.
pub struct LzipStream {
    allocator: std.mem.Allocator,
    state: LzipStreamState,
    allow_multiple_members: bool,
    mem_limit_kb: u32,
    mem_need_kb: u32?,
    input_buf: std.ArrayList(u8),
    output_buf: std.ArrayList(u8),
    output_pos: usize,
    leftover: std.ArrayList(u8),
    members_decoded: usize,
    total_in: u64,
    total_out: u64,
    header_checked: bool,

    /// Creates a new sans-I/O LZIP stream decoder with no memory limit.
    pub static fn init(allocator: std.mem.Allocator, allow_multiple_members: bool): LzipStream {
        return LzipStream.initWithMemLimit(allocator, allow_multiple_members, LZIP_MEM_LIMIT_UNLIMITED);
    }

    /// Creates a new sans-I/O LZIP stream decoder with a memory limit in KiB.
    pub static fn initWithMemLimit(
        allocator: std.mem.Allocator,
        allow_multiple_members: bool,
        mem_limit_kb: u32,
    ): LzipStream {
        return LzipStream {
            allocator: allocator,
            state: LzipStreamState.Collecting,
            allow_multiple_members: allow_multiple_members,
            mem_limit_kb: mem_limit_kb,
            mem_need_kb: null,
            input_buf: std.ArrayList(u8).empty,
            output_buf: std.ArrayList(u8).empty,
            output_pos: 0,
            leftover: std.ArrayList(u8).empty,
            members_decoded: 0,
            total_in: 0,
            total_out: 0,
            header_checked: false,
        };
    }

    pub fn deinit(*_) {
        _.input_buf.deinit(_.allocator);
        _.output_buf.deinit(_.allocator);
        _.leftover.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.state = LzipStreamState.Collecting;
        _.mem_need_kb = null;
        _.input_buf.clearRetainingCapacity();
        _.output_buf.clearRetainingCapacity();
        _.output_pos = 0;
        _.leftover.clearRetainingCapacity();
        _.members_decoded = 0;
        _.total_in = 0;
        _.total_out = 0;
        _.header_checked = false;
    }

    /// Total bytes consumed from caller input across all `process()` calls.
    pub fn totalIn(): u64 {
        return _.total_in;
    }

    /// Total uncompressed bytes produced across all `process()` calls.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Returns true if the stream has finished decoding.
    pub fn isFinished(): bool {
        return _.state == LzipStreamState.Finished;
    }

    /// Returns true if decoded output bytes are buffered and waiting to be drained.
    pub fn hasOutput(): bool {
        return _.output_pos < _.output_buf.items.len;
    }

    /// Number of LZIP members decoded and verified so far.
    pub fn memberCount(): usize {
        return _.members_decoded;
    }

    /// Memory usage in KiB required by the most recently parsed member header.
    pub fn memoryUsage(): u32? {
        return _.mem_need_kb;
    }

    /// Current memory usage limit in KiB (`0xFFFFFFFF` = unlimited).
    pub fn memLimit(): u32 {
        return _.mem_limit_kb;
    }

    /// Updates the memory usage limit in KiB.
    pub fn setMemLimit(*_, limit_kb: u32) {
        _.mem_limit_kb = limit_kb;
    }

    /// Bytes absorbed from input that do not belong to any decoded LZIP member.
    /// Only populated once `LzipStreamStatus.StreamEnd` has been returned.
    pub fn unusedInput(): []const u8 {
        if (_.state == LzipStreamState.Finished) {
            return _.leftover.items;
        }
        return "";
    }

    /// Validates the leading header once at least 6 bytes have been collected.
    fn checkLeadingHeader(*_): !void {
        if (_.header_checked or _.input_buf.items.len < LZIP_HEADER_SIZE) {
            return;
        }
        const hdr = LzipHeader.parse(_.input_buf.items[0..LZIP_HEADER_SIZE]) ?;
        const need_kb = hdr.estimatedMemoryKb();
        _.mem_need_kb = need_kb;
        if (_.mem_limit_kb != LZIP_MEM_LIMIT_UNLIMITED and need_kb > _.mem_limit_kb) {
            return LzmaErrorSet.OutOfMemory;
        }
        _.header_checked = true;
    }

    /// Decodes all buffered LZIP members when `Action.Finish` is signalled.
    fn decodeBufferedMembers(*_): !void {
        const data = _.input_buf.items;
        if (data.len == 0) {
            return LzmaErrorSet.UnexpectedEof;
        }

        let scanner = LzipStreamScanner.init(_.allocator);
        defer scanner.deinit();

        scanner.scanAllowTrailing(data) ?;

        const total_members = scanner.memberCount();
        if (total_members == 0) {
            return LzmaErrorSet.InvalidData;
        }

        const decode_count: usize = if (_.allow_multiple_members) total_members else 1;
        let last_end: usize = 0;

        let idx: usize = 0;
        while (idx < decode_count) {
            const m = scanner.memberAt(idx) ?? return LzmaErrorSet.InvalidData;
            const need_kb = m.estimatedMemoryKb();
            _.mem_need_kb = need_kb;
            if (_.mem_limit_kb != LZIP_MEM_LIMIT_UNLIMITED and need_kb > _.mem_limit_kb) {
                return LzmaErrorSet.OutOfMemory;
            }

            const start: usize = m.start_offset as usize;
            const end: usize = m.endOffset() as usize;
            const member_plain = decodeSingleLzipMemberAlloc(_.allocator, data[start..end], _.mem_limit_kb) ?;
            defer { unsafe { _.allocator.free(member_plain); } }

            _.output_buf.appendSlice(_.allocator, member_plain) catch return LzmaErrorSet.OutOfMemory;
            _.members_decoded += 1;
            last_end = end;
            idx += 1;
        }

        // Preserve any trailing / unconsumed bytes past the decoded member(s).
        _.leftover.clearRetainingCapacity();
        if (last_end < data.len) {
            _.leftover.appendSlice(_.allocator, data[last_end..]) catch return LzmaErrorSet.OutOfMemory;
        }
        _.input_buf.clearRetainingCapacity();
        _.state = LzipStreamState.Draining;
    }

    /// Processes available LZIP input bytes into `output`.
    pub fn process(
        *_,
        input: []const u8,
        output: []u8,
        action: LzipStreamAction,
    ): !LzipStreamResult {
        if (_.state == LzipStreamState.Finished) {
            return LzipStreamResult {
                bytes_consumed: 0,
                bytes_produced: 0,
                status: LzipStreamStatus.StreamEnd,
            };
        }

        let consumed: usize = 0;
        if (_.state == LzipStreamState.Collecting) {
            if (input.len > 0) {
                _.input_buf.appendSlice(_.allocator, input) catch return LzmaErrorSet.OutOfMemory;
                consumed = input.len;
                _.total_in += input.len as u64;
            }

            // Early header & memory-limit validation as soon as 6 bytes arrive.
            _.checkLeadingHeader() ?;

            if (action == LzipStreamAction.Run) {
                return LzipStreamResult {
                    bytes_consumed: consumed,
                    bytes_produced: 0,
                    status: LzipStreamStatus.Ok,
                };
            }

            // Action.Finish: decode all buffered members into output_buf.
            _.decodeBufferedMembers() ?;
        }

        // Drain from output_buf into caller's output slice.
        const avail = _.output_buf.items.len - _.output_pos;
        const to_copy = if (avail < output.len) avail else output.len;
        if (to_copy > 0) {
            @memcpy(output[0..to_copy], _.output_buf.items[_.output_pos.._.output_pos + to_copy]);
            _.output_pos += to_copy;
            _.total_out += to_copy as u64;
        }

        if (_.output_pos >= _.output_buf.items.len) {
            _.state = LzipStreamState.Finished;
            return LzipStreamResult {
                bytes_consumed: consumed,
                bytes_produced: to_copy,
                status: LzipStreamStatus.StreamEnd,
            };
        }

        return LzipStreamResult {
            bytes_consumed: consumed,
            bytes_produced: to_copy,
            status: LzipStreamStatus.Ok,
        };
    }
}

// ============================================================================
// LzipReader (Single-Threaded Reader, ports src/lzip/reader.rs)
// ============================================================================

/// Single-threaded LZIP decompressor over an in-memory byte slice.
///
/// Supports both single-member and concatenated multi-member LZIP streams,
/// sticky error semantics, memory limits, and incremental `read(buf)` streaming.
pub struct LzipReader {
    allocator: std.mem.Allocator,
    source: []const u8,
    scanner: LzipStreamScanner,
    scanned: bool,
    single_member: bool,
    mem_limit_kb: u32,
    next_member_idx: usize,
    current_member_buf: std.ArrayList(u8),
    current_member_pos: usize,
    current_header: LzipHeader?,
    finished: bool,
    sticky_error: LzmaErrorKind?,
    total_consumed: u64,
    total_produced: u64,
    members_read: usize,

    /// Creates a new multi-member LZIP reader over `source`.
    pub static fn init(allocator: std.mem.Allocator, source: []const u8): LzipReader {
        return LzipReader.initWithMemLimit(allocator, source, LZIP_MEM_LIMIT_UNLIMITED);
    }

    /// Creates a new single-member LZIP reader over `source`.
    pub static fn initSingleMember(allocator: std.mem.Allocator, source: []const u8): LzipReader {
        let r = LzipReader.initWithMemLimit(allocator, source, LZIP_MEM_LIMIT_UNLIMITED);
        r.single_member = true;
        return r;
    }

    /// Creates a new LZIP reader with a per-member memory usage limit in KiB.
    pub static fn initWithMemLimit(
        allocator: std.mem.Allocator,
        source: []const u8,
        mem_limit_kb: u32,
    ): LzipReader {
        return LzipReader {
            allocator: allocator,
            source: source,
            scanner: LzipStreamScanner.init(allocator),
            scanned: false,
            single_member: false,
            mem_limit_kb: mem_limit_kb,
            next_member_idx: 0,
            current_member_buf: std.ArrayList(u8).empty,
            current_member_pos: 0,
            current_header: null,
            finished: false,
            sticky_error: null,
            total_consumed: 0,
            total_produced: 0,
            members_read: 0,
        };
    }

    pub fn deinit(*_) {
        _.scanner.deinit();
        _.current_member_buf.deinit(_.allocator);
    }

    /// Ensures the source stream has been scanned for member boundaries.
    fn ensureScanned(*_): !void {
        if (_.scanned) return;
        if (_.source.len == 0) {
            _.scanned = true;
            _.finished = true;
            return;
        }
        _.scanner.scan(_.source) ?;
        if (_.single_member and _.scanner.memberCount() > 1) {
            return LzmaErrorSet.InvalidData;
        }
        _.scanned = true;
    }

    /// Loads and decodes the next LZIP member into `current_member_buf`.
    /// Returns true if a member was loaded, false if all members have been consumed.
    fn loadNextMember(*_): !bool {
        _.ensureScanned() ?;

        if (_.next_member_idx >= _.scanner.memberCount()) {
            _.finished = true;
            return false;
        }

        const m_opt = _.scanner.memberAt(_.next_member_idx);
        if (m := m_opt) {
            const start: usize = m.start_offset as usize;
            const end: usize = m.endOffset() as usize;
            const hdr = LzipHeader.parse(_.source[start..start + LZIP_HEADER_SIZE]) ?;
            _.current_header = hdr;

            const plain = decodeSingleLzipMemberAlloc(_.allocator, _.source[start..end], _.mem_limit_kb) ?;
            defer { unsafe { _.allocator.free(plain); } }

            _.current_member_buf.clearRetainingCapacity();
            _.current_member_buf.appendSlice(_.allocator, plain) catch return LzmaErrorSet.OutOfMemory;
            _.current_member_pos = 0;

            _.next_member_idx += 1;
            _.members_read += 1;
            _.total_consumed += m.member_size;

            return true;
        } else {
            _.finished = true;
            return false;
        }
    }

    /// Reads decompressed bytes into `buf`, returning the number of bytes read (`0` at EOF).
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;

        if (err_kind := _.sticky_error) {
            const err_obj = LzmaError.init(err_kind, "");
            return err_obj.toErrorSet();
        }

        if (_.finished) return 0;

        while (true) {
            if (_.current_member_pos < _.current_member_buf.items.len) {
                const avail = _.current_member_buf.items.len - _.current_member_pos;
                const count = if (avail < buf.len) avail else buf.len;
                @memcpy(buf[0..count], _.current_member_buf.items[_.current_member_pos.._.current_member_pos + count]);
                _.current_member_pos += count;
                _.total_produced += count as u64;
                return count;
            }

            const has_more = _.loadNextMember() catch |e| {
                _.sticky_error = mapErrorToKind(e);
                return e;
            };
            if (!has_more) {
                return 0;
            }
        }
    }

    /// Reads all remaining uncompressed bytes into an owned slice.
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

    /// Returns the number of members decoded so far.
    pub fn memberCount(): usize {
        return _.members_read;
    }

    /// Returns total compressed bytes consumed so far.
    pub fn totalBytesRead(): u64 {
        return _.total_consumed;
    }

    /// Returns total uncompressed bytes produced so far.
    pub fn totalBytesProduced(): u64 {
        return _.total_produced;
    }

    /// Returns true if all members have been read.
    pub fn isFinished(): bool {
        return _.finished;
    }

    /// Returns the most recently parsed member header, if any.
    pub fn currentHeader(): LzipHeader? {
        return _.current_header;
    }

    /// Returns the sticky error kind if decoding previously failed.
    pub fn stickyError(): LzmaErrorKind? {
        return _.sticky_error;
    }
}

/// Maps an error from `LzmaErrorSet` to `LzmaErrorKind` for sticky error reporting.
fn mapErrorToKind(e: anyerror): LzmaErrorKind {
    return switch (e) {
        LzmaErrorSet.InvalidInput => LzmaErrorKind.InvalidInput,
        LzmaErrorSet.InvalidData => LzmaErrorKind.InvalidData,
        LzmaErrorSet.CorruptInput => LzmaErrorKind.CorruptInput,
        LzmaErrorSet.UnexpectedEof => LzmaErrorKind.UnexpectedEof,
        LzmaErrorSet.UnsupportedProperties => LzmaErrorKind.UnsupportedProperties,
        LzmaErrorSet.UnsupportedFilter => LzmaErrorKind.UnsupportedFilter,
        LzmaErrorSet.UnsupportedCheck => LzmaErrorKind.UnsupportedCheck,
        LzmaErrorSet.ChecksumMismatch => LzmaErrorKind.ChecksumMismatch,
        LzmaErrorSet.DictSizeTooSmall => LzmaErrorKind.DictSizeTooSmall,
        LzmaErrorSet.DictSizeTooLarge => LzmaErrorKind.DictSizeTooLarge,
        LzmaErrorSet.RangeCoderError => LzmaErrorKind.RangeCoderError,
        LzmaErrorSet.InvalidHeader => LzmaErrorKind.InvalidHeader,
        LzmaErrorSet.InvalidFooter => LzmaErrorKind.InvalidFooter,
        LzmaErrorSet.InvalidIndex => LzmaErrorKind.InvalidIndex,
        LzmaErrorSet.BufferTooSmall => LzmaErrorKind.BufferTooSmall,
        LzmaErrorSet.OutOfMemory => LzmaErrorKind.OutOfMemory,
        else => LzmaErrorKind.InvalidData,
    };
}

// ============================================================================
// LzipReaderMt (Multi-Threaded / Partitioned Reader, ports src/lzip/reader_mt.rs)
// ============================================================================

/// Statistics collected by `LzipReaderMt`.
pub struct LzipReaderMtStats {
    pub member_count: usize,
    pub members_completed: usize,
    pub worker_count: u32,
    pub total_compressed_bytes: u64,
    pub total_uncompressed_bytes: u64,
}

/// Multi-threaded / partitioned LZIP decompressor matching `lzma_rust2::LzipReaderMt`.
///
/// Upfront scans all member boundaries via `LzipStreamScanner`, validates per-member
/// memory budgets (`mem_limit_kb` covering decoder memory + compressed member +
/// decompressed output), and decodes member partitions in order.
pub struct LzipReaderMt {
    allocator: std.mem.Allocator,
    source: []const u8,
    scanner: LzipStreamScanner,
    num_workers: u32,
    mem_limit_kb: u32,
    next_member_idx: usize,
    current_chunk: std.ArrayList(u8),
    current_chunk_pos: usize,
    finished: bool,
    total_produced: u64,

    /// Creates a new multi-threaded LZIP reader with no memory limit.
    pub static fn init(
        allocator: std.mem.Allocator,
        source: []const u8,
        num_workers: u32,
    ): !LzipReaderMt {
        return LzipReaderMt.initWithMemLimit(allocator, source, LZIP_MEM_LIMIT_UNLIMITED, num_workers);
    }

    /// Creates a new multi-threaded LZIP reader with a per-member memory limit in KiB.
    pub static fn initWithMemLimit(
        allocator: std.mem.Allocator,
        source: []const u8,
        mem_limit_kb: u32,
        num_workers: u32,
    ): !LzipReaderMt {
        let scanner = LzipStreamScanner.init(allocator);
        errdefer scanner.deinit();

        scanner.scan(source) ?;

        let clamped_workers = num_workers;
        if (clamped_workers < 1) clamped_workers = 1;
        if (clamped_workers > LZIP_MAX_WORKERS) clamped_workers = LZIP_MAX_WORKERS;

        return LzipReaderMt {
            allocator: allocator,
            source: source,
            scanner: scanner,
            num_workers: clamped_workers,
            mem_limit_kb: mem_limit_kb,
            next_member_idx: 0,
            current_chunk: std.ArrayList(u8).empty,
            current_chunk_pos: 0,
            finished: false,
            total_produced: 0,
        };
    }

    pub fn deinit(*_) {
        _.scanner.deinit();
        _.current_chunk.deinit(_.allocator);
    }

    /// Returns the total number of LZIP members discovered in the stream.
    pub fn memberCount(): usize {
        return _.scanner.memberCount();
    }

    /// Returns the configured worker count (clamped to `[1, 256]`).
    pub fn workerCount(): u32 {
        return _.num_workers;
    }

    /// Returns the configured per-member memory limit in KiB.
    pub fn memLimitKb(): u32 {
        return _.mem_limit_kb;
    }

    /// Checks whether member `m` fits within `mem_limit_kb` (decoder + compressed + output).
    fn checkMemberMemoryBudget(m: LzipMemberInfo): !void {
        if (_.mem_limit_kb == LZIP_MEM_LIMIT_UNLIMITED) return;
        const limit_bytes: u64 = (_.mem_limit_kb as u64) * 1024;
        const decoder_bytes: u64 = (m.estimatedMemoryKb() as u64) * 1024;
        if (decoder_bytes > limit_bytes) {
            return LzmaErrorSet.OutOfMemory;
        }
        const after_dec = limit_bytes - decoder_bytes;
        if (m.member_size > after_dec) {
            return LzmaErrorSet.OutOfMemory;
        }
        const after_comp = after_dec - m.member_size;
        if (m.data_size > after_comp) {
            return LzmaErrorSet.OutOfMemory;
        }
    }

    /// Decodes the next member work unit into `current_chunk`.
    fn loadNextMemberChunk(*_): !bool {
        if (_.next_member_idx >= _.scanner.memberCount()) {
            _.finished = true;
            return false;
        }

        const m_opt = _.scanner.memberAt(_.next_member_idx);
        if (m := m_opt) {
            _.checkMemberMemoryBudget(m) ?;

            const start: usize = m.start_offset as usize;
            const end: usize = m.endOffset() as usize;
            const plain = decodeSingleLzipMemberAlloc(_.allocator, _.source[start..end], _.mem_limit_kb) ?;
            defer { unsafe { _.allocator.free(plain); } }

            _.current_chunk.clearRetainingCapacity();
            _.current_chunk.appendSlice(_.allocator, plain) catch return LzmaErrorSet.OutOfMemory;
            _.current_chunk_pos = 0;
            _.next_member_idx += 1;

            return true;
        } else {
            _.finished = true;
            return false;
        }
    }

    /// Reads decompressed bytes into `buf`.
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

            const has_more = _.loadNextMemberChunk() ?;
            if (!has_more) return 0;
        }
    }

    /// Reads all remaining decompressed data into a newly allocated slice.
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

    /// Returns a snapshot of decoding statistics.
    pub fn stats(): LzipReaderMtStats {
        return LzipReaderMtStats {
            member_count: _.scanner.memberCount(),
            members_completed: _.next_member_idx,
            worker_count: _.num_workers,
            total_compressed_bytes: _.scanner.totalCompressedSize(),
            total_uncompressed_bytes: _.total_produced,
        };
    }
}

// ============================================================================
// LzipWriter (Single-Threaded Writer, ports src/lzip/writer.rs)
// ============================================================================

/// Single-threaded LZIP compressor matching `lzma_rust2::LzipWriter`.
///
/// Accumulates uncompressed input and splits it into one or more LZIP members
/// according to `LzipOptions.member_size`, writing valid 6-byte headers,
/// LZMA-302eos payloads, and 20-byte CRC32+size trailers.
pub struct LzipWriter {
    allocator: std.mem.Allocator,
    options: LzipOptions,
    output: std.ArrayList(u8),
    member_buf: std.ArrayList(u8),
    finished: bool,
    members_written: usize,
    total_uncompressed: u64,
    total_compressed: u64,

    /// Creates a new LZIP writer with the specified options.
    pub static fn init(allocator: std.mem.Allocator, options: LzipOptions): LzipWriter {
        return LzipWriter {
            allocator: allocator,
            options: options.normalized(),
            output: std.ArrayList(u8).empty,
            member_buf: std.ArrayList(u8).empty,
            finished: false,
            members_written: 0,
            total_uncompressed: 0,
            total_compressed: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.allocator);
        _.member_buf.deinit(_.allocator);
    }

    /// Encodes `member_buf` as one complete LZIP member and clears `member_buf`.
    fn flushCurrentMember(*_): !void {
        const member_len = encodeSingleLzipMemberInto(
            _.allocator,
            &_.output,
            _.member_buf.items,
            _.options,
        ) ?;
        _.member_buf.clearRetainingCapacity();
        _.members_written += 1;
        _.total_compressed += member_len;
    }

    /// Writes uncompressed bytes to the LZIP stream, returning bytes accepted.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidData;
        }
        if (buf.len == 0) return 0;

        let remaining = buf;
        let total_written: usize = 0;

        while (remaining.len > 0) {
            if (ms := _.options.member_size) {
                const cap_left: u64 = if ((_.member_buf.items.len as u64) < ms)
                    ms - (_.member_buf.items.len as u64)
                else
                    0;

                if (cap_left == 0) {
                    _.flushCurrentMember() ?;
                    continue;
                }

                const to_take: usize = if ((remaining.len as u64) < cap_left)
                    remaining.len
                else
                    (cap_left as usize);

                _.member_buf.appendSlice(_.allocator, remaining[0..to_take]) catch return LzmaErrorSet.OutOfMemory;
                _.total_uncompressed += to_take as u64;
                total_written += to_take;
                remaining = remaining[to_take..];

                if ((_.member_buf.items.len as u64) >= ms) {
                    _.flushCurrentMember() ?;
                }
            } else {
                _.member_buf.appendSlice(_.allocator, remaining) catch return LzmaErrorSet.OutOfMemory;
                _.total_uncompressed += remaining.len as u64;
                total_written += remaining.len;
                remaining = remaining[remaining.len..];
            }
        }

        return total_written;
    }

    /// Writes all bytes in `buf` to the LZIP stream.
    pub fn writeAll(*_, buf: []const u8): !void {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.write(buf[pos..]) ?;
            if (n == 0) return LzmaErrorSet.InvalidData;
            pos += n;
        }
    }

    /// Flushes buffered member data if non-empty.
    pub fn flush(*_): !void {
        if (_.finished) return;
        if (_.member_buf.items.len > 0) {
            _.flushCurrentMember() ?;
        }
    }

    /// Finalizes the LZIP stream. If no data was ever written, emits a single
    /// valid empty LZIP member.
    pub fn finish(*_): !void {
        if (_.finished) return;

        if (_.member_buf.items.len > 0 or _.members_written == 0) {
            _.flushCurrentMember() ?;
        }
        _.finished = true;
    }

    /// Finalizes the stream and returns an owned slice of the compressed LZIP bytes.
    pub fn finishAlloc(*_): ![]u8 {
        _.finish() ?;
        return _.output.toOwnedSlice(_.allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    /// Borrows the compressed output bytes written so far.
    pub fn writtenBytes(): []const u8 {
        return _.output.items;
    }

    /// Returns the number of LZIP members emitted so far.
    pub fn memberCount(): usize {
        return _.members_written;
    }

    /// Returns the total uncompressed bytes written so far.
    pub fn totalUncompressed(): u64 {
        return _.total_uncompressed;
    }

    /// Returns the total compressed bytes emitted so far.
    pub fn totalCompressed(): u64 {
        return _.total_compressed;
    }

    /// Returns true if `finish()` has completed.
    pub fn isFinished(): bool {
        return _.finished;
    }
}

// ============================================================================
// LzipWriterMt (Multi-Threaded / Partitioned Writer, ports src/lzip/writer_mt.rs)
// ============================================================================

/// Multi-threaded / partitioned LZIP compressor matching `lzma_rust2::LzipWriterMt`.
///
/// Requires `options.member_size` to be set (clamped to at least `dict_size`),
/// partitions input into independent member work units, tracks uncompressed
/// progress bytes, and emits members in strict input order.
pub struct LzipWriterMt {
    allocator: std.mem.Allocator,
    options: LzipOptions,
    member_size: usize,
    num_workers: u32,
    output: std.ArrayList(u8),
    current_work_unit: std.ArrayList(u8),
    finished: bool,
    members_written: usize,
    progress_bytes: u64,
    total_compressed: u64,

    /// Creates a new multi-threaded LZIP writer.
    /// Returns `LzmaErrorSet.InvalidInput` if `options.member_size` is `null`.
    pub static fn init(
        allocator: std.mem.Allocator,
        options: LzipOptions,
        num_workers: u32,
    ): !LzipWriterMt {
        const raw_ms = options.member_size ?? return LzmaErrorSet.InvalidInput;
        let norm = options.normalized();
        const dict_u64: u64 = norm.lzma_options.dict_size as u64;
        const eff_ms_u64: u64 = if (raw_ms > dict_u64) raw_ms else dict_u64;
        if (eff_ms_u64 > (std.math.maxInt(usize) as u64)) {
            return LzmaErrorSet.InvalidInput;
        }

        let clamped_workers = num_workers;
        if (clamped_workers < 1) clamped_workers = 1;
        if (clamped_workers > LZIP_MAX_WORKERS) clamped_workers = LZIP_MAX_WORKERS;
        norm.num_workers = clamped_workers;

        return LzipWriterMt {
            allocator: allocator,
            options: norm,
            member_size: eff_ms_u64 as usize,
            num_workers: clamped_workers,
            output: std.ArrayList(u8).empty,
            current_work_unit: std.ArrayList(u8).empty,
            finished: false,
            members_written: 0,
            progress_bytes: 0,
            total_compressed: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.allocator);
        _.current_work_unit.deinit(_.allocator);
    }

    /// Encodes the current work unit as an independent LZIP member and advances progress.
    fn dispatchWorkUnit(*_): !void {
        if (_.current_work_unit.items.len == 0) return;

        let single_opts = _.options;
        single_opts.member_size = null;

        const data = _.current_work_unit.items;
        const member_len = encodeSingleLzipMemberInto(
            _.allocator,
            &_.output,
            data,
            single_opts,
        ) ?;

        // Advance progress in 64 KiB steps matching upstream `LzipWriterMt` behavior.
        let pos: usize = 0;
        while (pos < data.len) {
            const rem = data.len - pos;
            const step = if (rem < LZIP_MT_PROGRESS_CHUNK_SIZE) rem else LZIP_MT_PROGRESS_CHUNK_SIZE;
            _.progress_bytes += step as u64;
            pos += step;
        }

        _.current_work_unit.clearRetainingCapacity();
        _.members_written += 1;
        _.total_compressed += member_len;
    }

    /// Writes uncompressed bytes into the partitioned work queue.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidData;
        }
        if (buf.len == 0) return 0;

        let remaining = buf;
        let total_written: usize = 0;

        while (remaining.len > 0) {
            const cap_left = if (_.current_work_unit.items.len < _.member_size)
                _.member_size - _.current_work_unit.items.len
            else
                0;

            const to_write = if (remaining.len < cap_left) remaining.len else cap_left;
            if (to_write > 0) {
                _.current_work_unit.appendSlice(_.allocator, remaining[0..to_write]) catch return LzmaErrorSet.OutOfMemory;
                remaining = remaining[to_write..];
                total_written += to_write;
            }

            if (_.current_work_unit.items.len >= _.member_size) {
                _.dispatchWorkUnit() ?;
            }
        }

        return total_written;
    }

    /// Writes all bytes in `buf`.
    pub fn writeAll(*_, buf: []const u8): !void {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.write(buf[pos..]) ?;
            if (n == 0) return LzmaErrorSet.InvalidData;
            pos += n;
        }
    }

    /// Flushes any buffered work unit into a completed LZIP member.
    pub fn flush(*_): !void {
        if (_.finished) return;
        if (_.current_work_unit.items.len > 0) {
            _.dispatchWorkUnit() ?;
        }
    }

    /// Finalizes the multi-member LZIP stream. Emits a single empty member if
    /// no input bytes were written.
    pub fn finish(*_): !void {
        if (_.finished) return;

        if (_.current_work_unit.items.len > 0) {
            _.dispatchWorkUnit() ?;
        }

        if (_.members_written == 0) {
            let single_opts = _.options;
            single_opts.member_size = null;
            const empty_slice: []const u8 = "";
            const member_len = encodeSingleLzipMemberInto(
                _.allocator,
                &_.output,
                empty_slice,
                single_opts,
            ) ?;
            _.members_written += 1;
            _.total_compressed += member_len;
        }

        _.finished = true;
    }

    /// Finalizes the stream and returns an owned slice of compressed LZIP bytes.
    pub fn finishAlloc(*_): ![]u8 {
        _.finish() ?;
        return _.output.toOwnedSlice(_.allocator) catch return LzmaErrorSet.OutOfMemory;
    }

    /// Borrows the compressed LZIP bytes emitted so far.
    pub fn writtenBytes(): []const u8 {
        return _.output.items;
    }

    /// Returns total uncompressed bytes processed (progress counter).
    pub fn progressBytes(): u64 {
        return _.progress_bytes;
    }

    /// Returns the number of LZIP members emitted so far.
    pub fn memberCount(): usize {
        return _.members_written;
    }

    /// Returns the configured worker count.
    pub fn workerCount(): u32 {
        return _.num_workers;
    }

    /// Returns true if `finish()` has completed.
    pub fn isFinished(): bool {
        return _.finished;
    }
}

// ============================================================================
// One-Shot Convenience API
// ============================================================================

/// Compresses `input` into an LZIP container (single-member or multi-member
/// depending on `options.member_size`) and returns an owned slice.
pub fn encodeLzipAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: LzipOptions,
): ![]u8 {
    let writer = LzipWriter.init(allocator, options);
    defer writer.deinit();

    writer.writeAll(input) ?;
    return writer.finishAlloc();
}

/// Decompresses a single-member or multi-member LZIP stream into an owned slice,
/// verifying every member's header, CRC-32, data size, and member size.
pub fn decodeLzipAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]u8 {
    let reader = LzipReader.init(allocator, input);
    defer reader.deinit();

    return reader.readAllAlloc(allocator);
}

/// Decompresses strictly a single LZIP member (rejects concatenated multi-member
/// streams or trailing data).
pub fn decodeLzipSingleMemberAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]u8 {
    let reader = LzipReader.initSingleMember(allocator, input);
    defer reader.deinit();

    return reader.readAllAlloc(allocator);
}

/// Inspects an LZIP stream without decompressing payloads, returning a summary
/// of member count, total compressed/uncompressed sizes, and maximum dictionary size.
pub fn inspectLzipStream(
    allocator: std.mem.Allocator,
    input: []const u8,
): !LzipStreamSummary {
    let scanner = LzipStreamScanner.init(allocator);
    defer scanner.deinit();

    scanner.scanAllowTrailing(input) ?;
    return scanner.summary();
}

/// Fully verifies an LZIP stream by decompressing all members and checking
/// every CRC-32, data size, and member size trailer. Returns `true` if valid.
pub fn verifyLzipIntegrity(
    allocator: std.mem.Allocator,
    input: []const u8,
): !bool {
    const plain = decodeLzipAlloc(allocator, input) catch return false;
    unsafe { allocator.free(plain); }
    return true;
}

// ============================================================================
// Exports
// ============================================================================

export {
    LZIP_MAGIC,
    LZIP_VERSION,
    LZIP_HEADER_SIZE,
    LZIP_TRAILER_SIZE,
    LZIP_MIN_MEMBER_SIZE,
    LZIP_MIN_DICT_SIZE,
    LZIP_MAX_DICT_SIZE,
    LZIP_LC,
    LZIP_LP,
    LZIP_PB,
    LZIP_MAX_WORKERS,
    LZIP_MT_PROGRESS_CHUNK_SIZE,
    LZIP_MEM_LIMIT_UNLIMITED,
    lzipLzmaProps,
    decodeLzipDictSize,
    encodeLzipDictSize,
    isValidLzipDictByte,
    estimateLzipDecoderMemoryKb,
    clampLzipDictSize,
    hasLzipMagic,
    LzipHeader,
    LzipTrailer,
    LzipMemberInfo,
    LzipStreamSummary,
    LzipStreamScanner,
    LzipOptions,
    LzipStreamAction,
    LzipStreamStatus,
    LzipStreamResult,
    LzipStreamState,
    LzipStream,
    LzipReader,
    LzipReaderMtStats,
    LzipReaderMt,
    LzipWriter,
    LzipWriterMt,
    encodeLzipAlloc,
    decodeLzipAlloc,
    decodeLzipSingleMemberAlloc,
    inspectLzipStream,
    verifyLzipIntegrity,
};
