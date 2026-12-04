// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Frame Format streaming decompressor (1:1 port of Rust `lz4_flex::frame::decompress`).
///
/// Implements `FrameDecoder<R>` supporting standard LZ4 frames, legacy 8 MiB frames,
/// skippable frame detection, independent and linked block modes, per-block and content
/// XXH32 checksum verification via `cap:xxhash`, `content_size` verification, and both
/// `Read` and `BufRead`-style streaming interfaces.

import { readU32LE } from "cap:bin";
import { xxh32, Xxh32Stream } from "cap:xxhash";
import { SliceSink, vecSinkForDecompression } from "../sink.cp";
import { WINDOW_SIZE } from "../block/types.cp";
import { decompressInternal } from "../block/decompress_safe.cp";
import {
    FrameError,
    FrameUnitResult,
    FrameSizeResult,
    BufSliceResult,
    SliceReader,
} from "./error.cp";
import {
    BlockInfo,
    BlockMode,
    FrameInfo,
    LZ4F_LEGACY_MAGIC_NUMBER,
    MAGIC_NUMBER_SIZE,
    MAX_FRAME_INFO_SIZE,
    MIN_FRAME_INFO_SIZE,
} from "./header.cp";

/// Compile-time feature flag mirroring Cargo `frame`.
pub const FEATURE_FRAME: bool = true;

/// Resizes `v` to at least `end` bytes (zero-filling newly added bytes) and returns the
/// mutable slice `v.items[start..end]`.
///
/// Mirrors `lz4_flex::frame::decompress::vec_resize_and_get_mut`.
pub fn vecResizeAndGetMut(
    allocator: std.mem.Allocator,
    v: *std.ArrayListUnmanaged(u8),
    start: usize,
    end: usize,
): []u8 {
    if (end > v.items.len) {
        const old_len = v.items.len;
        v.resize(allocator, end) catch @panic("vecResizeAndGetMut: out of memory");
        if (end > old_len) {
            @memset(v.items[old_len..end], 0);
        }
    }
    return v.items[start..end];
}

/// Result of reading a 32-bit little-endian checksum from the underlying reader.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ChecksumResult {
    /// True on success.
    pub is_ok: bool,
    /// Decoded 32-bit checksum when `is_ok == true`.
    pub value: u32 = 0,
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.blockChecksumError(),

    /// Creates a successful `ChecksumResult`.
    pub static fn ok(v: u32): ChecksumResult {
        return ChecksumResult{ is_ok: true, value: v };
    }

    /// Creates a failed `ChecksumResult`.
    pub static fn fail(e: FrameError): ChecksumResult {
        return ChecksumResult{ is_ok: false, err: e };
    }
}

/// Result of one-shot `decompressFrame` returning owned bytes or `FrameError`.
@cfg(FEATURE_FRAME)
@[Debug]
pub struct DecompressFrameResult {
    /// True on success.
    pub is_ok: bool,
    /// Decompressed bytes when `is_ok == true`.
    pub data: std.ArrayListUnmanaged(u8) = .empty,
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.wrongMagicNumber(),

    /// Creates a successful `DecompressFrameResult`.
    pub static fn ok(data: std.ArrayListUnmanaged(u8)): DecompressFrameResult {
        return DecompressFrameResult{ is_ok: true, data: data };
    }

    /// Creates a failed `DecompressFrameResult`.
    pub static fn fail(e: FrameError): DecompressFrameResult {
        return DecompressFrameResult{ is_ok: false, err: e };
    }
}

/// A streaming reader for decompressing the official LZ4 Frame Format.
///
/// Wraps any reader `R` providing `read(buf)` and `readExact(buf)`.
/// Supports multi-frame concatenated streams, linked blocks, legacy 8 MiB frames,
/// block/content XXH32 checksum verification, and buffered reading (`fillBuf` / `consume`).
///
/// Mirrors `lz4_flex::frame::FrameDecoder<R>`.
@cfg(FEATURE_FRAME)
@[Debug]
pub struct FrameDecoder<R> {
    /// Allocator for internal `src` and `dst` buffers.
    pub allocator: std.mem.Allocator,
    /// Underlying byte reader.
    pub r: R,
    /// Active frame metadata (`null` between frames or before first frame).
    pub current_frame_info: FrameInfo?,
    /// Streaming XXH32 content hasher.
    pub content_hasher: Xxh32Stream,
    /// Total decompressed bytes produced in the current frame.
    pub content_len: u64,
    /// Compressed block read buffer.
    pub src: std.ArrayListUnmanaged(u8),
    /// Decompressed output buffer (includes sliding window prefix / ext_dict in `Linked` mode).
    pub dst: std.ArrayListUnmanaged(u8),
    /// Offset in `dst` where the external dictionary window starts.
    pub ext_dict_offset: usize,
    /// Length of the external dictionary window in `dst`.
    pub ext_dict_len: usize,
    /// Start index in `dst` of unread decompressed bytes.
    pub dst_start: usize,
    /// End index in `dst` of unread decompressed bytes.
    pub dst_end: usize,

    /// Creates a new `FrameDecoder` wrapping `rdr`.
    ///
    /// Mirrors `FrameDecoder::new`.
    pub static fn init(allocator: std.mem.Allocator, rdr: R): FrameDecoder<R> {
        return FrameDecoder<R>{
            allocator: allocator,
            r: rdr,
            current_frame_info: null,
            content_hasher: Xxh32Stream.init(0),
            content_len: 0,
            src: .empty,
            dst: .empty,
            ext_dict_offset: 0,
            ext_dict_len: 0,
            dst_start: 0,
            dst_end: 0,
        };
    }

    /// Releases internal scratch buffers owned by the decoder.
    pub fn deinit(*_) {
        _.src.deinit(_.allocator);
        _.dst.deinit(_.allocator);
    }

    /// Returns a read-only pointer to the underlying reader.
    ///
    /// Mirrors `FrameDecoder::get_ref`.
    pub fn getRef(*_): *const R {
        return &_.r;
    }

    /// Returns a mutable pointer to the underlying reader.
    ///
    /// Mirrors `FrameDecoder::get_mut`.
    pub fn getMut(*_): *R {
        return &_.r;
    }

    /// Releases internal buffers and returns the underlying reader.
    ///
    /// Mirrors `FrameDecoder::into_inner`.
    pub fn intoInner(*_): R {
        _.src.deinit(_.allocator);
        _.dst.deinit(_.allocator);
        return _.r;
    }

    /// Reads a 4-byte little-endian XXH32 checksum from `r`.
    fn readChecksum(*_): ChecksumResult {
        let buf: [4]u8 = [0; 4];
        const rr = _.r.readExact(buf[0..4]);
        if (!rr.is_ok) {
            return ChecksumResult.fail(rr.err);
        }
        return ChecksumResult.ok(readU32LE(buf[0..4], 0) ?? 0);
    }

    /// Verifies that the XXH32 checksum of `data` equals `expected_checksum`.
    static fn checkBlockChecksum(data: []const u8, expected_checksum: u32): FrameUnitResult {
        const calc = xxh32(data, 0);
        if (calc != expected_checksum) {
            return FrameUnitResult.fail(FrameError.blockChecksumError());
        }
        return FrameUnitResult.ok();
    }

    /// Reads and validates the next LZ4 frame header from `r`.
    /// Returns `0` on clean EOF before a frame starts, or header byte length on success.
    fn readFrameInfo(*_): FrameSizeResult {
        let buffer: [MAX_FRAME_INFO_SIZE]u8 = [0; MAX_FRAME_INFO_SIZE];

        const first_read = _.r.read(buffer[0..MAGIC_NUMBER_SIZE]);
        if (!first_read.is_ok) {
            return first_read;
        }
        if (first_read.value == 0) {
            return FrameSizeResult.ok(0);
        }
        if (first_read.value < MAGIC_NUMBER_SIZE) {
            const rem_magic = _.r.readExact(buffer[first_read.value..MAGIC_NUMBER_SIZE]);
            if (!rem_magic.is_ok) {
                return FrameSizeResult.fail(rem_magic.err);
            }
        }

        const magic_num = readU32LE(buffer[0..MAGIC_NUMBER_SIZE], 0) ?? 0;
        if (magic_num != LZ4F_LEGACY_MAGIC_NUMBER) {
            const min_read = _.r.read(buffer[MAGIC_NUMBER_SIZE..MIN_FRAME_INFO_SIZE]);
            if (!min_read.is_ok) {
                return min_read;
            }
            if (min_read.value == 0) {
                return FrameSizeResult.ok(0);
            }
            if (MAGIC_NUMBER_SIZE + min_read.value < MIN_FRAME_INFO_SIZE) {
                const rem_min = _.r.readExact(buffer[(MAGIC_NUMBER_SIZE + min_read.value)..MIN_FRAME_INFO_SIZE]);
                if (!rem_min.is_ok) {
                    return FrameSizeResult.fail(rem_min.err);
                }
            }
        }

        const req_res = FrameInfo.readSize(buffer[0..MIN_FRAME_INFO_SIZE]);
        if (!req_res.is_ok) {
            return req_res;
        }
        const required = req_res.value;
        if (required != MIN_FRAME_INFO_SIZE && required != MAGIC_NUMBER_SIZE) {
            const extra_res = _.r.readExact(buffer[MIN_FRAME_INFO_SIZE..required]);
            if (!extra_res.is_ok) {
                return FrameSizeResult.fail(extra_res.err);
            }
        }

        const fi_res = FrameInfo.read(buffer[0..required]);
        if (!fi_res.is_ok) {
            return FrameSizeResult.fail(fi_res.err);
        }
        const frame_info = fi_res.value;
        if (frame_info.dict_id != null) {
            return FrameSizeResult.fail(FrameError.dictionaryNotSupported());
        }

        const max_block_size = frame_info.block_size.getSize();
        const dst_size: usize = if (frame_info.block_mode == .Linked) {
            max_block_size * 2 + WINDOW_SIZE
        } else {
            max_block_size
        };

        _.src.items.len = 0;
        _.dst.items.len = 0;
        _.src.ensureTotalCapacityPrecise(_.allocator, max_block_size) catch @panic("FrameDecoder: out of memory");
        _.dst.ensureTotalCapacityPrecise(_.allocator, dst_size) catch @panic("FrameDecoder: out of memory");

        _.current_frame_info = frame_info;
        _.content_hasher.reset(0);
        _.content_len = 0;
        _.ext_dict_len = 0;
        _.dst_start = 0;
        _.dst_end = 0;
        return FrameSizeResult.ok(required);
    }

    /// Reads and decompresses the next data block (or EndMark) in the current frame.
    fn readBlock(*_): FrameSizeResult {
        const frame_info = _.current_frame_info.?;
        const max_block_size = frame_info.block_size.getSize();

        if (frame_info.block_mode == .Linked) {
            if (_.dst_start + max_block_size > _.dst.capacity) {
                _.ext_dict_offset = _.dst_start - WINDOW_SIZE;
                _.ext_dict_len = WINDOW_SIZE;
                _.dst_start = 0;
                _.dst_end = 0;
            } else if (_.dst_start + _.ext_dict_len > WINDOW_SIZE) {
                const excess = _.dst_start + _.ext_dict_len - WINDOW_SIZE;
                const delta = if (_.ext_dict_len < excess) _.ext_dict_len else excess;
                _.ext_dict_offset += delta;
                _.ext_dict_len -= delta;
            }
        } else {
            _.dst_start = 0;
            _.dst_end = 0;
        }

        let hdr_buf: [4]u8 = [0; 4];
        const hr = _.r.readExact(hdr_buf[0..4]);
        if (!hr.is_ok) {
            if (hr.err.kind == .IoError && hr.err.io_kind == .UnexpectedEof) {
                return FrameSizeResult.ok(0);
            }
            return FrameSizeResult.fail(hr.err);
        }

        const bi_res = BlockInfo.read(hdr_buf[0..4]);
        if (!bi_res.is_ok) {
            return FrameSizeResult.fail(bi_res.err);
        }
        const block_info = bi_res.value;

        match (block_info.kind) {
            .Uncompressed => {
                const len: usize = @as(usize, block_info.len);
                if (len > max_block_size) {
                    return FrameSizeResult.fail(FrameError.blockTooBig());
                }
                const target = vecResizeAndGetMut(_.allocator, &_.dst, _.dst_start, _.dst_start + len);
                const rr = _.r.readExact(target);
                if (!rr.is_ok) {
                    return FrameSizeResult.fail(rr.err);
                }
                if (frame_info.block_checksums) {
                    const cs = _.readChecksum();
                    if (!cs.is_ok) {
                        return FrameSizeResult.fail(cs.err);
                    }
                    const chk = FrameDecoder<R>.checkBlockChecksum(
                        _.dst.items[_.dst_start..(_.dst_start + len)],
                        cs.value,
                    );
                    if (!chk.is_ok) {
                        return FrameSizeResult.fail(chk.err);
                    }
                }
                _.dst_end += len;
                _.content_len += @as(u64, len);
            }
            .Compressed => {
                const len: usize = @as(usize, block_info.len);
                if (len > max_block_size) {
                    return FrameSizeResult.fail(FrameError.blockTooBig());
                }
                const src_slice = vecResizeAndGetMut(_.allocator, &_.src, 0, len);
                const rr = _.r.readExact(src_slice);
                if (!rr.is_ok) {
                    return FrameSizeResult.fail(rr.err);
                }
                if (frame_info.block_checksums) {
                    const cs = _.readChecksum();
                    if (!cs.is_ok) {
                        return FrameSizeResult.fail(cs.err);
                    }
                    const chk = FrameDecoder<R>.checkBlockChecksum(_.src.items[0..len], cs.value);
                    if (!chk.is_ok) {
                        return FrameSizeResult.fail(chk.err);
                    }
                }

                const with_dict_mode = (frame_info.block_mode == .Linked && _.ext_dict_len != 0);
                let decomp_size: usize = 0;
                if (with_dict_mode) {
                    const head = _.dst.items[0.._.ext_dict_offset];
                    const ext_dict = _.dst.items[_.ext_dict_offset..(_.ext_dict_offset + _.ext_dict_len)];
                    let sink = SliceSink.init(head, _.dst_start);
                    const dr = decompressInternal(_.src.items[0..len], &sink, ext_dict, true);
                    if (!dr.is_ok) {
                        return FrameSizeResult.fail(FrameError.decompressionError(dr.err));
                    }
                    decomp_size = dr.value;
                } else {
                    let sink = vecSinkForDecompression(
                        _.allocator,
                        &_.dst,
                        0,
                        _.dst_start,
                        _.dst_start + max_block_size,
                    );
                    const dr = decompressInternal(_.src.items[0..len], &sink, "", false);
                    if (!dr.is_ok) {
                        return FrameSizeResult.fail(FrameError.decompressionError(dr.err));
                    }
                    decomp_size = dr.value;
                }

                _.dst_end += decomp_size;
                _.content_len += @as(u64, decomp_size);
            }
            .EndMark => {
                if (frame_info.content_size != null) {
                    const expected = frame_info.content_size.?;
                    if (_.content_len != expected) {
                        return FrameSizeResult.fail(FrameError.contentLengthError(expected, _.content_len));
                    }
                }
                if (frame_info.content_checksum) {
                    const cs = _.readChecksum();
                    if (!cs.is_ok) {
                        return FrameSizeResult.fail(cs.err);
                    }
                    const calc = _.content_hasher.digest();
                    if (calc != cs.value) {
                        return FrameSizeResult.fail(FrameError.contentChecksumError());
                    }
                }
                _.current_frame_info = null;
                return FrameSizeResult.ok(0);
            }
        }

        if (frame_info.content_checksum) {
            _.content_hasher.update(_.dst.items[_.dst_start.._.dst_end]);
        }

        return FrameSizeResult.ok(_.dst_end - _.dst_start);
    }

    /// Reads the frame header if needed, then decodes the next block.
    fn readMore(*_): FrameSizeResult {
        if (_.current_frame_info == null) {
            const fi = _.readFrameInfo();
            if (!fi.is_ok || fi.value == 0) {
                return fi;
            }
        }
        return _.readBlock();
    }

    /// Reads decompressed bytes into `buf`, returning the number of bytes written (`0` at EOF).
    ///
    /// Mirrors `io::Read::read` for `FrameDecoder`.
    pub fn readData(*_, buf: []u8): FrameSizeResult {
        while (true) {
            if (_.dst_start < _.dst_end) {
                const avail = _.dst_end - _.dst_start;
                const read_len = if (avail < buf.len) avail else buf.len;
                const dst_read_end = _.dst_start + read_len;
                if (read_len > 0) {
                    @memcpy(buf[0..read_len], _.dst.items[_.dst_start..dst_read_end]);
                }
                _.dst_start = dst_read_end;
                return FrameSizeResult.ok(read_len);
            }
            const more = _.readMore();
            if (!more.is_ok) {
                return more;
            }
            if (more.value == 0) {
                return FrameSizeResult.ok(0);
            }
        }
    }

    /// Returns the buffered unread decompressed bytes, decoding another block if empty.
    ///
    /// Mirrors `io::BufRead::fill_buf` for `FrameDecoder`.
    pub fn fillBuf(*_): BufSliceResult {
        if (_.dst_start == _.dst_end) {
            const more = _.readMore();
            if (!more.is_ok) {
                return BufSliceResult.fail(more.err);
            }
        }
        return BufSliceResult.ok(_.dst.items[_.dst_start.._.dst_end]);
    }

    /// Marks `amt` bytes as consumed from the internal decompressed buffer.
    ///
    /// Mirrors `io::BufRead::consume` for `FrameDecoder`.
    pub fn consume(*_, amt: usize) {
        if (amt > _.dst_end - _.dst_start) {
            @panic("FrameDecoder.consume: amt exceeds available buffered bytes");
        }
        _.dst_start += amt;
    }

    /// Reads all remaining decompressed bytes from the stream and appends them to `out_buf`.
    ///
    /// Mirrors `io::Read::read_to_end` for `FrameDecoder`.
    pub fn readToEnd(*_, out_buf: *std.ArrayListUnmanaged(u8)): FrameSizeResult {
        let written: usize = 0;
        while (true) {
            const fb = _.fillBuf();
            if (!fb.is_ok) {
                if (fb.err.kind == .IoError && fb.err.io_kind == .Interrupted) {
                    continue;
                }
                return FrameSizeResult.fail(fb.err);
            }
            if (fb.data.len == 0) {
                return FrameSizeResult.ok(written);
            }
            out_buf.appendSlice(_.allocator, fb.data) catch {
                return FrameSizeResult.fail(FrameError.ioError(.Other));
            };
            const len = fb.data.len;
            _.consume(len);
            written += len;
        }
    }
}

/// Convenience helper: decompresses a complete LZ4 frame byte slice into an owned byte list.
@cfg(FEATURE_FRAME)
pub fn decompressFrame(
    allocator: std.mem.Allocator,
    input: []const u8,
): DecompressFrameResult {
    let reader = SliceReader.init(input);
    let decoder = FrameDecoder<SliceReader>.init(allocator, reader);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    const res = decoder.readToEnd(&out);
    decoder.deinit();
    if (!res.is_ok) {
        out.deinit(allocator);
        return DecompressFrameResult.fail(res.err);
    }
    return DecompressFrameResult.ok(out);
}
