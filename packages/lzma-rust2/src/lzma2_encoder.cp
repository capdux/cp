// lzma-rust2/src/lzma2_encoder.cp
// LZMA2 streaming compressor (Lzma2Writer), multi-block independent LZMA2 compressor
// (Lzma2WriterMt), and MicroLZMA single-block encoder (MicroLzmaEncoder) matching
// crates.io/lzma-rust2@0.26.0 (src/enc/{lzma2_writer,lzma2_writer_mt,microlzma}.rs).

const std = @import("std");

import { LzmaErrorSet } from "./error.cp";
import {
    MATCH_LEN_MAX,
    DICT_SIZE_MIN,
    LZMA2_UNCOMPRESSED_MAX,
    LZMA2_COMPRESSED_MAX,
    encodeLzma2DictSize,
} from "./state.cp";
import { RangeEncoder } from "./range_coder.cp";
import { getBufSize } from "./lz_encoder.cp";
import {
    EncodeMode,
    LzmaOptions,
    LzmaEncoder,
} from "./lzma_encoder.cp";

// ============================================================================
// LZMA2 Control & Framing Constants
// ============================================================================

/// Terminal LZMA2 stream marker byte (`0x00`).
pub const LZMA2_END_OF_STREAM: u8 = 0x00;

/// LZMA2 uncompressed chunk control byte with dictionary reset (`0x01`).
pub const LZMA2_CONTROL_UNCOMPRESSED_RESET_DICT: u8 = 0x01;

/// LZMA2 uncompressed chunk control byte without dictionary reset (`0x02`).
pub const LZMA2_CONTROL_UNCOMPRESSED_NO_RESET: u8 = 0x02;

/// LZMA2 compressed chunk base control byte without state/props/dict reset (`0x80`).
pub const LZMA2_CONTROL_LZMA_NO_RESET: u32 = 0x80;

/// LZMA2 compressed chunk control byte resetting state only (`0xA0`).
pub const LZMA2_CONTROL_LZMA_RESET_STATE: u32 = 0x80 + (1 << 5);

/// LZMA2 compressed chunk control byte resetting state and properties (`0xC0`).
pub const LZMA2_CONTROL_LZMA_RESET_PROPS: u32 = 0x80 + (2 << 5);

/// LZMA2 compressed chunk control byte resetting state, properties, and dictionary (`0xE0`).
pub const LZMA2_CONTROL_LZMA_RESET_ALL: u32 = 0x80 + (3 << 5);

/// Maximum compressed/uncompressed chunk payload size (64 KiB).
pub const LZMA2_CHUNK_PAYLOAD_MAX: u32 = @intCast(LZMA2_COMPRESSED_MAX);

/// Maximum worker count accepted by `Lzma2WriterMt` (matches upstream cap of 256).
pub const LZMA2_MT_MAX_WORKERS: u32 = 256;

/// Minimum output capacity required for MicroLZMA range-coder termination (5 bytes).
pub const MICROLZMA_MIN_OUTPUT_LEN: usize = 5;

/// Computes the extra lookbehind space required before the dictionary for LZMA2 encoding.
pub fn getExtraSizeBefore(dict_size: u32): u32 {
    if (dict_size < LZMA2_CHUNK_PAYLOAD_MAX) {
        return LZMA2_CHUNK_PAYLOAD_MAX - dict_size;
    }
    return 0;
}

// ============================================================================
// Lzma2Options
// ============================================================================

/// Configuration options for LZMA2 compression (`lzma_rust2::Lzma2Options`).
pub struct Lzma2Options {
    pub lzma_options: LzmaOptions,
    /// Optional independent chunk size in bytes; `null` produces a single continuous stream.
    /// When set, clamped to at least `lzma_options.dict_size`.
    pub chunk_size: u64?,

    /// Returns default LZMA2 options (preset 6, single continuous stream).
    pub static fn defaultOptions(): Lzma2Options {
        return Lzma2Options.withPreset(6);
    }

    /// Creates LZMA2 options initialized from preset `0..=9`.
    pub static fn withPreset(preset: u32): Lzma2Options {
        return Lzma2Options {
            lzma_options: LzmaOptions.withPreset(preset),
            chunk_size: null,
        };
    }

    /// Creates LZMA2 options from explicit `LzmaOptions` and optional independent `chunk_size`.
    pub static fn fromLzmaOptions(lzma_options: LzmaOptions, chunk_size: u64?): Lzma2Options {
        return Lzma2Options {
            lzma_options: lzma_options,
            chunk_size: chunk_size,
        };
    }

    /// Updates the independent chunk size (`null` disables independent chunking).
    pub fn setChunkSize(*_, chunk_size: u64?) {
        _.chunk_size = chunk_size;
    }

    /// Returns the 1-byte LZMA2 dictionary size property (`0..=40`) for XZ/raw LZMA2 headers.
    pub fn getDictSizeProp(): u8 {
        return encodeLzma2DictSize(_.lzma_options.dict_size);
    }

    /// Returns the effective independent chunk size clamped to `>= dict_size`, or `null`.
    pub fn effectiveChunkSize(): u64? {
        if (cs := _.chunk_size) {
            const ds: u64 = @as(u64, _.lzma_options.dict_size);
            return if (cs > ds) cs else ds;
        }
        return null;
    }

    /// Validates the underlying LZMA options.
    pub fn validate(): !void {
        try _.lzma_options.validate();
        if (cs := _.chunk_size) {
            if (cs == 0) {
                return LzmaErrorSet.InvalidInput;
            }
        }
    }
}

// ============================================================================
// Lzma2Writer (Single-Threaded Streaming LZMA2 Compressor)
// ============================================================================

/// Diagnostic counters for an `Lzma2Writer` stream.
pub struct Lzma2Stats {
    pub total_uncompressed: u64,
    pub total_compressed: usize,
    pub lzma_chunks_written: u64,
    pub uncompressed_chunks_written: u64,
    pub independent_chunks_started: u64,
}

/// Single-threaded streaming LZMA2 compressor (`lzma_rust2::Lzma2Writer`).
///
/// Splits input into spec-compliant LZMA2 chunks (<= 64 KiB compressed / <= 2 MiB uncompressed),
/// automatically falls back to uncompressed chunks (`0x01`/`0x02`) when compression expands data,
/// tracks dictionary/state/property resets, and emits the terminal `0x00` marker on `finish()`.
pub struct Lzma2Writer {
    pub allocator: std.mem.Allocator,
    pub out: std.ArrayList(u8),
    pub rc: RangeEncoder,
    pub lzma: LzmaEncoder,
    pub dict_reset_needed: bool,
    pub state_reset_needed: bool,
    pub props_needed: bool,
    pub pending_size: u32,
    pub chunk_size: u64?,
    pub uncompressed_size: u64,
    pub total_uncompressed: u64,
    pub force_independent_chunk: bool,
    pub options: Lzma2Options,
    pub lzma_chunks_written: u64,
    pub uncompressed_chunks_written: u64,
    pub independent_chunks_started: u64,
    pub finished: bool,

    /// Allocates and initializes a new `Lzma2Writer`.
    pub static fn init(allocator: std.mem.Allocator, options: Lzma2Options): !Lzma2Writer {
        try options.validate();

        const lopt = options.lzma_options;
        let lzma = try LzmaEncoder.init(
            allocator,
            lopt.mode,
            lopt.lc,
            lopt.lp,
            lopt.pb,
            lopt.mf,
            lopt.depth_limit,
            lopt.dict_size,
            @intCast(lopt.nice_len),
        );
        errdefer lzma.deinit();

        let dict_reset_needed: bool = true;
        if (pdict := lopt.preset_dict) {
            if (pdict.len > 0) {
                lzma.lz.setPresetDict(lopt.dict_size, pdict);
                dict_reset_needed = false;
            }
        }

        let rc = RangeEncoder.init(allocator);
        errdefer rc.deinit();

        const eff_chunk: u64? = options.effectiveChunkSize();

        return Lzma2Writer {
            allocator: allocator,
            out: .empty,
            rc: rc,
            lzma: lzma,
            dict_reset_needed: dict_reset_needed,
            state_reset_needed: true,
            props_needed: true,
            pending_size: 0,
            chunk_size: eff_chunk,
            uncompressed_size: 0,
            total_uncompressed: 0,
            force_independent_chunk: false,
            options: options,
            lzma_chunks_written: 0,
            uncompressed_chunks_written: 0,
            independent_chunks_started: 0,
            finished: false,
        };
    }

    /// Releases all buffers owned by this writer.
    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
        _.rc.deinit();
        _.lzma.deinit();
    }

    /// Returns the LZMA2 bytes emitted so far.
    pub fn bytes(): []const u8 {
        return _.out.items;
    }

    /// Returns the 1-byte LZMA2 dictionary size property (`0..=40`).
    pub fn dictSizeProp(): u8 {
        return _.options.getDictSizeProp();
    }

    /// Returns diagnostic chunk counters for this stream.
    pub fn stats(): Lzma2Stats {
        return Lzma2Stats {
            total_uncompressed: _.total_uncompressed,
            total_compressed: _.out.items.len,
            lzma_chunks_written: _.lzma_chunks_written,
            uncompressed_chunks_written: _.uncompressed_chunks_written,
            independent_chunks_started: _.independent_chunks_started,
        };
    }

    /// Returns `true` when the independent chunk threshold has been reached.
    fn shouldStartIndependentChunk(): bool {
        if (cs := _.chunk_size) {
            return _.uncompressed_size >= cs;
        }
        return false;
    }

    /// Flushes all pending bytes and resets dictionary, probability state, and properties
    /// so the next chunk is independently decodable.
    fn startIndependentChunk(*_): !void {
        _.lzma.lz.setFlushing();
        while (_.pending_size > 0) {
            * = try _.lzma.encodeForLzma2(&_.rc);
            try _.writeChunk();
        }

        _.force_independent_chunk = true;
        _.dict_reset_needed = true;
        _.state_reset_needed = true;
        _.props_needed = true;
        _.uncompressed_size = 0;
        _.independent_chunks_started += 1;

        _.lzma.resetStream();
        _.rc.reset();
    }

    /// Emits a compressed LZMA2 chunk header (5 or 6 bytes) followed by the range-coded payload.
    fn writeLzma(*_, uncompressed_size: u32, compressed_size: u32): !void {
        let control: u32 = if (_.props_needed or _.force_independent_chunk)
            (if (_.dict_reset_needed or _.force_independent_chunk)
                LZMA2_CONTROL_LZMA_RESET_ALL
            else
                LZMA2_CONTROL_LZMA_RESET_PROPS)
        else if (_.state_reset_needed)
            LZMA2_CONTROL_LZMA_RESET_STATE
        else
            LZMA2_CONTROL_LZMA_NO_RESET;

        const u_minus1: u32 = uncompressed_size - 1;
        const c_minus1: u32 = compressed_size - 1;
        control |= u_minus1 >> 16;

        let hdr: [6]u8 = [0; 6];
        hdr[0] = @intCast(control & 0xFF);
        hdr[1] = @intCast((u_minus1 >> 8) & 0xFF);
        hdr[2] = @intCast(u_minus1 & 0xFF);
        hdr[3] = @intCast((c_minus1 >> 8) & 0xFF);
        hdr[4] = @intCast(c_minus1 & 0xFF);

        if (_.props_needed) {
            hdr[5] = _.options.lzma_options.getProps();
            try _.out.appendSlice(_.allocator, hdr[0..6]);
        } else {
            try _.out.appendSlice(_.allocator, hdr[0..5]);
        }

        try _.out.appendSlice(_.allocator, _.rc.bytes());

        _.props_needed = false;
        _.state_reset_needed = false;
        _.dict_reset_needed = false;
        _.force_independent_chunk = false;
        _.lzma_chunks_written += 1;
    }

    /// Emits one or more uncompressed LZMA2 chunks (`0x01`/`0x02`) covering `uncompressed_size` bytes.
    fn writeUncompressed(*_, total_uncompressed: u32): !void {
        let rem: u32 = total_uncompressed;
        while (rem > 0) {
            const csize: u32 = if (rem < LZMA2_CHUNK_PAYLOAD_MAX) rem else LZMA2_CHUNK_PAYLOAD_MAX;
            const c_minus1: u32 = csize - 1;
            let hdr: [3]u8 = [
                if (_.dict_reset_needed) LZMA2_CONTROL_UNCOMPRESSED_RESET_DICT else LZMA2_CONTROL_UNCOMPRESSED_NO_RESET,
                @intCast((c_minus1 >> 8) & 0xFF),
                @intCast(c_minus1 & 0xFF),
            ];
            try _.out.appendSlice(_.allocator, &hdr);
            try _.lzma.lz.copyUncompressed(
                &_.out,
                _.allocator,
                @intCast(rem),
                @intCast(csize),
            );
            rem -= csize;
            _.dict_reset_needed = false;
            _.uncompressed_chunks_written += 1;
        }
        _.state_reset_needed = true;
    }

    /// Finalizes the current chunk: chooses compressed LZMA vs uncompressed fallback.
    fn writeChunk(*_): !void {
        try _.rc.finish();
        const compressed_size: u32 = @intCast(_.rc.bytes().len);
        let uncomp_size: u32 = _.lzma.data.uncompressed_size;

        if (compressed_size + 2 < uncomp_size) {
            try _.writeLzma(uncomp_size, compressed_size);
        } else {
            _.lzma.reset();
            uncomp_size = _.lzma.data.uncompressed_size;
            try _.writeUncompressed(uncomp_size);
        }

        _.pending_size -= uncomp_size;
        _.uncompressed_size += @as(u64, uncomp_size);
        _.total_uncompressed += @as(u64, uncomp_size);

        _.lzma.resetUncompressedSize();
        _.rc.reset();
    }

    /// Compresses `buf` into the LZMA2 stream, emitting complete chunks as they fill.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidInput;
        }
        let rem: usize = buf.len;
        let off: usize = 0;
        while (rem > 0) {
            if (_.shouldStartIndependentChunk()) {
                try _.startIndependentChunk();
            }
            const used: usize = _.lzma.lz.fillWindow(buf[off .. off + rem]);
            off += used;
            rem -= used;
            _.pending_size += @as(u32, @intCast(used));
            if (try _.lzma.encodeForLzma2(&_.rc)) {
                try _.writeChunk();
            }
        }
        return off;
    }

    /// Flushes all buffered input into complete LZMA2 chunks without writing the terminal `0x00` byte.
    pub fn flush(*_): !void {
        if (_.finished) return;
        _.lzma.lz.setFlushing();
        while (_.pending_size > 0) {
            * = try _.lzma.encodeForLzma2(&_.rc);
            try _.writeChunk();
        }
    }

    /// Finishes the LZMA2 stream by flushing all remaining bytes and appending `0x00`.
    pub fn finish(*_): !void {
        if (_.finished) return;
        _.lzma.lz.setFinishing();
        while (_.pending_size > 0) {
            * = try _.lzma.encodeForLzma2(&_.rc);
            try _.writeChunk();
        }
        try _.out.append(_.allocator, LZMA2_END_OF_STREAM);
        _.finished = true;
    }

    /// Finishes the stream and returns an owned copy of the complete LZMA2 payload.
    pub fn finishAlloc(*_, out_allocator: std.mem.Allocator): ![]u8 {
        try _.finish();
        return try out_allocator.dupe(u8, _.out.items);
    }
}

// ============================================================================
// Lzma2WriterMt (Multi-Block Independent LZMA2 Compressor)
// ============================================================================

/// Multi-block independent LZMA2 compressor (`lzma_rust2::Lzma2WriterMt`).
///
/// Accumulates input into independent work units of `chunk_size` bytes (clamped to
/// `>= dict_size`), encodes each block with an independent dictionary/state/props
/// reset so decoders can seek or parallelize across blocks, and terminates the
/// combined stream with a single `0x00` end-of-stream marker.
pub struct Lzma2WriterMt {
    pub allocator: std.mem.Allocator,
    pub out: std.ArrayList(u8),
    pub options: Lzma2Options,
    pub chunk_size: usize,
    pub num_workers: u32,
    pub current_work_unit: std.ArrayList(u8),
    pub blocks_encoded: u64,
    pub total_uncompressed: u64,
    pub cancelled: bool,
    pub finished: bool,

    /// Creates a new `Lzma2WriterMt`. `options.chunk_size` must be non-null and non-zero.
    pub static fn init(
        allocator: std.mem.Allocator,
        options: Lzma2Options,
        num_workers: u32,
    ): !Lzma2WriterMt {
        try options.validate();

        let eff_chunk_u64: u64 = 0;
        if (cs := options.effectiveChunkSize()) {
            eff_chunk_u64 = cs;
        } else {
            return LzmaErrorSet.InvalidInput;
        }

        const max_usize_u64: u64 = @intCast(std.math.maxInt(usize));
        if (eff_chunk_u64 > max_usize_u64) {
            return LzmaErrorSet.InvalidInput;
        }
        const chunk_sz: usize = @intCast(eff_chunk_u64);
        const eff_workers: u32 = if (num_workers == 0)
            1
        else if (num_workers > LZMA2_MT_MAX_WORKERS)
            LZMA2_MT_MAX_WORKERS
        else
            num_workers;

        let work_buf: std.ArrayList(u8) = .empty;
        errdefer work_buf.deinit(allocator);

        return Lzma2WriterMt {
            allocator: allocator,
            out: .empty,
            options: options,
            chunk_size: chunk_sz,
            num_workers: eff_workers,
            current_work_unit: work_buf,
            blocks_encoded: 0,
            total_uncompressed: 0,
            cancelled: false,
            finished: false,
        };
    }

    /// Releases all buffers owned by this multi-block writer.
    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
        _.current_work_unit.deinit(_.allocator);
    }

    /// Marks the writer as cancelled; subsequent `write`/`flush`/`finish` calls return an error.
    pub fn cancel(*_) {
        _.cancelled = true;
    }

    /// Returns `true` if cancellation was requested.
    pub fn isCancelled(): bool {
        return _.cancelled;
    }

    /// Returns the number of independent LZMA2 blocks emitted so far.
    pub fn blocksEncoded(): u64 {
        return _.blocks_encoded;
    }

    /// Returns the total uncompressed bytes accepted so far.
    pub fn uncompressedBytes(): u64 {
        return _.total_uncompressed;
    }

    /// Returns the combined LZMA2 output bytes produced so far.
    pub fn bytes(): []const u8 {
        return _.out.items;
    }

    /// Encodes `current_work_unit` as one independent LZMA2 block (without trailing `0x00`)
    /// and appends its compressed bytes to `out`.
    fn dispatchWorkUnit(*_): !void {
        if (_.cancelled) {
            return LzmaErrorSet.InvalidInput;
        }
        if (_.current_work_unit.items.len == 0) {
            return;
        }

        let block_lopt = LzmaOptions.init(
            _.options.lzma_options.dict_size,
            _.options.lzma_options.lc,
            _.options.lzma_options.lp,
            _.options.lzma_options.pb,
            _.options.lzma_options.mode,
            _.options.lzma_options.nice_len,
            _.options.lzma_options.mf,
            _.options.lzma_options.depth_limit,
        );
        const block_opts = Lzma2Options.fromLzmaOptions(block_lopt, null);

        let block_writer = try Lzma2Writer.init(_.allocator, block_opts);
        defer block_writer.deinit();

        const payload = _.current_work_unit.items;
        let off: usize = 0;
        const step: usize = LZMA2_UNCOMPRESSED_MAX;
        while (off < payload.len) {
            if (_.cancelled) {
                return LzmaErrorSet.InvalidInput;
            }
            const rem: usize = payload.len - off;
            const take: usize = if (rem < step) rem else step;
            * = try block_writer.write(payload[off .. off + take]);
            off += take;
        }
        try block_writer.flush();

        try _.out.appendSlice(_.allocator, block_writer.bytes());
        _.blocks_encoded += 1;
        _.current_work_unit.clearRetainingCapacity();
    }

    /// Appends `buf` into the active work unit, encoding complete blocks whenever `chunk_size` is reached.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished or _.cancelled) {
            return LzmaErrorSet.InvalidInput;
        }
        let off: usize = 0;
        while (off < buf.len) {
            const avail: usize = if (_.chunk_size > _.current_work_unit.items.len)
                _.chunk_size - _.current_work_unit.items.len
            else
                0;
            const rem: usize = buf.len - off;
            const take: usize = if (rem < avail) rem else avail;

            if (take > 0) {
                try _.current_work_unit.appendSlice(_.allocator, buf[off .. off + take]);
                off += take;
                _.total_uncompressed += @as(u64, @intCast(take));
            }

            if (_.current_work_unit.items.len >= _.chunk_size) {
                try _.dispatchWorkUnit();
            }
        }
        return buf.len;
    }

    /// Flushes any partially accumulated work unit as an independent LZMA2 block.
    pub fn flush(*_): !void {
        if (_.finished) return;
        if (_.cancelled) {
            return LzmaErrorSet.InvalidInput;
        }
        if (_.current_work_unit.items.len > 0) {
            try _.dispatchWorkUnit();
        }
    }

    /// Flushes remaining data and appends the terminal `0x00` LZMA2 end-of-stream marker.
    pub fn finish(*_): !void {
        if (_.finished) return;
        if (_.cancelled) {
            return LzmaErrorSet.InvalidInput;
        }
        if (_.current_work_unit.items.len > 0) {
            try _.dispatchWorkUnit();
        }
        try _.out.append(_.allocator, LZMA2_END_OF_STREAM);
        _.finished = true;
    }

    /// Finishes the stream and returns an owned copy of the combined LZMA2 output.
    pub fn finishAlloc(*_, out_allocator: std.mem.Allocator): ![]u8 {
        try _.finish();
        return try out_allocator.dupe(u8, _.out.items);
    }
}

// ============================================================================
// MicroLzmaEncoder (Single-Block MicroLZMA with Negated Props Byte)
// ============================================================================

/// Result returned by `MicroLzmaEncoder.compressPrefix`.
pub struct MicroLzmaResult {
    /// Number of input bytes encoded into the output buffer.
    pub consumed: usize,
    /// Number of compressed bytes written into the output buffer (including negated props byte).
    pub written: usize,
}

/// Reusable encoder for independent MicroLZMA streams (`lzma_rust2::MicroLzmaEncoder`).
///
/// Retains sliding-window and probability-table allocations across calls. The first byte
/// of every emitted MicroLZMA block is the bitwise negation (`~props`) of the LZMA
/// properties byte; dictionary size and uncompressed length are stored out-of-band.
pub struct MicroLzmaEncoder {
    pub allocator: std.mem.Allocator,
    pub lzma: LzmaEncoder,
    pub rc: RangeEncoder,
    pub props_byte: u8,
    pub dict_size: u32,

    /// Creates a reusable `MicroLzmaEncoder` using `options`.
    /// Rejects preset dictionaries and out-of-range dictionary/property/nice_len values.
    pub static fn init(allocator: std.mem.Allocator, options: LzmaOptions): !MicroLzmaEncoder {
        try options.validate();

        if (pdict := options.preset_dict) {
            if (pdict.len > 0) {
                return LzmaErrorSet.InvalidInput;
            }
        }

        const buf_sz: u32 = getBufSize(
            options.dict_size,
            options.mode.extraSizeBefore(),
            options.mode.extraSizeAfter(),
            @intCast(MATCH_LEN_MAX),
        );
        if (buf_sz > 0x7FFFFFFF) {
            return LzmaErrorSet.DictSizeTooLarge;
        }

        let lzma = try LzmaEncoder.init(
            allocator,
            options.mode,
            options.lc,
            options.lp,
            options.pb,
            options.mf,
            options.depth_limit,
            options.dict_size,
            @intCast(options.nice_len),
        );
        errdefer lzma.deinit();

        let rc = RangeEncoder.init(allocator);
        errdefer rc.deinit();

        return MicroLzmaEncoder {
            allocator: allocator,
            lzma: lzma,
            rc: rc,
            props_byte: options.getProps(),
            dict_size: options.dict_size,
        };
    }

    /// Releases all allocations owned by this MicroLZMA encoder.
    pub fn deinit(*_) {
        _.rc.deinit();
        _.lzma.deinit();
    }

    /// Returns the un-negated LZMA properties byte (`(pb * 5 + lp) * 9 + lc`).
    pub fn props(): u8 {
        return _.props_byte;
    }

    /// Returns the negated MicroLZMA leading header byte (`~props`).
    pub fn negatedProps(): u8 {
        return ~_.props_byte;
    }

    /// Encodes the longest independently decodable prefix of `input` that fits inside `output`.
    ///
    /// `output.len` must be at least 5 bytes (for range-coder termination).
    /// Returns `{ consumed, written }` where `output[0] == ~props` and `output[0..written]`
    /// decodes to `input[0..consumed]`.
    pub fn compressPrefix(*_, input: []const u8, output: []u8): !MicroLzmaResult {
        if (output.len < MICROLZMA_MIN_OUTPUT_LEN) {
            return LzmaErrorSet.BufferTooSmall;
        }

        _.lzma.resetStream();
        _.rc.reset();

        let offset: usize = 0;
        let consumed: usize = 0;
        const win_buf_size: usize = _.lzma.lz.data.buf_size;

        while (true) {
            const rem: usize = input.len - offset;
            const take: usize = if (rem < win_buf_size) rem else win_buf_size;
            const end: usize = offset + take;
            offset += _.lzma.lz.fillWindow(input[offset..end]);
            if (offset == input.len) {
                _.lzma.lz.setFinishing();
            }

            const stopped: bool = try _.lzma.encodeForLimit(&_.rc, output.len);
            consumed += @as(usize, @intCast(_.lzma.data.uncompressed_size));
            _.lzma.resetUncompressedSize();

            if (stopped or offset == input.len) {
                break;
            }
        }

        try _.rc.finish();
        const encoded = _.rc.bytes();
        if (encoded.len > output.len or encoded.len == 0) {
            return LzmaErrorSet.BufferTooSmall;
        }

        @memcpy(output[0..encoded.len], encoded);
        output[0] = ~_.props_byte;

        return MicroLzmaResult {
            consumed: consumed,
            written: encoded.len,
        };
    }

    /// Compresses the entire `input` slice into a newly allocated MicroLZMA block.
    /// Caller owns the returned slice.
    pub fn compressAlloc(*_, out_allocator: std.mem.Allocator, input: []const u8): ![]u8 {
        _.lzma.resetStream();
        _.rc.reset();

        let offset: usize = 0;
        const win_buf_size: usize = _.lzma.lz.data.buf_size;
        while (offset < input.len) {
            const rem: usize = input.len - offset;
            const take: usize = if (rem < win_buf_size) rem else win_buf_size;
            offset += _.lzma.lz.fillWindow(input[offset .. offset + take]);
            try _.lzma.encodeForLzma1(&_.rc);
        }
        _.lzma.lz.setFinishing();
        try _.lzma.encodeForLzma1(&_.rc);
        try _.rc.finish();

        const encoded = _.rc.bytes();
        let out = try out_allocator.dupe(u8, encoded);
        if (out.len > 0) {
            out[0] = ~_.props_byte;
        }
        return out;
    }
}

// ============================================================================
// One-Shot LZMA2 & MicroLZMA Compression Helpers
// ============================================================================

/// Compresses `input` into a newly allocated raw LZMA2 stream (ending with `0x00`).
/// Caller owns the returned slice.
pub fn encodeLzma2Alloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: Lzma2Options,
): ![]u8 {
    let writer = try Lzma2Writer.init(allocator, options);
    defer writer.deinit();

    * = try writer.write(input);
    return try writer.finishAlloc(allocator);
}

/// Compresses `input` into a newly allocated multi-block independent LZMA2 stream.
/// If `options.chunk_size` is `null`, defaults to `max(dict_size, 1 MiB)`.
/// Caller owns the returned slice.
pub fn encodeLzma2MtAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: Lzma2Options,
    num_workers: u32,
): ![]u8 {
    let eff_chunk: u64? = options.chunk_size;
    if (eff_chunk == null) {
        const ds: u64 = @as(u64, options.lzma_options.dict_size);
        const min_chunk: u64 = 1 << 20;
        eff_chunk = if (ds > min_chunk) ds else min_chunk;
    }
    const eff_opts = Lzma2Options.fromLzmaOptions(options.lzma_options, eff_chunk);
    let writer = try Lzma2WriterMt.init(allocator, eff_opts, num_workers);
    defer writer.deinit();

    * = try writer.write(input);
    return try writer.finishAlloc(allocator);
}

/// Compresses the entire `input` slice into a newly allocated MicroLZMA block
/// (first byte is `~props`). Caller owns the returned slice.
pub fn encodeMicroLzmaAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: LzmaOptions,
): ![]u8 {
    let encoder = try MicroLzmaEncoder.init(allocator, options);
    defer encoder.deinit();

    return try encoder.compressAlloc(allocator, input);
}

export {
    LZMA2_END_OF_STREAM,
    LZMA2_CONTROL_UNCOMPRESSED_RESET_DICT,
    LZMA2_CONTROL_UNCOMPRESSED_NO_RESET,
    LZMA2_CONTROL_LZMA_NO_RESET,
    LZMA2_CONTROL_LZMA_RESET_STATE,
    LZMA2_CONTROL_LZMA_RESET_PROPS,
    LZMA2_CONTROL_LZMA_RESET_ALL,
    LZMA2_CHUNK_PAYLOAD_MAX,
    LZMA2_MT_MAX_WORKERS,
    MICROLZMA_MIN_OUTPUT_LEN,
    getExtraSizeBefore,
    Lzma2Options,
    Lzma2Stats,
    Lzma2Writer,
    Lzma2WriterMt,
    MicroLzmaResult,
    MicroLzmaEncoder,
    encodeLzma2Alloc,
    encodeLzma2MtAlloc,
    encodeMicroLzmaAlloc,
};
