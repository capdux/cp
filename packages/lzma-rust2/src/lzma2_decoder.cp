// lzma-rust2/src/lzma2_decoder.cp
// LZMA2 chunk header parser, stateful Lzma2Decoder, streaming Lzma2Reader,
// sans-I/O Lzma2Stream, multi-block Lzma2ReaderMt, and one-shot decoders
// matching crates.io/lzma-rust2@0.26.0 (src/lzma2_reader.rs & src/lzma2_reader_mt.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readU16BE } from "cap:bin";
import { LzmaErrorSet } from "./error.cp";
import {
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    LZMA2_UNCOMPRESSED_MAX,
    LZMA2_COMPRESSED_MAX,
    LzmaProps,
    decodeLzma2DictSize,
} from "./state.cp";
import { RangeDecoder } from "./range_coder.cp";
import { LzDecoder, normalizeDictSize } from "./lz_decoder.cp";
import {
    LzmaDecoder,
    LzmaAction,
    LzmaStatus,
    LzmaStreamResult,
    RC_INIT_SIZE,
} from "./lzma_decoder.cp";

/// Maximum compressed payload size of a single LZMA2 chunk (64 KiB).
pub const LZMA2_COMPRESSED_SIZE_MAX: u32 = 65536;

/// Maximum uncompressed payload size of a single LZMA2 LZMA chunk (2 MiB).
pub const LZMA2_LZMA_UNCOMPRESSED_MAX: usize = 2097152;

/// LZMA2 control byte: end of stream marker.
pub const LZMA2_CONTROL_END: u8 = 0x00;

/// LZMA2 control byte: uncompressed chunk, reset dictionary.
pub const LZMA2_CONTROL_UNCOMP_RESET: u8 = 0x01;

/// LZMA2 control byte: uncompressed chunk, preserve dictionary.
pub const LZMA2_CONTROL_UNCOMP: u8 = 0x02;

/// LZMA2 control byte threshold: LZMA chunk (no reset).
pub const LZMA2_CONTROL_LZMA_MIN: u8 = 0x80;

/// LZMA2 control byte threshold: LZMA chunk, reset state.
pub const LZMA2_CONTROL_LZMA_RESET_STATE: u8 = 0xA0;

/// LZMA2 control byte threshold: LZMA chunk, reset state and properties.
pub const LZMA2_CONTROL_LZMA_RESET_PROPS: u8 = 0xC0;

/// LZMA2 control byte threshold: LZMA chunk, reset dictionary, state, and properties.
pub const LZMA2_CONTROL_LZMA_RESET_ALL: u8 = 0xE0;

/// Maximum worker concurrency cap for `Lzma2ReaderMt`.
pub const LZMA2_MAX_WORKERS: u32 = 256;

/// Default drain batch size for streaming LZMA2 operations.
pub const LZMA2_DEFAULT_DRAIN_MAX: usize = 4096;

/// Rounds an LZMA2 dictionary size up to a 16-byte boundary (saturating at `u32::MAX`).
pub fn lzma2NormalizeDictSize(dict_size: u32): u32 {
    if (dict_size >= 0xFFFFFFF0) {
        return 0xFFFFFFFF;
    }
    const clamped: u32 = if (dict_size < DICT_SIZE_MIN) DICT_SIZE_MIN else dict_size;
    return (clamped + 15) & ~@as(u32, 15);
}

/// Calculates the memory usage in KiB required for `Lzma2Reader` decompression.
pub fn lzma2GetMemoryUsage(dict_size: u32): u32 {
    return 40 + (LZMA2_COMPRESSED_SIZE_MAX / 1024) + (lzma2NormalizeDictSize(dict_size) / 1024);
}

/// Calculates the memory usage in KiB required for `Lzma2Stream` (without 64 KiB RC buffer).
pub fn lzma2GetStreamMemoryUsage(dict_size: u32): u32 {
    return 40 + (lzma2NormalizeDictSize(dict_size) / 1024);
}

/// Decodes an LZMA2 properties byte (enforcing `lc + lp <= 4` and `pb <= 4`) into `LzmaProps`.
pub fn decodeLzma2Props(props_byte: u8): !LzmaProps {
    return LzmaProps.fromByte(props_byte);
}

/// Classification of an LZMA2 chunk control byte.
pub enum Lzma2ChunkType: u8 {
    End = 0,
    UncompressedResetDict = 1,
    Uncompressed = 2,
    Lzma = 3,
    LzmaResetState = 4,
    LzmaResetStateProps = 5,
    LzmaResetAll = 6,

    /// Classifies a raw LZMA2 control byte (`0x00..=0xFF`).
    /// Rejects reserved control bytes (`0x03..=0x7F`).
    pub static fn fromControl(control: u8): !Lzma2ChunkType {
        if (control == LZMA2_CONTROL_END) {
            return Lzma2ChunkType.End;
        }
        if (control == LZMA2_CONTROL_UNCOMP_RESET) {
            return Lzma2ChunkType.UncompressedResetDict;
        }
        if (control == LZMA2_CONTROL_UNCOMP) {
            return Lzma2ChunkType.Uncompressed;
        }
        if (control < LZMA2_CONTROL_LZMA_MIN) {
            return LzmaErrorSet.InvalidHeader;
        }
        if (control >= LZMA2_CONTROL_LZMA_RESET_ALL) {
            return Lzma2ChunkType.LzmaResetAll;
        }
        if (control >= LZMA2_CONTROL_LZMA_RESET_PROPS) {
            return Lzma2ChunkType.LzmaResetStateProps;
        }
        if (control >= LZMA2_CONTROL_LZMA_RESET_STATE) {
            return Lzma2ChunkType.LzmaResetState;
        }
        return Lzma2ChunkType.Lzma;
    }

    /// Returns `true` for the `0x00` end-of-stream marker.
    pub fn isEnd(): bool {
        return _ == Lzma2ChunkType.End;
    }

    /// Returns `true` for uncompressed chunks (`0x01` or `0x02`).
    pub fn isUncompressed(): bool {
        return _ == Lzma2ChunkType.UncompressedResetDict or _ == Lzma2ChunkType.Uncompressed;
    }

    /// Returns `true` for LZMA-compressed chunks (`0x80..=0xFF`).
    pub fn isLzma(): bool {
        return switch (_) {
            Lzma2ChunkType.Lzma,
            Lzma2ChunkType.LzmaResetState,
            Lzma2ChunkType.LzmaResetStateProps,
            Lzma2ChunkType.LzmaResetAll => true,
            else => false,
        };
    }

    /// Returns `true` if this chunk resets the sliding-window dictionary (`0x01` or `0xE0..=0xFF`).
    pub fn resetsDict(): bool {
        return _ == Lzma2ChunkType.UncompressedResetDict or _ == Lzma2ChunkType.LzmaResetAll;
    }

    /// Returns `true` if this chunk resets the LZMA probability state (`0xA0..=0xFF`).
    pub fn resetsState(): bool {
        return switch (_) {
            Lzma2ChunkType.LzmaResetState,
            Lzma2ChunkType.LzmaResetStateProps,
            Lzma2ChunkType.LzmaResetAll => true,
            else => false,
        };
    }

    /// Returns `true` if this chunk carries a new LZMA properties byte (`0xC0..=0xFF`).
    pub fn resetsProps(): bool {
        return _ == Lzma2ChunkType.LzmaResetStateProps or _ == Lzma2ChunkType.LzmaResetAll;
    }

    /// Returns `true` if a parallel worker may begin decoding independently at this chunk.
    pub fn isIndependentStart(): bool {
        return _.resetsDict();
    }

    /// Returns the encoded header length in bytes (including the control byte).
    pub fn headerSize(): usize {
        return switch (_) {
            Lzma2ChunkType.End => 1,
            Lzma2ChunkType.UncompressedResetDict, Lzma2ChunkType.Uncompressed => 3,
            Lzma2ChunkType.Lzma, Lzma2ChunkType.LzmaResetState => 5,
            Lzma2ChunkType.LzmaResetStateProps, Lzma2ChunkType.LzmaResetAll => 6,
        };
    }
}

/// Parsed LZMA2 chunk header.
pub struct Lzma2ChunkHeader {
    pub control: u8,
    pub chunk_type: Lzma2ChunkType,
    pub uncompressed_size: usize,
    pub compressed_size: usize,
    pub props_byte: u8?,
    pub header_size: usize,

    /// Parses an LZMA2 chunk header starting at `input[0]`.
    pub static fn parse(input: []const u8): !Lzma2ChunkHeader {
        if (input.len == 0) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const control = input[0];
        const ctype = try Lzma2ChunkType.fromControl(control);
        const hdr_len = ctype.headerSize();
        if (input.len < hdr_len) {
            return LzmaErrorSet.UnexpectedEof;
        }

        if (ctype.isEnd()) {
            return Lzma2ChunkHeader {
                control: control,
                chunk_type: ctype,
                uncompressed_size: 0,
                compressed_size: 0,
                props_byte: null,
                header_size: 1,
            };
        }

        if (ctype.isUncompressed()) {
            let raw_len: u16 = 0;
            if (v := readU16BE(input, 1)) {
                raw_len = v;
            } else {
                return LzmaErrorSet.UnexpectedEof;
            }
            const uncomp: usize = (raw_len as usize) + 1;
            return Lzma2ChunkHeader {
                control: control,
                chunk_type: ctype,
                uncompressed_size: uncomp,
                compressed_size: uncomp,
                props_byte: null,
                header_size: 3,
            };
        }

        // LZMA compressed chunk (control >= 0x80).
        let uncomp_low: u16 = 0;
        if (u := readU16BE(input, 1)) {
            uncomp_low = u;
        } else {
            return LzmaErrorSet.UnexpectedEof;
        }
        let comp_raw: u16 = 0;
        if (c := readU16BE(input, 3)) {
            comp_raw = c;
        } else {
            return LzmaErrorSet.UnexpectedEof;
        }

        const uncomp_hi: usize = ((control & 0x1F) as usize) << 16;
        const uncomp_size: usize = uncomp_hi + (uncomp_low as usize) + 1;
        const comp_size: usize = (comp_raw as usize) + 1;

        let prop_opt: u8? = null;
        if (ctype.resetsProps()) {
            const p = input[5];
            * = try decodeLzma2Props(p);
            prop_opt = p;
        }

        if (comp_size < RC_INIT_SIZE) {
            return LzmaErrorSet.CorruptInput;
        }

        return Lzma2ChunkHeader {
            control: control,
            chunk_type: ctype,
            uncompressed_size: uncomp_size,
            compressed_size: comp_size,
            props_byte: prop_opt,
            header_size: hdr_len,
        };
    }

    /// Returns the number of payload bytes immediately following this header.
    pub fn payloadSize(): usize {
        if (_.chunk_type.isEnd()) return 0;
        if (_.chunk_type.isUncompressed()) return _.uncompressed_size;
        return _.compressed_size;
    }

    /// Returns total encoded bytes of this chunk (header + payload).
    pub fn totalChunkBytes(): usize {
        return _.header_size + _.payloadSize();
    }

    /// Returns `true` if this is the end-of-stream marker (`0x00`).
    pub fn isEnd(): bool {
        return _.chunk_type.isEnd();
    }

    /// Returns `true` if this is an LZMA-compressed chunk.
    pub fn isLzma(): bool {
        return _.chunk_type.isLzma();
    }

    /// Returns `true` if this is an uncompressed chunk.
    pub fn isUncompressed(): bool {
        return _.chunk_type.isUncompressed();
    }

    /// Returns `true` if this chunk can start an independent parallel decoding block.
    pub fn isIndependentStart(): bool {
        return _.chunk_type.isIndependentStart();
    }
}

/// Summary record for a single chunk discovered by scanning an LZMA2 stream.
pub struct Lzma2ChunkSummary {
    pub offset: usize,
    pub header: Lzma2ChunkHeader,
}

/// Scans an entire LZMA2 byte stream and returns metadata for every chunk (including End).
pub fn scanLzma2ChunksAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]Lzma2ChunkSummary {
    let list: std.ArrayList(Lzma2ChunkSummary) = .empty;
    errdefer list.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        const hdr = try Lzma2ChunkHeader.parse(input[pos..]);
        const total_bytes = hdr.totalChunkBytes();
        if (pos + total_bytes > input.len) {
            return LzmaErrorSet.UnexpectedEof;
        }
        list.append(allocator, Lzma2ChunkSummary {
            offset: pos,
            header: hdr,
        }) catch return LzmaErrorSet.OutOfMemory;
        pos += total_bytes;
        if (hdr.isEnd()) {
            break;
        }
    }
    return list.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
}

/// Counts the number of independent parallelizable blocks in an LZMA2 stream.
pub fn countLzma2IndependentBlocks(input: []const u8): !usize {
    let pos: usize = 0;
    let blocks: usize = 0;
    let seen_any: bool = false;
    while (pos < input.len) {
        const hdr = try Lzma2ChunkHeader.parse(input[pos..]);
        const total_bytes = hdr.totalChunkBytes();
        if (pos + total_bytes > input.len) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (hdr.isEnd()) {
            break;
        }
        if (!seen_any or hdr.isIndependentStart()) {
            blocks += 1;
            seen_any = true;
        }
        pos += total_bytes;
    }
    return blocks;
}

/// Computes the exact total uncompressed byte count of an LZMA2 stream from chunk headers.
pub fn computeLzma2UncompressedSize(input: []const u8): !u64 {
    let pos: usize = 0;
    let total: u64 = 0;
    while (pos < input.len) {
        const hdr = try Lzma2ChunkHeader.parse(input[pos..]);
        const total_bytes = hdr.totalChunkBytes();
        if (pos + total_bytes > input.len) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (hdr.isEnd()) {
            return total;
        }
        total += hdr.uncompressed_size as u64;
        pos += total_bytes;
    }
    return LzmaErrorSet.UnexpectedEof;
}

/// Result returned when decoding a single LZMA2 chunk via `Lzma2Decoder.decodeChunk`.
pub struct Lzma2ChunkDecodeResult {
    pub chunk_type: Lzma2ChunkType,
    pub bytes_consumed: usize,
    pub bytes_produced: usize,
    pub end_reached: bool,
}

/// Diagnostic snapshot of an `Lzma2Decoder` or `Lzma2Reader`.
pub struct Lzma2DecoderStats {
    pub dict_size: usize,
    pub total_in: u64,
    pub total_out: u64,
    pub chunks_decoded: u64,
    pub uncompressed_chunks: u64,
    pub lzma_chunks: u64,
    pub need_dict_reset: bool,
    pub need_props: bool,
    pub end_reached: bool,
}

/// Low-level stateful LZMA2 chunk decoder.
///
/// Maintains the persistent sliding-window dictionary and LZMA probability model across
/// consecutive LZMA2 chunks, handling dictionary resets, state resets, and property updates.
pub struct Lzma2Decoder {
    pub allocator: std.mem.Allocator,
    pub lz: LzDecoder,
    pub lzma: LzmaDecoder?,
    pub need_dict_reset: bool,
    pub need_props: bool,
    pub end_reached: bool,
    pub chunks_decoded: u64,
    pub uncompressed_chunks: u64,
    pub lzma_chunks: u64,
    pub total_in: u64,
    pub total_out: u64,

    /// Creates a new `Lzma2Decoder` with `dict_size` and optional `preset_dict`.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: u32,
        preset_dict: ([]const u8)?,
    ): !Lzma2Decoder {
        const norm_dict = lzma2NormalizeDictSize(dict_size);
        let has_preset: bool = false;
        if (p := preset_dict) {
            has_preset = p.len > 0;
        }
        const lz = try LzDecoder.init(allocator, norm_dict as usize, preset_dict);
        return Lzma2Decoder {
            allocator: allocator,
            lz: lz,
            lzma: null,
            need_dict_reset: !has_preset,
            need_props: true,
            end_reached: false,
            chunks_decoded: 0,
            uncompressed_chunks: 0,
            lzma_chunks: 0,
            total_in: 0,
            total_out: 0,
        };
    }

    /// Creates a new `Lzma2Decoder`, enforcing `mem_limit_kb` before allocating.
    pub static fn initMemLimit(
        allocator: std.mem.Allocator,
        dict_size: u32,
        mem_limit_kb: u32,
        preset_dict: ([]const u8)?,
    ): !Lzma2Decoder {
        if (mem_limit_kb < lzma2GetMemoryUsage(dict_size)) {
            return LzmaErrorSet.OutOfMemory;
        }
        return Lzma2Decoder.init(allocator, dict_size, preset_dict);
    }

    /// Releases the sliding-window dictionary and active LZMA probability model.
    pub fn deinit(*_) {
        if (_.lzma != null) {
            _.lzma.?.deinit();
            _.lzma = null;
        }
        _.lz.deinit();
    }

    /// Resets the decoder to its initial state (clearing dictionary and properties).
    pub fn reset(*_) {
        _.lz.reset();
        if (_.lzma != null) {
            _.lzma.?.deinit();
            _.lzma = null;
        }
        _.need_dict_reset = true;
        _.need_props = true;
        _.end_reached = false;
    }

    /// Returns a diagnostic snapshot of the decoder.
    pub fn stats(): Lzma2DecoderStats {
        return Lzma2DecoderStats {
            dict_size: _.lz.getDictSize(),
            total_in: _.total_in,
            total_out: _.total_out,
            chunks_decoded: _.chunks_decoded,
            uncompressed_chunks: _.uncompressed_chunks,
            lzma_chunks: _.lzma_chunks,
            need_dict_reset: _.need_dict_reset,
            need_props: _.need_props,
            end_reached: _.end_reached,
        };
    }

    /// Applies chunk header state transitions (dictionary reset, props decode, state reset).
    pub fn applyChunkHeader(*_, hdr: Lzma2ChunkHeader): !void {
        if (hdr.isEnd()) {
            _.end_reached = true;
            return;
        }

        if (hdr.chunk_type.resetsDict()) {
            _.need_props = true;
            _.need_dict_reset = false;
            _.lz.reset();
        } else if (_.need_dict_reset) {
            return LzmaErrorSet.CorruptInput;
        }

        if (hdr.isLzma()) {
            if (!hdr.chunk_type.resetsProps() and _.need_props) {
                return LzmaErrorSet.CorruptInput;
            }
            if (hdr.chunk_type.resetsProps()) {
                const props_byte = hdr.props_byte.?;
                const props = try decodeLzma2Props(props_byte);
                if (_.lzma != null) {
                    _.lzma.?.deinit();
                    _.lzma = null;
                }
                _.lzma = try LzmaDecoder.initFromProps(_.allocator, props);
                _.need_props = false;
            } else if (hdr.chunk_type.resetsState()) {
                if (_.lzma != null) {
                    _.lzma.?.reset();
                } else {
                    return LzmaErrorSet.CorruptInput;
                }
            }
        }
    }

    /// Decodes one complete LZMA2 chunk from `input` and appends its output to `out_list`.
    pub fn decodeChunk(
        *_,
        input: []const u8,
        out_list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
    ): !Lzma2ChunkDecodeResult {
        if (_.end_reached) {
            return Lzma2ChunkDecodeResult {
                chunk_type: Lzma2ChunkType.End,
                bytes_consumed: 0,
                bytes_produced: 0,
                end_reached: true,
            };
        }

        try _.lz.ensureCapacity();
        const hdr = try Lzma2ChunkHeader.parse(input);
        const total_chunk = hdr.totalChunkBytes();
        if (input.len < total_chunk) {
            return LzmaErrorSet.UnexpectedEof;
        }

        try _.applyChunkHeader(hdr);
        if (hdr.isEnd()) {
            _.total_in += 1;
            return Lzma2ChunkDecodeResult {
                chunk_type: Lzma2ChunkType.End,
                bytes_consumed: 1,
                bytes_produced: 0,
                end_reached: true,
            };
        }

        const payload = input[hdr.header_size..total_chunk];
        let produced: usize = 0;

        if (hdr.isUncompressed()) {
            let off: usize = 0;
            while (off < payload.len) {
                const copied = try _.lz.copyUncompressedSlice(payload[off..]);
                if (copied == 0) {
                    return LzmaErrorSet.InvalidData;
                }
                off += copied;
                const flushed = try _.lz.flushToList(out_list, list_alloc);
                produced += flushed;
            }
            _.uncompressed_chunks += 1;
        } else {
            let rc = try RangeDecoder.init(payload);
            let rem: usize = hdr.uncompressed_size;
            while (rem > 0) {
                const avail = _.lz.availableSpace();
                const step: usize = if (rem < avail) rem else avail;
                try _.lz.setLimit(step);
                if (_.lzma == null) {
                    return LzmaErrorSet.CorruptInput;
                }
                try _.lzma.?.decode(&_.lz, &rc);
                const flushed = try _.lz.flushToList(out_list, list_alloc);
                produced += flushed;
                rem -= flushed;
            }
            if (!rc.isFinishedOk() or rc.remaining() != 0 or _.lz.hasPending()) {
                return LzmaErrorSet.CorruptInput;
            }
            _.lzma_chunks += 1;
        }

        _.chunks_decoded += 1;
        _.total_in += total_chunk as u64;
        _.total_out += produced as u64;

        return Lzma2ChunkDecodeResult {
            chunk_type: hdr.chunk_type,
            bytes_consumed: total_chunk,
            bytes_produced: produced,
            end_reached: false,
        };
    }

    /// Decodes all remaining chunks from `input` into a newly allocated owned slice.
    pub fn decodeAllAlloc(*_, allocator: std.mem.Allocator, input: []const u8): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let pos: usize = 0;
        while (!_.end_reached) {
            const res = try _.decodeChunk(input[pos..], &out, allocator);
            pos += res.bytes_consumed;
            if (res.end_reached) {
                break;
            }
        }
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }
}

/// Streaming single-threaded LZMA2 decompressor (`lzma_rust2::Lzma2Reader`).
///
/// Supports arbitrary caller-sized `read()` calls across chunk boundaries,
/// uncompressed chunks, LZMA chunks, dictionary/state/property resets, and
/// preset dictionaries.
pub struct Lzma2Reader {
    pub allocator: std.mem.Allocator,
    pub input: []const u8,
    pub in_pos: usize,
    pub lz: LzDecoder,
    pub rc: RangeDecoder,
    pub has_rc: bool,
    pub lzma: LzmaDecoder?,
    pub uncompressed_size: usize,
    pub is_lzma_chunk: bool,
    pub need_dict_reset: bool,
    pub need_props: bool,
    pub end_reached: bool,
    pub chunks_decoded: u64,
    pub uncompressed_chunks: u64,
    pub lzma_chunks: u64,
    pub total_out: u64,

    /// Creates a new `Lzma2Reader` over `input` with dictionary size `dict_size` and optional `preset_dict`.
    pub static fn init(
        allocator: std.mem.Allocator,
        input: []const u8,
        dict_size: u32,
        preset_dict: ([]const u8)?,
    ): !Lzma2Reader {
        const norm_dict = lzma2NormalizeDictSize(dict_size);
        let has_preset: bool = false;
        if (p := preset_dict) {
            has_preset = p.len > 0;
        }
        const lz = try LzDecoder.init(allocator, norm_dict as usize, preset_dict);
        const dummy_rc = RangeDecoder {
            buf: input[0..0],
            pos: 0,
            end: 0,
            range: 0xFFFFFFFF,
            code: 0,
        };
        return Lzma2Reader {
            allocator: allocator,
            input: input,
            in_pos: 0,
            lz: lz,
            rc: dummy_rc,
            has_rc: false,
            lzma: null,
            uncompressed_size: 0,
            is_lzma_chunk: false,
            need_dict_reset: !has_preset,
            need_props: true,
            end_reached: false,
            chunks_decoded: 0,
            uncompressed_chunks: 0,
            lzma_chunks: 0,
            total_out: 0,
        };
    }

    /// Creates a new `Lzma2Reader` with a memory limit in KiB.
    pub static fn initMemLimit(
        allocator: std.mem.Allocator,
        input: []const u8,
        dict_size: u32,
        mem_limit_kb: u32,
        preset_dict: ([]const u8)?,
    ): !Lzma2Reader {
        if (mem_limit_kb < lzma2GetMemoryUsage(dict_size)) {
            return LzmaErrorSet.OutOfMemory;
        }
        return Lzma2Reader.init(allocator, input, dict_size, preset_dict);
    }

    /// Creates a new `Lzma2Reader` from a 1-byte LZMA2 dictionary size property (`0..=40`).
    pub static fn initWithDictProp(
        allocator: std.mem.Allocator,
        input: []const u8,
        dict_prop: u8,
        preset_dict: ([]const u8)?,
    ): !Lzma2Reader {
        const dict_size = try decodeLzma2DictSize(dict_prop);
        return Lzma2Reader.init(allocator, input, dict_size, preset_dict);
    }

    /// Releases the sliding-window dictionary and LZMA probability model.
    pub fn deinit(*_) {
        if (_.lzma != null) {
            _.lzma.?.deinit();
            _.lzma = null;
        }
        _.lz.deinit();
    }

    /// Returns `true` if the `0x00` end-of-stream marker has been reached.
    pub fn isEndReached(): bool {
        return _.end_reached;
    }

    /// Returns the total compressed input bytes consumed so far.
    pub fn totalIn(): u64 {
        return _.in_pos as u64;
    }

    /// Returns the total uncompressed output bytes produced so far.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Returns the byte offset consumed from `input`.
    pub fn bytesConsumed(): usize {
        return _.in_pos;
    }

    /// Returns the remaining unconsumed slice of `input`.
    pub fn unusedInput(): []const u8 {
        if (_.in_pos >= _.input.len) {
            return _.input[_.input.len.._.input.len];
        }
        return _.input[_.in_pos.._.input.len];
    }

    /// Returns the number of completed LZMA2 chunks decoded so far.
    pub fn chunksDecoded(): u64 {
        return _.chunks_decoded;
    }

    /// Returns a diagnostic snapshot of this reader.
    pub fn stats(): Lzma2DecoderStats {
        return Lzma2DecoderStats {
            dict_size: _.lz.getDictSize(),
            total_in: _.in_pos as u64,
            total_out: _.total_out,
            chunks_decoded: _.chunks_decoded,
            uncompressed_chunks: _.uncompressed_chunks,
            lzma_chunks: _.lzma_chunks,
            need_dict_reset: _.need_dict_reset,
            need_props: _.need_props,
            end_reached: _.end_reached,
        };
    }

    /// Parses the next LZMA2 chunk header from `input[in_pos..]` and prepares the chunk state.
    fn decodeChunkHeader(*_): !void {
        if (_.in_pos >= _.input.len) {
            return LzmaErrorSet.UnexpectedEof;
        }

        const hdr = try Lzma2ChunkHeader.parse(_.input[_.in_pos..]);
        _.in_pos += hdr.header_size;

        if (hdr.isEnd()) {
            _.end_reached = true;
            return;
        }

        if (hdr.chunk_type.resetsDict()) {
            _.need_props = true;
            _.need_dict_reset = false;
            _.lz.reset();
        } else if (_.need_dict_reset) {
            return LzmaErrorSet.CorruptInput;
        }

        if (hdr.isLzma()) {
            if (!hdr.chunk_type.resetsProps() and _.need_props) {
                return LzmaErrorSet.CorruptInput;
            }
            _.is_lzma_chunk = true;
            _.uncompressed_size = hdr.uncompressed_size;

            if (hdr.chunk_type.resetsProps()) {
                const p = hdr.props_byte.?;
                const props = try decodeLzma2Props(p);
                if (_.lzma != null) {
                    _.lzma.?.deinit();
                    _.lzma = null;
                }
                _.lzma = try LzmaDecoder.initFromProps(_.allocator, props);
                _.need_props = false;
            } else if (hdr.chunk_type.resetsState()) {
                if (_.lzma != null) {
                    _.lzma.?.reset();
                } else {
                    return LzmaErrorSet.CorruptInput;
                }
            }

            if (_.in_pos + hdr.compressed_size > _.input.len) {
                return LzmaErrorSet.UnexpectedEof;
            }
            const chunk_slice = _.input[_.in_pos.._.in_pos + hdr.compressed_size];
            _.in_pos += hdr.compressed_size;
            _.rc = try RangeDecoder.init(chunk_slice);
            _.has_rc = true;
        } else {
            _.is_lzma_chunk = false;
            _.has_rc = false;
            _.uncompressed_size = hdr.uncompressed_size;
            if (_.in_pos + hdr.uncompressed_size > _.input.len) {
                return LzmaErrorSet.UnexpectedEof;
            }
        }
    }

    /// Decompresses up to `buf.len` bytes into `buf` and returns the number of bytes written.
    /// Returns `0` when the LZMA2 end-of-stream marker (`0x00`) has been reached.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) {
            return 0;
        }
        if (_.end_reached) {
            return 0;
        }

        try _.lz.ensureCapacity();

        let size: usize = 0;
        let len: usize = buf.len;
        let off: usize = 0;

        while (len > 0) {
            if (_.uncompressed_size == 0) {
                try _.decodeChunkHeader();
                if (_.end_reached) {
                    return size;
                }
            }

            const copy_size_max: usize = if (_.uncompressed_size < len) _.uncompressed_size else len;

            if (!_.is_lzma_chunk) {
                const avail_in = _.input.len - _.in_pos;
                if (avail_in < copy_size_max) {
                    return LzmaErrorSet.UnexpectedEof;
                }
                const copied_in = try _.lz.copyUncompressed(_.input[_.in_pos..], copy_size_max);
                _.in_pos += copied_in;
            } else {
                try _.lz.setLimit(copy_size_max);
                if (_.lzma == null) {
                    return LzmaErrorSet.CorruptInput;
                }
                try _.lzma.?.decode(&_.lz, &_.rc);
            }

            const copied_size = try _.lz.flush(buf, off);
            off += copied_size;
            len -= copied_size;
            size += copied_size;
            _.total_out += copied_size as u64;
            if (_.uncompressed_size >= copied_size) {
                _.uncompressed_size -= copied_size;
            } else {
                _.uncompressed_size = 0;
            }

            if (_.uncompressed_size == 0) {
                if (_.is_lzma_chunk) {
                    if (!_.has_rc or !_.rc.isFinishedOk() or _.rc.remaining() != 0 or _.lz.hasPending()) {
                        return LzmaErrorSet.CorruptInput;
                    }
                    _.lzma_chunks += 1;
                } else {
                    _.uncompressed_chunks += 1;
                }
                _.chunks_decoded += 1;
            }
        }

        return size;
    }

    /// Reads exactly `buf.len` decompressed bytes, returning `UnexpectedEof` if the stream ends early.
    pub fn readExact(*_, buf: []u8): !void {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) {
                return LzmaErrorSet.UnexpectedEof;
            }
            filled += n;
        }
    }

    /// Decompresses all remaining bytes into `list` using `list_alloc` and returns bytes appended.
    pub fn readToList(
        *_,
        list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
    ): !usize {
        let scratch: [4096]u8 = [0; 4096];
        let total_read: usize = 0;
        while (true) {
            const n = try _.read(scratch[0..]);
            if (n == 0) break;
            list.appendSlice(list_alloc, scratch[0..n]) catch return LzmaErrorSet.OutOfMemory;
            total_read += n;
        }
        return total_read;
    }

    /// Decompresses all remaining bytes into a newly allocated owned slice.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        * = try _.readToList(&out, allocator);
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }
}

/// Internal state machine phase for `Lzma2Stream`.
pub enum Lzma2StreamPhase: u8 {
    ChunkHeader = 0,
    ChunkPayload = 1,
    DrainOutput = 2,
    Finished = 3,
    Failed = 4,
}

/// Sans-I/O incremental LZMA2 stream decoder (`lzma_rust2::Lzma2Stream`).
///
/// Accepts arbitrarily chunked input slices via `process(input, output, action)`,
/// decodes complete chunks as their payloads arrive, and drains decompressed output
/// into caller-sized buffers without requiring an upfront full-stream buffer.
pub struct Lzma2Stream {
    pub allocator: std.mem.Allocator,
    pub phase: Lzma2StreamPhase,
    pub decoder: Lzma2Decoder,
    pub mem_limit_kb: u32,
    pub mem_need_kb: u32,
    pub accum: std.ArrayList(u8),
    pub header_needed: usize,
    pub current_header: Lzma2ChunkHeader?,
    pub pending_out: std.ArrayList(u8),
    pub pending_pos: usize,
    pub total_in: u64,
    pub total_out: u64,

    /// Creates a new sans-I/O `Lzma2Stream` with `dict_size` and no memory limit.
    pub static fn init(allocator: std.mem.Allocator, dict_size: u32): !Lzma2Stream {
        return Lzma2Stream.initMemLimit(allocator, dict_size, 0xFFFFFFFF);
    }

    /// Creates a new sans-I/O `Lzma2Stream` with `dict_size` and memory limit `mem_limit_kb`.
    pub static fn initMemLimit(
        allocator: std.mem.Allocator,
        dict_size: u32,
        mem_limit_kb: u32,
    ): !Lzma2Stream {
        const mem_need = lzma2GetStreamMemoryUsage(dict_size);
        const dec_state = try Lzma2Decoder.init(allocator, dict_size, null);
        return Lzma2Stream {
            allocator: allocator,
            phase: Lzma2StreamPhase.ChunkHeader,
            decoder: dec_state,
            mem_limit_kb: mem_limit_kb,
            mem_need_kb: mem_need,
            accum: .empty,
            header_needed: 1,
            current_header: null,
            pending_out: .empty,
            pending_pos: 0,
            total_in: 0,
            total_out: 0,
        };
    }

    /// Releases the decoder, staging buffer, and pending output buffer.
    pub fn deinit(*_) {
        _.decoder.deinit();
        _.accum.deinit(_.allocator);
        _.pending_out.deinit(_.allocator);
    }

    /// Returns `true` when the LZMA2 stream has finished and all output has been drained.
    pub fn isFinished(): bool {
        return _.phase == Lzma2StreamPhase.Finished;
    }

    /// Returns `true` if decoded output bytes are waiting to be drained.
    pub fn hasOutput(): bool {
        return _.pending_pos < _.pending_out.items.len;
    }

    /// Returns total input bytes consumed across all `process()` calls.
    pub fn totalIn(): u64 {
        return _.total_in;
    }

    /// Returns total output bytes produced across all `process()` calls.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Returns the required decoder memory in KiB.
    pub fn memoryUsage(): u32 {
        return _.mem_need_kb;
    }

    /// Returns the current memory limit in KiB.
    pub fn memLimit(): u32 {
        return _.mem_limit_kb;
    }

    /// Updates the memory limit in KiB (allows retrying after a limit error).
    pub fn setMemLimit(*_, limit_kb: u32) {
        _.mem_limit_kb = limit_kb;
    }

    /// Drains staged output bytes into `output[out_pos..]`.
    fn drainPending(*_, output: []u8, out_pos: *usize): bool {
        const rem = _.pending_out.items.len - _.pending_pos;
        const space = output.len - out_pos.*;
        const take: usize = if (rem < space) rem else space;
        if (take > 0) {
            @memcpy(output[out_pos.*..out_pos.* + take], _.pending_out.items[_.pending_pos.._.pending_pos + take]);
            _.pending_pos += take;
            out_pos.* += take;
            _.total_out += take as u64;
        }
        if (_.pending_pos >= _.pending_out.items.len) {
            _.pending_out.clearRetainingCapacity();
            _.pending_pos = 0;
            return true;
        }
        return false;
    }

    /// Processes available LZMA2 input bytes into `output`.
    pub fn process(
        *_,
        input: []const u8,
        output: []u8,
        action: LzmaAction,
    ): !LzmaStreamResult {
        if (_.phase == Lzma2StreamPhase.Failed) {
            return LzmaErrorSet.InvalidData;
        }
        if (_.mem_limit_kb < _.mem_need_kb) {
            return LzmaErrorSet.OutOfMemory;
        }

        let in_pos: usize = 0;
        let out_pos: usize = 0;

        while (true) {
            if (_.phase == Lzma2StreamPhase.Finished) {
                return LzmaStreamResult.streamEnd(in_pos, out_pos);
            }

            if (_.phase == Lzma2StreamPhase.DrainOutput) {
                if (out_pos >= output.len) {
                    return LzmaStreamResult.ok(in_pos, out_pos);
                }
                const drained = _.drainPending(output, &out_pos);
                if (!drained) {
                    return LzmaStreamResult.ok(in_pos, out_pos);
                }
                if (_.decoder.end_reached) {
                    _.phase = Lzma2StreamPhase.Finished;
                    return LzmaStreamResult.streamEnd(in_pos, out_pos);
                }
                _.phase = Lzma2StreamPhase.ChunkHeader;
                _.accum.clearRetainingCapacity();
                _.header_needed = 1;
                _.current_header = null;
                continue;
            }

            if (_.phase == Lzma2StreamPhase.ChunkHeader) {
                while (_.accum.items.len < _.header_needed) {
                    if (in_pos >= input.len) {
                        if (action == LzmaAction.Finish) {
                            _.phase = Lzma2StreamPhase.Failed;
                            return LzmaErrorSet.UnexpectedEof;
                        }
                        return LzmaStreamResult.ok(in_pos, out_pos);
                    }
                    const need = _.header_needed - _.accum.items.len;
                    const avail = input.len - in_pos;
                    const take: usize = if (need < avail) need else avail;
                    _.accum.appendSlice(_.allocator, input[in_pos..in_pos + take]) catch return LzmaErrorSet.OutOfMemory;
                    in_pos += take;
                    _.total_in += take as u64;
                }

                const control = _.accum.items[0];
                const ctype = Lzma2ChunkType.fromControl(control) catch |e| {
                    _.phase = Lzma2StreamPhase.Failed;
                    return e;
                };
                const full_hdr_len = ctype.headerSize();
                if (_.accum.items.len < full_hdr_len) {
                    _.header_needed = full_hdr_len;
                    continue;
                }

                const hdr = Lzma2ChunkHeader.parse(_.accum.items) catch |e| {
                    _.phase = Lzma2StreamPhase.Failed;
                    return e;
                };

                if (hdr.isEnd()) {
                    _.decoder.end_reached = true;
                    _.phase = Lzma2StreamPhase.Finished;
                    return LzmaStreamResult.streamEnd(in_pos, out_pos);
                }

                _.current_header = hdr;
                _.phase = Lzma2StreamPhase.ChunkPayload;
                continue;
            }

            if (_.phase == Lzma2StreamPhase.ChunkPayload) {
                const hdr = _.current_header.?;
                const target_len = hdr.totalChunkBytes();
                while (_.accum.items.len < target_len) {
                    if (in_pos >= input.len) {
                        if (action == LzmaAction.Finish) {
                            _.phase = Lzma2StreamPhase.Failed;
                            return LzmaErrorSet.UnexpectedEof;
                        }
                        return LzmaStreamResult.ok(in_pos, out_pos);
                    }
                    const need = target_len - _.accum.items.len;
                    const avail = input.len - in_pos;
                    const take: usize = if (need < avail) need else avail;
                    _.accum.appendSlice(_.allocator, input[in_pos..in_pos + take]) catch return LzmaErrorSet.OutOfMemory;
                    in_pos += take;
                    _.total_in += take as u64;
                }

                * = _.decoder.decodeChunk(_.accum.items, &_.pending_out, _.allocator) catch |e| {
                    _.phase = Lzma2StreamPhase.Failed;
                    return e;
                };
                _.accum.clearRetainingCapacity();
                _.phase = Lzma2StreamPhase.DrainOutput;
                continue;
            }
        }
    }
}

/// An independent LZMA2 work unit partitioned at dictionary-reset chunk boundaries.
/// Each work unit is a self-contained, `0x00`-terminated LZMA2 sub-stream that can be
/// decoded independently by an `Lzma2Reader`.
pub struct Lzma2WorkUnit {
    pub sequence_id: u64,
    pub data: []u8,
    pub uncompressed_hint: usize,
    pub chunk_count: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { allocator.free(_.data); }
            _.data = _.data[0..0];
        }
    }
}

/// Decoded output of a single independent LZMA2 work unit.
pub struct Lzma2BlockResult {
    pub sequence_id: u64,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { allocator.free(_.data); }
            _.data = _.data[0..0];
        }
    }
}

/// Splits an LZMA2 stream into independent, `0x00`-terminated `Lzma2WorkUnit`s at
/// dictionary-reset boundaries (`control == 0x01` or `control >= 0xE0`), matching
/// `Lzma2ReaderMt::read_and_dispatch_chunk` in `src/lzma2_reader_mt.rs`.
pub fn splitLzma2WorkUnitsAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
): ![]Lzma2WorkUnit {
    let units: std.ArrayList(Lzma2WorkUnit) = .empty;
    errdefer {
        let ui: usize = 0;
        while (ui < units.items.len) {
            if (units.items[ui].data.len > 0) {
                unsafe { allocator.free(units.items[ui].data); }
            }
            ui += 1;
        }
        units.deinit(allocator);
    }

    let current = OwnedBytes.init(allocator);

    let seq: u64 = 0;
    let cur_uncomp: usize = 0;
    let cur_chunks: usize = 0;
    let pos: usize = 0;

    while (pos < input.len) {
        const hdr = try Lzma2ChunkHeader.parse(input[pos..]);
        const total_chunk = hdr.totalChunkBytes();
        if (pos + total_chunk > input.len) {
            return LzmaErrorSet.UnexpectedEof;
        }

        if (hdr.isEnd()) {
            if (current.items.len > 0) {
                current.appendByte(LZMA2_CONTROL_END) catch return LzmaErrorSet.OutOfMemory;
                const owned = current.toOwnedSlice() catch return LzmaErrorSet.OutOfMemory;
                units.append(allocator, Lzma2WorkUnit {
                    sequence_id: seq,
                    data: owned,
                    uncompressed_hint: cur_uncomp,
                    chunk_count: cur_chunks,
                }) catch return LzmaErrorSet.OutOfMemory;
                seq += 1;
                cur_uncomp = 0;
                cur_chunks = 0;
            }
            break;
        }

        if (hdr.isIndependentStart() and current.items.len > 0) {
            current.appendByte(LZMA2_CONTROL_END) catch return LzmaErrorSet.OutOfMemory;
            const owned = current.toOwnedSlice() catch return LzmaErrorSet.OutOfMemory;
            units.append(allocator, Lzma2WorkUnit {
                sequence_id: seq,
                data: owned,
                uncompressed_hint: cur_uncomp,
                chunk_count: cur_chunks,
            }) catch return LzmaErrorSet.OutOfMemory;
            seq += 1;
            cur_uncomp = 0;
            cur_chunks = 0;
        }

        current.appendSlice(input[pos..pos + total_chunk]) catch return LzmaErrorSet.OutOfMemory;
        cur_uncomp += hdr.uncompressed_size;
        cur_chunks += 1;
        pos += total_chunk;
    }

    if (current.items.len > 0) {
        current.appendByte(LZMA2_CONTROL_END) catch return LzmaErrorSet.OutOfMemory;
        const owned = current.toOwnedSlice() catch return LzmaErrorSet.OutOfMemory;
        units.append(allocator, Lzma2WorkUnit {
            sequence_id: seq,
            data: owned,
            uncompressed_hint: cur_uncomp,
            chunk_count: cur_chunks,
        }) catch return LzmaErrorSet.OutOfMemory;
    }

    return units.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
}

/// Multi-chunk / independent-block LZMA2 decompressor (`lzma_rust2::Lzma2ReaderMt`).
///
/// Partitions an LZMA2 stream at independent dictionary-reset boundaries into
/// self-contained work units and decodes them cleanly in sequence order.
pub struct Lzma2ReaderMt {
    pub allocator: std.mem.Allocator,
    pub dict_size: u32,
    pub preset_dict: ([]const u8)?,
    pub max_workers: u32,
    pub work_units: []Lzma2WorkUnit,
    pub next_unit_idx: usize,
    pub current_block: []u8,
    pub current_pos: usize,
    pub blocks_returned: u64,
    pub total_out: u64,
    pub end_reached: bool,

    /// Creates a new `Lzma2ReaderMt` for `input`, partitioning independent LZMA2 blocks.
    /// `num_workers` is clamped to `1..=LZMA2_MAX_WORKERS` (256).
    pub static fn init(
        allocator: std.mem.Allocator,
        input: []const u8,
        dict_size: u32,
        preset_dict: ([]const u8)?,
        num_workers: u32,
    ): !Lzma2ReaderMt {
        let clamped_workers: u32 = num_workers;
        if (clamped_workers < 1) clamped_workers = 1;
        if (clamped_workers > LZMA2_MAX_WORKERS) clamped_workers = LZMA2_MAX_WORKERS;

        const units = try splitLzma2WorkUnitsAlloc(allocator, input);
        errdefer {
            let ui: usize = 0;
            while (ui < units.len) {
                if (units[ui].data.len > 0) {
                    unsafe { allocator.free(units[ui].data); }
                }
                ui += 1;
            }
            unsafe { allocator.free(units); }
        }

        const empty_blk = unsafe { allocator.alloc(u8, 0) } catch return LzmaErrorSet.OutOfMemory;
        return Lzma2ReaderMt {
            allocator: allocator,
            dict_size: dict_size,
            preset_dict: preset_dict,
            max_workers: clamped_workers,
            work_units: units,
            next_unit_idx: 0,
            current_block: empty_blk,
            current_pos: 0,
            blocks_returned: 0,
            total_out: 0,
            end_reached: units.len == 0,
        };
    }

    /// Releases all partitioned work units and the current decoded block buffer.
    pub fn deinit(*_) {
        if (_.current_block.len > 0) {
            unsafe { _.allocator.free(_.current_block); }
            _.current_block = _.current_block[0..0];
        }
        let i: usize = 0;
        while (i < _.work_units.len) {
            _.work_units[i].deinit(_.allocator);
            i += 1;
        }
        if (_.work_units.len > 0) {
            unsafe { _.allocator.free(_.work_units); }
            _.work_units = _.work_units[0..0];
        }
    }

    /// Returns the number of independent chunks/blocks returned so far (matches `chunk_count()`).
    pub fn chunkCount(): u64 {
        return _.blocks_returned;
    }

    /// Returns the total number of independent blocks discovered in the stream.
    pub fn blockCount(): usize {
        return _.work_units.len;
    }

    /// Returns the clamped worker count configured on this reader.
    pub fn maxWorkers(): u32 {
        return _.max_workers;
    }

    /// Returns `true` if all independent blocks have been decoded and drained.
    pub fn isEndReached(): bool {
        return _.end_reached;
    }

    /// Returns the total decompressed bytes returned to the caller so far.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Decodes the next independent work unit into `current_block`.
    fn loadNextBlock(*_): !bool {
        if (_.current_block.len > 0) {
            unsafe { _.allocator.free(_.current_block); }
            _.current_block = _.current_block[0..0];
        }
        _.current_pos = 0;

        if (_.next_unit_idx >= _.work_units.len) {
            _.end_reached = true;
            return false;
        }

        const unit = _.work_units[_.next_unit_idx];
        const use_preset: ([]const u8)? = if (_.next_unit_idx == 0) _.preset_dict else null;
        let reader = try Lzma2Reader.init(_.allocator, unit.data, _.dict_size, use_preset);
        defer reader.deinit();

        const decoded = try reader.readToEndAlloc(_.allocator);
        _.current_block = decoded;
        _.current_pos = 0;
        _.next_unit_idx += 1;
        _.blocks_returned += 1;
        return true;
    }

    /// Reads up to `buf.len` decompressed bytes into `buf` and returns the count written.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) {
            return 0;
        }
        if (_.end_reached) {
            return 0;
        }

        let written: usize = 0;
        while (written < buf.len) {
            if (_.current_pos < _.current_block.len) {
                const avail = _.current_block.len - _.current_pos;
                const need = buf.len - written;
                const take: usize = if (avail < need) avail else need;
                @memcpy(buf[written..written + take], _.current_block[_.current_pos.._.current_pos + take]);
                _.current_pos += take;
                written += take;
                _.total_out += take as u64;
                continue;
            }

            const has_more = try _.loadNextBlock();
            if (!has_more) {
                break;
            }
        }
        return written;
    }

    /// Reads exactly `buf.len` decompressed bytes, failing with `UnexpectedEof` if short.
    pub fn readExact(*_, buf: []u8): !void {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) {
                return LzmaErrorSet.UnexpectedEof;
            }
            filled += n;
        }
    }

    /// Decompresses all remaining blocks into `list` using `list_alloc`.
    pub fn readToList(
        *_,
        list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
    ): !usize {
        let total_read: usize = 0;
        while (!_.end_reached) {
            if (_.current_pos < _.current_block.len) {
                const rem = _.current_block[_.current_pos..];
                list.appendSlice(list_alloc, rem) catch return LzmaErrorSet.OutOfMemory;
                total_read += rem.len;
                _.total_out += rem.len as u64;
                _.current_pos = _.current_block.len;
            }
            const has_more = try _.loadNextBlock();
            if (!has_more) {
                break;
            }
        }
        return total_read;
    }

    /// Decompresses all remaining blocks into a newly allocated owned slice.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        * = try _.readToList(&out, allocator);
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }
}

/// One-shot LZMA2 decompression into a newly allocated slice (no preset dictionary).
pub fn decodeLzma2Alloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_size: u32,
): ![]u8 {
    let reader = try Lzma2Reader.init(allocator, input, dict_size, null);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot LZMA2 decompression with an optional preset dictionary.
pub fn decodeLzma2WithDictAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_size: u32,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try Lzma2Reader.init(allocator, input, dict_size, preset_dict);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot LZMA2 decompression with a memory limit (KiB) and optional preset dictionary.
pub fn decodeLzma2MemLimitAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_size: u32,
    mem_limit_kb: u32,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try Lzma2Reader.initMemLimit(allocator, input, dict_size, mem_limit_kb, preset_dict);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot LZMA2 decompression from a 1-byte LZMA2 dictionary size property (`0..=40`).
pub fn decodeLzma2WithPropAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_prop: u8,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try Lzma2Reader.initWithDictProp(allocator, input, dict_prop, preset_dict);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot multi-block LZMA2 decompression using `Lzma2ReaderMt`.
pub fn decodeLzma2MtAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_size: u32,
    preset_dict: ([]const u8)?,
    num_workers: u32,
): ![]u8 {
    let reader = try Lzma2ReaderMt.init(allocator, input, dict_size, preset_dict, num_workers);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// Decompresses an LZMA2 stream directly into a caller-supplied output slice `out`.
/// Returns the number of bytes written, or `BufferTooSmall` if output exceeds `out.len`.
pub fn decodeLzma2IntoSlice(
    allocator: std.mem.Allocator,
    input: []const u8,
    dict_size: u32,
    out: []u8,
): !usize {
    let reader = try Lzma2Reader.init(allocator, input, dict_size, null);
    defer reader.deinit();
    let written: usize = 0;
    while (written < out.len) {
        const n = try reader.read(out[written..]);
        if (n == 0) {
            return written;
        }
        written += n;
    }
    let extra: [1]u8 = [0; 1];
    const more = try reader.read(extra[0..]);
    if (more > 0) {
        return LzmaErrorSet.BufferTooSmall;
    }
    return written;
}

export {
    LZMA2_COMPRESSED_SIZE_MAX,
    LZMA2_LZMA_UNCOMPRESSED_MAX,
    LZMA2_CONTROL_END,
    LZMA2_CONTROL_UNCOMP_RESET,
    LZMA2_CONTROL_UNCOMP,
    LZMA2_CONTROL_LZMA_MIN,
    LZMA2_CONTROL_LZMA_RESET_STATE,
    LZMA2_CONTROL_LZMA_RESET_PROPS,
    LZMA2_CONTROL_LZMA_RESET_ALL,
    LZMA2_MAX_WORKERS,
    LZMA2_DEFAULT_DRAIN_MAX,
    lzma2NormalizeDictSize,
    lzma2GetMemoryUsage,
    lzma2GetStreamMemoryUsage,
    decodeLzma2Props,
    Lzma2ChunkType,
    Lzma2ChunkHeader,
    Lzma2ChunkSummary,
    scanLzma2ChunksAlloc,
    countLzma2IndependentBlocks,
    computeLzma2UncompressedSize,
    Lzma2ChunkDecodeResult,
    Lzma2DecoderStats,
    Lzma2Decoder,
    Lzma2Reader,
    Lzma2StreamPhase,
    Lzma2Stream,
    Lzma2WorkUnit,
    Lzma2BlockResult,
    splitLzma2WorkUnitsAlloc,
    Lzma2ReaderMt,
    decodeLzma2Alloc,
    decodeLzma2WithDictAlloc,
    decodeLzma2MemLimitAlloc,
    decodeLzma2WithPropAlloc,
    decodeLzma2MtAlloc,
    decodeLzma2IntoSlice,
};
