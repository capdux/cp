// I/O value compression framing, codecs (None, Zlib, RLE), checksum integrity & decompression guards
// Migrated from crates.io/cached@4.2.0 (src/stores/io_value_compression.rs)

import { crc32, compressZlib, decompressZlib } from "cap:deflate";
import { bytesEq } from "../traits.cp";
import { CacheVec } from "../traits.cp";

const std = @import("std");

// ============================================================================
// Constants & Frame Magic
// ============================================================================

/// 4-byte magic prefix for CP cached compressed value frames ("CPC1").
pub const CACHE_FRAME_MAGIC: [4]u8 = [0x43, 0x50, 0x43, 0x31];

/// Standard Zstd frame magic (detected for compatibility diagnostics).
pub const ZSTD_FRAME_MAGIC: [4]u8 = [0x28, 0xb5, 0x2f, 0xfd];

/// Fixed header size in bytes:
/// `[0..4] magic | [4] codec | [5] flags | [6..8] reserved | [8..12] orig_len | [12..16] crc32`
pub const CACHE_FRAME_HEADER_LEN: usize = 16;

/// Default minimum payload size before compression is attempted (256 bytes, matching upstream).
pub const DEFAULT_MIN_COMPRESS_SIZE: usize = 256;

/// Default maximum allowed decompressed size (64 MiB, matching upstream).
pub const DEFAULT_MAX_DECOMPRESSED_SIZE: usize = 64 * 1024 * 1024;

// ============================================================================
// Compression Enums & Errors
// ============================================================================

/// Codec tag encoded in `CompressedFrameHeader`.
pub enum CompressionKind: u8 {
    /// Pass-through uncompressed bytes.
    None = 0,
    /// RFC 1950 Zlib compression via `cap:zlib`.
    Zlib = 1,
    /// Fast pure-CP PackBits-style Run-Length Encoding for repetitive payloads.
    Rle = 2,
    /// Zstd compatibility tag (uses Zlib transport when native zstd is unavailable).
    Zstd = 3,
}

/// Compression configuration enum matching `cached::stores::Compression`.
pub struct Compression {
    pub kind: CompressionKind,
    pub level: i32,

    pub static fn none(): Compression {
        return Compression {
            kind: CompressionKind.None,
            level: 0,
        };
    }

    pub static fn zlib(level: i32): Compression {
        return Compression {
            kind: CompressionKind.Zlib,
            level: level,
        };
    }

    pub static fn rle(): Compression {
        return Compression {
            kind: CompressionKind.Rle,
            level: 1,
        };
    }

    pub static fn zstd(level: i32): Compression {
        return Compression {
            kind: CompressionKind.Zstd,
            level: level,
        };
    }

    pub fn isEnabled(): bool {
        return _.kind != CompressionKind.None;
    }
}

/// Errors returned during compression/decompression framing.
pub err CompressionError {
    OutOfMemory,
    InvalidHeader,
    UnsupportedCodec,
    ChecksumMismatch,
    DecompressionLimitExceeded,
    CorruptPayload,
    UnexpectedEof,
}

/// Returns `true` if a decode error indicates memory/limit pressure rather than corruption
/// (matching upstream `should_preserve_on_decode_error` so readers don't delete valid entries).
pub fn shouldPreserveOnDecodeError(err_kind: CompressionError): bool {
    return err_kind == CompressionError.OutOfMemory ||
        err_kind == CompressionError.DecompressionLimitExceeded;
}

// ============================================================================
// Little-Endian Helpers
// ============================================================================

fn compWriteU32LE(buf: []u8, offset: usize, val: u32) {
    buf[offset] = (val & 0xff) as u8;
    buf[offset + 1] = ((val >> 8) & 0xff) as u8;
    buf[offset + 2] = ((val >> 16) & 0xff) as u8;
    buf[offset + 3] = ((val >> 24) & 0xff) as u8;
}

fn compReadU32LE(buf: []const u8, offset: usize): u32 {
    return (buf[offset] as u32) |
        ((buf[offset + 1] as u32) << 8) |
        ((buf[offset + 2] as u32) << 16) |
        ((buf[offset + 3] as u32) << 24);
}

// ============================================================================
// CompressedFrameHeader
// ============================================================================

/// Parsed 16-byte frame header guarding compressed cache values.
pub struct CompressedFrameHeader {
    pub codec: CompressionKind,
    pub flags: u8,
    pub uncompressed_len: u32,
    pub checksum_crc32: u32,

    pub static fn new(codec: CompressionKind, uncompressed_len: u32, checksum_crc32: u32): CompressedFrameHeader {
        return CompressedFrameHeader {
            codec: codec,
            flags: 0,
            uncompressed_len: uncompressed_len,
            checksum_crc32: checksum_crc32,
        };
    }

    pub fn encodeInto(buf: []u8) {
        buf[0] = CACHE_FRAME_MAGIC[0];
        buf[1] = CACHE_FRAME_MAGIC[1];
        buf[2] = CACHE_FRAME_MAGIC[2];
        buf[3] = CACHE_FRAME_MAGIC[3];
        buf[4] = @intFromEnum(_.codec);
        buf[5] = _.flags;
        buf[6] = 0;
        buf[7] = 0;
        compWriteU32LE(buf, 8, _.uncompressed_len);
        compWriteU32LE(buf, 12, _.checksum_crc32);
    }

    pub static fn hasMagic(data: []const u8): bool {
        if (data.len < CACHE_FRAME_HEADER_LEN) {
            return false;
        }
        return data[0] == CACHE_FRAME_MAGIC[0] &&
            data[1] == CACHE_FRAME_MAGIC[1] &&
            data[2] == CACHE_FRAME_MAGIC[2] &&
            data[3] == CACHE_FRAME_MAGIC[3];
    }

    pub static fn decode(data: []const u8): CompressedFrameHeader ! CompressionError {
        if (data.len < CACHE_FRAME_HEADER_LEN) {
            return CompressionError.InvalidHeader;
        }
        if (!CompressedFrameHeader.hasMagic(data)) {
            return CompressionError.InvalidHeader;
        }
        const raw_codec = data[4];
        let codec = CompressionKind.None;
        if (raw_codec == 0) {
            codec = CompressionKind.None;
        } else if (raw_codec == 1) {
            codec = CompressionKind.Zlib;
        } else if (raw_codec == 2) {
            codec = CompressionKind.Rle;
        } else if (raw_codec == 3) {
            codec = CompressionKind.Zstd;
        } else {
            return CompressionError.UnsupportedCodec;
        }
        return CompressedFrameHeader {
            codec: codec,
            flags: data[5],
            uncompressed_len: compReadU32LE(data, 8),
            checksum_crc32: compReadU32LE(data, 12),
        };
    }
}

// ============================================================================
// Pure-CP PackBits RLE Codec (Fast, Zero External Deps)
// ============================================================================

/// Encodes `input` using PackBits-style RLE:
/// - Control byte `0x00..0x7F` (`n`): copy next `n + 1` literal bytes
/// - Control byte `0x80..0xFF` (`n`): repeat next byte `(n - 0x80) + 3` times
pub fn rleEncode(input: []const u8): CacheVec<u8> ! CompressionError {
    let out = CacheVec<u8>.withCapacity(input.len + 16);
    let i: usize = 0;
    while (i < input.len) {
        // Check for a run of >= 3 identical bytes.
        let run_len: usize = 1;
        while ((i + run_len) < input.len && run_len < 130 && input[i + run_len] == input[i]) {
            run_len += 1;
        }
        if (run_len >= 3) {
            const ctrl: u8 = (0x80 + (run_len - 3)) as u8;
            if (!out.push(ctrl) || !out.push(input[i])) {
                out.deinit();
                return CompressionError.OutOfMemory;
            }
            i += run_len;
        } else {
            // Collect literals until a run of >= 3 or 128 literals.
            const lit_start = i;
            let lit_len: usize = 0;
            while ((i + lit_len) < input.len && lit_len < 128) {
                if ((i + lit_len + 2) < input.len &&
                    input[i + lit_len] == input[i + lit_len + 1] &&
                    input[i + lit_len] == input[i + lit_len + 2])
                {
                    break;
                }
                lit_len += 1;
            }
            if (lit_len == 0) {
                lit_len = 1;
            }
            const ctrl: u8 = (lit_len - 1) as u8;
            if (!out.push(ctrl)) {
                out.deinit();
                return CompressionError.OutOfMemory;
            }
            let k: usize = 0;
            while (k < lit_len) {
                if (!out.push(input[lit_start + k])) {
                    out.deinit();
                    return CompressionError.OutOfMemory;
                }
                k += 1;
            }
            i += lit_len;
        }
    }
    return out;
}

/// Decodes PackBits-style RLE stream with a hard `max_output_size` decompression guard.
pub fn rleDecode(input: []const u8, max_output_size: usize): CacheVec<u8> ! CompressionError {
    let out = CacheVec<u8>.withCapacity(if (input.len < max_output_size) input.len else max_output_size);
    let i: usize = 0;
    while (i < input.len) {
        const ctrl = input[i];
        i += 1;
        if (ctrl < 0x80) {
            const lit_len: usize = (ctrl as usize) + 1;
            if (i + lit_len > input.len) {
                out.deinit();
                return CompressionError.UnexpectedEof;
            }
            if (out.len + lit_len > max_output_size) {
                out.deinit();
                return CompressionError.DecompressionLimitExceeded;
            }
            let k: usize = 0;
            while (k < lit_len) {
                if (!out.push(input[i + k])) {
                    out.deinit();
                    return CompressionError.OutOfMemory;
                }
                k += 1;
            }
            i += lit_len;
        } else {
            if (i >= input.len) {
                out.deinit();
                return CompressionError.UnexpectedEof;
            }
            const run_len: usize = ((ctrl - 0x80) as usize) + 3;
            const byte_val = input[i];
            i += 1;
            if (out.len + run_len > max_output_size) {
                out.deinit();
                return CompressionError.DecompressionLimitExceeded;
            }
            let k: usize = 0;
            while (k < run_len) {
                if (!out.push(byte_val)) {
                    out.deinit();
                    return CompressionError.OutOfMemory;
                }
                k += 1;
            }
        }
    }
    return out;
}

// ============================================================================
// CompressionSettings & IoValueCompression
// ============================================================================

/// Configuration parameters for `IoValueCompression`.
pub struct CompressionSettings {
    pub algorithm: Compression?,
    pub min_compress_size: usize,
    pub max_decompressed_size: usize,
    pub verify_checksum: bool,

    pub static fn defaultSettings(): CompressionSettings {
        return CompressionSettings {
            algorithm: null,
            min_compress_size: DEFAULT_MIN_COMPRESS_SIZE,
            max_decompressed_size: DEFAULT_MAX_DECOMPRESSED_SIZE,
            verify_checksum: true,
        };
    }
}

/// Statistics tracked by `IoValueCompression` for observability.
pub struct CompressionStats {
    pub encoded_frames: u64,
    pub skipped_below_threshold: u64,
    pub skipped_incompressible: u64,
    pub decoded_frames: u64,
    pub passthrough_decodes: u64,
    pub total_raw_bytes: u64,
    pub total_compressed_bytes: u64,

    pub static fn new(): CompressionStats {
        return CompressionStats {
            encoded_frames: 0,
            skipped_below_threshold: 0,
            skipped_incompressible: 0,
            decoded_frames: 0,
            passthrough_decodes: 0,
            total_raw_bytes: 0,
            total_compressed_bytes: 0,
        };
    }

    /// Overall compression ratio `compressed / raw` (lower is better; 1.0 if no frames).
    pub fn compressionRatio(): f64 {
        if (_.total_raw_bytes == 0) {
            return 1.0;
        }
        return (_.total_compressed_bytes as f64) / (_.total_raw_bytes as f64);
    }
}

/// Codec engine for persistent/network cache values (DiskCache, RedbCache, RedisCache).
///
/// Mirrors `cached::stores::io_value_compression::IoValueCompression`:
/// - Compresses payloads >= `min_compress_size` and <= `max_decompressed_size`
/// - Only emits a compressed frame when the framed result is strictly smaller than the raw input
/// - Transparently decodes both framed compressed values and raw uncompressed values
/// - Validates CRC32 checksum and enforces `max_decompressed_size` to prevent resource exhaustion
pub struct IoValueCompression {
    pub settings: CompressionSettings,
    pub stats: CompressionStats,

    pub static fn new(): IoValueCompression {
        return IoValueCompression {
            settings: CompressionSettings.defaultSettings(),
            stats: CompressionStats.new(),
        };
    }

    pub static fn withAlgorithm(algorithm: Compression): IoValueCompression {
        let c = IoValueCompression.new();
        c.settings.algorithm = algorithm;
        return c;
    }

    pub fn setAlgorithm(*_, algorithm: Compression) {
        _.settings.algorithm = algorithm;
    }

    pub fn disable(*_) {
        _.settings.algorithm = null;
    }

    pub fn setMinCompressSize(*_, size: usize) {
        _.settings.min_compress_size = size;
    }

    pub fn setMaxDecompressedSize(*_, size: usize) {
        _.settings.max_decompressed_size = size;
    }

    pub fn setVerifyChecksum(*_, verify: bool) {
        _.settings.verify_checksum = verify;
    }

    pub fn isEnabled(): bool {
        if (algo := _.settings.algorithm) {
            return algo.isEnabled();
        }
        return false;
    }

    fn copyToVec(data: []const u8): CacheVec<u8> ! CompressionError {
        let out = CacheVec<u8>.withCapacity(data.len);
        if (!out.pushSlice(data)) {
            out.deinit();
            return CompressionError.OutOfMemory;
        }
        return out;
    }

    fn buildFramed(codec: CompressionKind, raw_data: []const u8, payload: []const u8): CacheVec<u8> ! CompressionError {
        const total_len = CACHE_FRAME_HEADER_LEN + payload.len;
        let out = CacheVec<u8>.withCapacity(total_len);
        let hdr_buf: [16]u8 = [0; 16];
        const sum = crc32(raw_data);
        const hdr = CompressedFrameHeader.new(codec, raw_data.len as u32, sum);
        hdr.encodeInto(hdr_buf[0..16]);
        if (!out.pushSlice(hdr_buf[0..16]) || !out.pushSlice(payload)) {
            out.deinit();
            return CompressionError.OutOfMemory;
        }
        return out;
    }

    /// Encodes `bytes` according to configured compression settings.
    /// Returns a newly allocated `CacheVec<u8>` (caller must call `.deinit()`).
    pub fn encode(*_, bytes: []const u8): CacheVec<u8> ! CompressionError {
        if (_.settings.algorithm == null) {
            _.stats.skipped_below_threshold += 1;
            return _.copyToVec(bytes);
        }
        const algo = _.settings.algorithm ?? Compression.none();
        if (!algo.isEnabled()) {
            _.stats.skipped_below_threshold += 1;
            return _.copyToVec(bytes);
        }
        if (bytes.len < _.settings.min_compress_size || bytes.len > _.settings.max_decompressed_size) {
            _.stats.skipped_below_threshold += 1;
            return _.copyToVec(bytes);
        }
        if (algo.kind == CompressionKind.Rle) {
            let compressed = try rleEncode(bytes);
            defer compressed.deinit();
            if (CACHE_FRAME_HEADER_LEN + compressed.len < bytes.len) {
                const framed = try _.buildFramed(CompressionKind.Rle, bytes, compressed.asSlice());
                _.stats.encoded_frames += 1;
                _.stats.total_raw_bytes += bytes.len as u64;
                _.stats.total_compressed_bytes += framed.len as u64;
                return framed;
            }
            _.stats.skipped_incompressible += 1;
            return _.copyToVec(bytes);
        }
        // Zlib (and Zstd compat mode) via cap:deflate
        const zbytes = compressZlib(std.heap.page_allocator, bytes) catch {
            _.stats.skipped_incompressible += 1;
            return _.copyToVec(bytes);
        };
        defer { unsafe { std.heap.page_allocator.free(zbytes); } }
        if (CACHE_FRAME_HEADER_LEN + zbytes.len < bytes.len) {
            const framed = try _.buildFramed(CompressionKind.Zlib, bytes, zbytes);
            _.stats.encoded_frames += 1;
            _.stats.total_raw_bytes += bytes.len as u64;
            _.stats.total_compressed_bytes += framed.len as u64;
            return framed;
        }
        _.stats.skipped_incompressible += 1;
        return _.copyToVec(bytes);
    }

    /// Decodes a potentially compressed byte slice. Unframed bytes pass through unchanged.
    /// Returns a newly allocated `CacheVec<u8>` (caller must call `.deinit()`).
    pub fn decode(*_, bytes: []const u8): CacheVec<u8> ! CompressionError {
        if (!CompressedFrameHeader.hasMagic(bytes)) {
            _.stats.passthrough_decodes += 1;
            return _.copyToVec(bytes);
        }
        const hdr = try CompressedFrameHeader.decode(bytes);
        if ((hdr.uncompressed_len as usize) > _.settings.max_decompressed_size) {
            return CompressionError.DecompressionLimitExceeded;
        }
        const payload = bytes[CACHE_FRAME_HEADER_LEN..bytes.len];
        let decoded = CacheVec<u8>.new();
        if (hdr.codec == CompressionKind.None) {
            decoded = try _.copyToVec(payload);
        } else if (hdr.codec == CompressionKind.Rle) {
            decoded = try rleDecode(payload, _.settings.max_decompressed_size);
        } else if (hdr.codec == CompressionKind.Zlib || hdr.codec == CompressionKind.Zstd) {
            const raw = decompressZlib(std.heap.page_allocator, payload) catch {
                return CompressionError.CorruptPayload;
            };
            defer { unsafe { std.heap.page_allocator.free(raw); } }
            if (raw.len > _.settings.max_decompressed_size) {
                return CompressionError.DecompressionLimitExceeded;
            }
            decoded = try _.copyToVec(raw);
        } else {
            return CompressionError.UnsupportedCodec;
        }
        if (decoded.len != (hdr.uncompressed_len as usize)) {
            decoded.deinit();
            return CompressionError.CorruptPayload;
        }
        if (_.settings.verify_checksum) {
            const actual_crc = crc32(decoded.asSlice());
            if (actual_crc != hdr.checksum_crc32) {
                decoded.deinit();
                return CompressionError.ChecksumMismatch;
            }
        }
        _.stats.decoded_frames += 1;
        return decoded;
    }

    /// Inspects a byte slice and returns its `CompressedFrameHeader` if framed, else `null`.
    pub fn inspectFrame(bytes: []const u8): CompressedFrameHeader? {
        if (!CompressedFrameHeader.hasMagic(bytes)) {
            return null;
        }
        return CompressedFrameHeader.decode(bytes) catch null;
    }
}
