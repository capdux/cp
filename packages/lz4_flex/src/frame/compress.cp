// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Frame Format streaming compressor (1:1 port of Rust `lz4_flex::frame::compress`).
///
/// Implements `FrameEncoder<W>` and `AutoFinishEncoder<W>` with automatic internal buffering,
/// `BlockMode.Independent` and `BlockMode.Linked` sliding-window compression, hash table
/// repositioning, per-block and content XXH32 checksums via `cap:xxhash`, and `content_size`
/// validation.

import { writeU32LE } from "cap:bin";
import { xxh32, Xxh32Stream } from "cap:xxhash";
import { vecSinkForCompression } from "../sink.cp";
import { WINDOW_SIZE } from "../block/types.cp";
import { HashTable4K } from "../block/hashtable.cp";
import { compressInternal4K, getMaximumOutputSize } from "../block/compress.cp";
import {
    FrameError,
    FrameUnitResult,
    FrameSizeResult,
    Write,
    VecWriter,
} from "./error.cp";
import {
    BlockInfo,
    BlockMode,
    BlockSize,
    FrameInfo,
    BLOCK_INFO_SIZE,
    MAX_FRAME_INFO_SIZE,
} from "./header.cp";

/// Compile-time feature flag mirroring Cargo `frame`.
pub const FEATURE_FRAME: bool = true;

/// Copies `src` into `target` starting at `target_start`, overwriting existing bytes and
/// extending the list when `target_start + src.len > target.items.len`.
///
/// Mirrors `lz4_flex::frame::compress::vec_copy_overwriting`.
pub fn vecCopyOverwriting(
    allocator: std.mem.Allocator,
    target: *std.ArrayListUnmanaged(u8),
    target_start: usize,
    src: []const u8,
) {
    if (src.len == 0) {
        return;
    }
    const existing_avail: usize = if (target.items.len > target_start) (target.items.len - target_start) else 0;
    const overwrite_len: usize = if (existing_avail < src.len) existing_avail else src.len;
    if (overwrite_len > 0) {
        @memcpy(target.items[target_start..(target_start + overwrite_len)], src[0..overwrite_len]);
    }
    if (overwrite_len < src.len) {
        target.appendSlice(allocator, src[overwrite_len..src.len]) catch @panic("vecCopyOverwriting: out of memory");
    }
}

/// A streaming writer for compressing data in the official LZ4 Frame Format.
///
/// Wraps any writer `W` implementing `Write` (`writeAll` / `flush`).
/// Writes are buffered automatically up to `frame_info.block_size`.
/// Call `tryFinish()` or `finish()` to flush remaining data and emit the frame EndMark
/// (and optional 4-byte XXH32 content checksum).
///
/// Mirrors `lz4_flex::frame::FrameEncoder<W>`.
@cfg(FEATURE_FRAME)
@[Debug]
pub struct FrameEncoder<W> {
    /// Allocator for internal `src` and `dst` buffers.
    pub allocator: std.mem.Allocator,
    /// Buffer of uncompressed input bytes (plus prefix/ext_dict window in `Linked` mode).
    pub src: std.ArrayListUnmanaged(u8),
    /// Start index in `src` of uncompressed bytes pending emission.
    pub src_start: usize,
    /// End index in `src` of uncompressed bytes pending emission.
    pub src_end: usize,
    /// Starting offset in `src` of the external dictionary window (in `Linked` mode).
    pub ext_dict_offset: usize,
    /// Length of the external dictionary window (up to `WINDOW_SIZE`).
    pub ext_dict_len: usize,
    /// Logical byte offset in the compression stream (repositioned near `u32::MAX / 2`).
    pub src_stream_offset: usize,
    /// Reusable 16 KB 4K-entry 32-bit hash table.
    pub compression_table: HashTable4K,
    /// Underlying output writer.
    pub w: W,
    /// Streaming XXH32 content hasher (used when `frame_info.content_checksum == true`).
    pub content_hasher: Xxh32Stream,
    /// Total uncompressed bytes written to the current frame.
    pub content_len: u64,
    /// Scratch buffer holding compressed block output before writing to `w`.
    pub dst: std.ArrayListUnmanaged(u8),
    /// True while a frame header has been written and EndMark has not yet been emitted.
    pub is_frame_open: bool,
    /// True once at least one frame has been finalized.
    pub data_to_frame_written: bool,
    /// Frame metadata configuration.
    pub info: FrameInfo,

    /// Creates a new `FrameEncoder` with custom `FrameInfo`.
    ///
    /// Mirrors `FrameEncoder::with_frame_info`.
    pub static fn withFrameInfo(allocator: std.mem.Allocator, frame_info: FrameInfo, wtr: W): FrameEncoder<W> {
        return FrameEncoder<W>{
            allocator: allocator,
            src: .empty,
            src_start: 0,
            src_end: 0,
            ext_dict_offset: 0,
            ext_dict_len: 0,
            src_stream_offset: 0,
            compression_table: HashTable4K.init(),
            w: wtr,
            content_hasher: Xxh32Stream.init(0),
            content_len: 0,
            dst: .empty,
            is_frame_open: false,
            data_to_frame_written: false,
            info: frame_info,
        };
    }

    /// Creates a new `FrameEncoder` with default `FrameInfo`.
    ///
    /// Mirrors `FrameEncoder::new`.
    pub static fn init(allocator: std.mem.Allocator, wtr: W): FrameEncoder<W> {
        return FrameEncoder<W>.withFrameInfo(allocator, FrameInfo.default(), wtr);
    }

    /// Releases internal scratch buffers owned by the encoder.
    pub fn deinit(*_) {
        _.src.deinit(_.allocator);
        _.dst.deinit(_.allocator);
    }

    /// Ensures internal `src` and `dst` capacities are reserved for the active `block_size`.
    fn initBuffers(*_) {
        const max_block_size = _.info.block_size.getSize();
        const src_size: usize = if (_.info.block_mode == .Linked) {
            max_block_size * 2 + WINDOW_SIZE
        } else {
            max_block_size
        };
        if (_.src.capacity < src_size) {
            _.src.ensureTotalCapacityPrecise(_.allocator, src_size) catch @panic("FrameEncoder: out of memory");
        }
        const max_dst = getMaximumOutputSize(max_block_size);
        if (_.dst.capacity < max_dst) {
            _.dst.ensureTotalCapacityPrecise(_.allocator, max_dst) catch @panic("FrameEncoder: out of memory");
        }
    }

    /// Returns a pointer to the active `FrameInfo` configuration.
    ///
    /// Mirrors `FrameEncoder::frame_info`.
    pub fn frameInfo(*_): *FrameInfo {
        return &_.info;
    }

    /// Returns a read-only pointer to the underlying writer.
    ///
    /// Mirrors `FrameEncoder::get_ref`.
    pub fn getRef(*_): *const W {
        return &_.w;
    }

    /// Returns a mutable pointer to the underlying writer.
    ///
    /// Mirrors `FrameEncoder::get_mut`.
    pub fn getMut(*_): *W {
        return &_.w;
    }

    /// Consumes the encoder and returns the underlying writer without flushing.
    ///
    /// Mirrors `FrameEncoder::into_inner`.
    pub fn intoInner(*_): W {
        _.src.deinit(_.allocator);
        _.dst.deinit(_.allocator);
        return _.w;
    }

    /// Wraps this encoder in an `AutoFinishEncoder` that automatically finishes on `deinit()`.
    ///
    /// Mirrors `FrameEncoder::auto_finish`.
    pub fn autoFinish(): AutoFinishEncoder<W> {
        return AutoFinishEncoder<W>{
            encoder: _,
            active: true,
        };
    }

    /// Opens a new LZ4 frame by resolving `BlockSize.Auto`, reserving buffers, and writing the
    /// serialized `FrameInfo` header to `w`.
    fn beginFrame(*_, buf_len: usize): FrameUnitResult {
        _.is_frame_open = true;
        if (_.info.block_size == .Auto) {
            _.info.block_size = BlockSize.fromBufLength(buf_len);
        }
        _.initBuffers();

        let header_buf: [MAX_FRAME_INFO_SIZE]u8 = [0; MAX_FRAME_INFO_SIZE];
        const hdr_res = _.info.write(header_buf[0..MAX_FRAME_INFO_SIZE]);
        if (!hdr_res.is_ok) {
            return FrameUnitResult.fail(hdr_res.err);
        }
        const wr = _.w.writeAll(header_buf[0..hdr_res.value]);
        if (!wr.is_ok) {
            return wr;
        }

        if (_.content_len != 0) {
            _.content_len = 0;
            _.src_stream_offset = 0;
            _.src.items.len = 0;
            _.src_start = 0;
            _.src_end = 0;
            _.ext_dict_len = 0;
            _.content_hasher.reset(0);
            _.compression_table.clear();
        }
        return FrameUnitResult.ok();
    }

    /// Closes the current frame by validating `content_size`, writing the 4-byte `EndMark`,
    /// and writing the optional 4-byte XXH32 content checksum.
    fn endFrame(*_): FrameUnitResult {
        _.is_frame_open = false;
        if (_.info.content_size != null) {
            const expected = _.info.content_size.?;
            if (expected != _.content_len) {
                return FrameUnitResult.fail(FrameError.contentLengthError(expected, _.content_len));
            }
        }

        let end_buf: [BLOCK_INFO_SIZE]u8 = [0; BLOCK_INFO_SIZE];
        const bi_res = BlockInfo.endMark().write(end_buf[0..BLOCK_INFO_SIZE]);
        if (!bi_res.is_ok) {
            return FrameUnitResult.fail(bi_res.err);
        }
        const wr = _.w.writeAll(end_buf[0..BLOCK_INFO_SIZE]);
        if (!wr.is_ok) {
            return wr;
        }

        if (_.info.content_checksum) {
            let csum_buf: [4]u8 = [0; 4];
            const checksum = _.content_hasher.digest();
            if (!writeU32LE(csum_buf[0..4], 0, checksum)) {
                return FrameUnitResult.fail(FrameError.ioError(.WriteZero));
            }
            const cwr = _.w.writeAll(csum_buf[0..4]);
            if (!cwr.is_ok) {
                return cwr;
            }
        }
        return FrameUnitResult.ok();
    }

    /// Compresses and emits the buffered block `src[src_start..src_end]` to `w`.
    fn writeBlock(*_): FrameUnitResult {
        const max_block_size = _.info.block_size.getSize();

        // Reposition the compression table if approaching u32::MAX / 2
        if (_.src_stream_offset + max_block_size + WINDOW_SIZE >= 0x7FFF_FFFF) {
            const shift: u32 = @as(u32, @truncate(_.src_stream_offset - _.ext_dict_len));
            _.compression_table.reposition(shift);
            _.src_stream_offset = _.ext_dict_len;
        }

        const input_slice = _.src.items[0.._.src_end];
        const block_src = input_slice[_.src_start.._.src_end];
        const dst_required = getMaximumOutputSize(block_src.len);
        let sink = vecSinkForCompression(_.allocator, &_.dst, 0, 0, dst_required);

        const comp_res = if (_.ext_dict_len != 0) {
            const ext_slice = _.src.items[_.ext_dict_offset..(_.ext_dict_offset + _.ext_dict_len)];
            compressInternal4K(
                input_slice,
                _.src_start,
                &sink,
                &_.compression_table,
                ext_slice,
                _.src_stream_offset,
                true,
            )
        } else {
            compressInternal4K(
                input_slice,
                _.src_start,
                &sink,
                &_.compression_table,
                "",
                _.src_stream_offset,
                false,
            )
        };

        if (!comp_res.is_ok) {
            return FrameUnitResult.fail(FrameError.compressionError(comp_res.err));
        }

        const comp_len = comp_res.value;
        const use_compressed = comp_len < block_src.len;
        const block_info = if (use_compressed) {
            BlockInfo.compressed(@as(u32, @truncate(comp_len)))
        } else {
            BlockInfo.uncompressed(@as(u32, @truncate(block_src.len)))
        };
        const block_data: []const u8 = if (use_compressed) {
            _.dst.items[0..comp_len]
        } else {
            block_src
        };

        let bi_buf: [BLOCK_INFO_SIZE]u8 = [0; BLOCK_INFO_SIZE];
        const bi_w = block_info.write(bi_buf[0..BLOCK_INFO_SIZE]);
        if (!bi_w.is_ok) {
            return FrameUnitResult.fail(bi_w.err);
        }
        const wr1 = _.w.writeAll(bi_buf[0..BLOCK_INFO_SIZE]);
        if (!wr1.is_ok) {
            return wr1;
        }
        const wr2 = _.w.writeAll(block_data);
        if (!wr2.is_ok) {
            return wr2;
        }

        if (_.info.block_checksums) {
            let bcsum_buf: [4]u8 = [0; 4];
            const b_hash = xxh32(block_data, 0);
            if (!writeU32LE(bcsum_buf[0..4], 0, b_hash)) {
                return FrameUnitResult.fail(FrameError.ioError(.WriteZero));
            }
            const wr3 = _.w.writeAll(bcsum_buf[0..4]);
            if (!wr3.is_ok) {
                return wr3;
            }
        }

        if (_.info.content_checksum) {
            _.content_hasher.update(block_src);
        }

        _.content_len += @as(u64, block_src.len);
        _.src_start += block_src.len;

        if (_.info.block_mode == .Linked) {
            if (_.src_start >= max_block_size + WINDOW_SIZE) {
                _.ext_dict_offset = _.src_end - WINDOW_SIZE;
                _.ext_dict_len = WINDOW_SIZE;
                _.src_stream_offset += _.src_end;
                _.src_start = 0;
                _.src_end = 0;
            } else if (_.src_start + _.ext_dict_len > WINDOW_SIZE) {
                const excess = _.src_start + _.ext_dict_len - WINDOW_SIZE;
                const delta = if (_.ext_dict_len < excess) _.ext_dict_len else excess;
                _.ext_dict_offset += delta;
                _.ext_dict_len -= delta;
            }
        } else {
            _.src_start = 0;
            _.src_end = 0;
            _.src_stream_offset += block_src.len;
        }

        return FrameUnitResult.ok();
    }

    /// Writes `input_buf` into the frame encoder, emitting compressed blocks as the internal
    /// buffer fills.
    ///
    /// Mirrors `io::Write::write` for `FrameEncoder`.
    pub fn writeData(*_, input_buf: []const u8): FrameSizeResult {
        if (!_.is_frame_open && input_buf.len > 0) {
            const br = _.beginFrame(input_buf.len);
            if (!br.is_ok) {
                return FrameSizeResult.fail(br.err);
            }
        }
        let pos: usize = 0;
        while (pos < input_buf.len) {
            const src_filled = _.src_end - _.src_start;
            const max_fill = _.info.block_size.getSize() - src_filled;
            if (max_fill == 0) {
                const wb = _.writeBlock();
                if (!wb.is_ok) {
                    return FrameSizeResult.fail(wb.err);
                }
                continue;
            }
            const rem = input_buf.len - pos;
            const fill_len = if (max_fill < rem) max_fill else rem;
            vecCopyOverwriting(_.allocator, &_.src, _.src_end, input_buf[pos..(pos + fill_len)]);
            pos += fill_len;
            _.src_end += fill_len;
        }
        return FrameSizeResult.ok(input_buf.len);
    }

    /// Flushes any buffered uncompressed bytes as a compressed/uncompressed block.
    ///
    /// Mirrors `io::Write::flush` for `FrameEncoder`.
    pub fn flushData(*_): FrameUnitResult {
        if (_.src_start != _.src_end) {
            return _.writeBlock();
        }
        return FrameUnitResult.ok();
    }

    /// Flushes internal buffers and writes the LZ4 frame EndMark (and optional content checksum).
    ///
    /// Mirrors `FrameEncoder::try_finish`.
    pub fn tryFinish(*_): FrameUnitResult {
        const fl = _.flushData();
        if (!fl.is_ok) {
            return fl;
        }
        if (!_.is_frame_open && !_.data_to_frame_written) {
            const br = _.beginFrame(0);
            if (!br.is_ok) {
                return br;
            }
        }
        if (_.is_frame_open) {
            const er = _.endFrame();
            if (!er.is_ok) {
                return er;
            }
            _.data_to_frame_written = true;
        }
        return FrameUnitResult.ok();
    }

    /// Finishes the frame, releases internal buffers, and returns the underlying writer.
    ///
    /// Mirrors `FrameEncoder::finish`.
    pub fn finish(*_): FrameUnitResult {
        const res = _.tryFinish();
        _.src.deinit(_.allocator);
        _.dst.deinit(_.allocator);
        return res;
    }
}

/// A wrapper around `FrameEncoder<W>` that automatically finalizes the stream when `deinit()`
/// is called.
///
/// Mirrors `lz4_flex::frame::AutoFinishEncoder<W>`.
@cfg(FEATURE_FRAME)
@[Debug]
pub struct AutoFinishEncoder<W> {
    /// Wrapped frame encoder.
    pub encoder: FrameEncoder<W>,
    /// True until finalized via `deinit()`.
    pub active: bool,

    /// Writes bytes to the underlying `FrameEncoder`.
    pub fn writeData(*_, buf: []const u8): FrameSizeResult {
        return _.encoder.writeData(buf);
    }

    /// Flushes the underlying `FrameEncoder`.
    pub fn flushData(*_): FrameUnitResult {
        return _.encoder.flushData();
    }

    /// Finalizes the stream (ignoring errors, matching Rust `Drop`) and releases scratch buffers.
    pub fn deinit(*_) {
        if (_.active) {
            _.active = false;
            const res = _.encoder.tryFinish();
            * = res;
            _.encoder.deinit();
        }
    }
}

/// Convenience helper: compresses `input` into a complete LZ4 frame using custom `FrameInfo`.
@cfg(FEATURE_FRAME)
pub fn compressFrameWithInfo(
    allocator: std.mem.Allocator,
    input: []const u8,
    info: FrameInfo,
): std.ArrayListUnmanaged(u8) {
    let writer = VecWriter.init(allocator);
    let enc = FrameEncoder<VecWriter>.withFrameInfo(allocator, info, writer);
    const wr = enc.writeData(input);
    if (!wr.is_ok) {
        enc.deinit();
        @panic("compressFrameWithInfo: write failed");
    }
    const fr = enc.tryFinish();
    if (!fr.is_ok) {
        enc.deinit();
        @panic("compressFrameWithInfo: finish failed");
    }
    const out_writer = enc.intoInner();
    return out_writer.buf;
}

/// Convenience helper: compresses `input` into a complete LZ4 frame using default `FrameInfo`.
@cfg(FEATURE_FRAME)
pub fn compressFrame(
    allocator: std.mem.Allocator,
    input: []const u8,
): std.ArrayListUnmanaged(u8) {
    return compressFrameWithInfo(allocator, input, FrameInfo.default());
}
