// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: write_encoder.cp — Buffered streaming EncoderWriter & EncoderStringWriter mirroring base64::write.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Engine } from "./engine.cp";
import {
    GeneralPurpose,
    ENGINE_STANDARD,
    ENGINE_STANDARD_NO_PAD,
    ENGINE_URL_SAFE,
    ENGINE_URL_SAFE_NO_PAD,
} from "./general_purpose.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Internal stack buffer size for `EncoderWriter` (1024 Base64 bytes).
pub const WRITER_BUF_SIZE: usize = 1024;

/// Maximum raw input bytes whose encoding fits in `WRITER_BUF_SIZE` (`1024 / 4 * 3 = 768`).
pub const WRITER_MAX_INPUT_LEN: usize = (WRITER_BUF_SIZE / 4) * 3;

/// Minimum raw input chunk size encoded in one Base64 quantum (3 bytes -> 4 Base64 bytes).
const MIN_ENCODE_CHUNK_SIZE: usize = 3;

/// Error set for `Base64Writer`, `StrConsumer`, `EncoderWriter`, and `EncoderStringWriter`.
pub err WriterErr {
    /// Destination buffer does not have sufficient capacity.
    BufferFull,
    /// Underlying writer accepted 0 bytes when progress was required.
    WriteZero,
    /// `write()` or `finish()` was invoked after `finish()` already completed.
    AlreadyFinished,
    /// Memory allocation failed while growing an output buffer.
    OutOfMemory,
    /// Generic underlying I/O failure.
    IoError,
}

/// Minimal `Write`-like byte sink abstraction for `EncoderWriter`.
pub trait Base64Writer {
    /// Attempt to write `data` to the sink, returning the number of bytes accepted.
    pub fn write(*_, data: []const u8): WriterErr!usize;

    /// Flush any buffered bytes to the underlying sink.
    pub fn flush(*_): WriterErr!void;
}

/// Abstraction around consuming UTF-8 Base64 string slices produced by `EncoderStringWriter`.
///
/// Mirrors `base64::write::StrConsumer`.
pub trait StrConsumer {
    /// Consume a valid UTF-8 Base64 chunk `buf`.
    pub fn consume(*_, buf: []const u8): WriterErr!void;
}

/// In-memory fixed-slice writer implementing `Base64Writer`, with optional per-write acceptance limit
/// to simulate partial/short writes (mirroring Rust's `ShortWriter` test harness).
pub struct SliceWriter {
    /// Destination slice.
    pub dst: []u8,
    /// Number of bytes written so far.
    pub pos: usize,
    /// Optional per-call write cap (`0` = unlimited).
    pub max_write_len: usize,

    /// Create an unlimited `SliceWriter` over `dst`.
    pub static fn new(dst: []u8): SliceWriter {
        return SliceWriter {
            dst: dst,
            pos: 0,
            max_write_len: 0,
        };
    }

    /// Create a `SliceWriter` accepting at most `limit` bytes per `write()` call.
    pub static fn withLimit(dst: []u8, limit: usize): SliceWriter {
        return SliceWriter {
            dst: dst,
            pos: 0,
            max_write_len: limit,
        };
    }

    /// Returns the bytes written so far.
    pub fn written(): []const u8 {
        return _.dst[0.._.pos];
    }

    /// Reset cursor to 0.
    pub fn clear(*_) {
        _.pos = 0;
    }
}

impl Base64Writer for SliceWriter {
    pub fn write(*_, data: []const u8): WriterErr!usize {
        if (data.len == 0) {
            return 0;
        }
        let avail = _.dst.len - _.pos;
        if (avail == 0) {
            return err.BufferFull;
        }
        let want = if (data.len < avail) data.len else avail;
        let to_copy = if (_.max_write_len > 0 && want > _.max_write_len) _.max_write_len else want;
        let i: usize = 0;
        while (i < to_copy) {
            _.dst[_.pos + i] = data[i];
            i += 1;
        }
        _.pos += to_copy;
        return to_copy;
    }

    pub fn flush(*_): WriterErr!void {
        return;
    }
}

/// Fixed-slice `StrConsumer` implementation for zero-allocation `EncoderStringWriter` usage.
pub struct SliceStrConsumer {
    /// Destination UTF-8 buffer.
    pub dst: []u8,
    /// Number of bytes consumed so far.
    pub pos: usize,

    /// Create a `SliceStrConsumer` over `dst`.
    pub static fn new(dst: []u8): SliceStrConsumer {
        return SliceStrConsumer {
            dst: dst,
            pos: 0,
        };
    }

    /// Returns the accumulated Base64 string slice.
    pub fn asStr(): []const u8 {
        return _.dst[0.._.pos];
    }
}

impl StrConsumer for SliceStrConsumer {
    pub fn consume(*_, buf: []const u8): WriterErr!void {
        if (_.pos + buf.len > _.dst.len) {
            return err.BufferFull;
        }
        let i: usize = 0;
        while (i < buf.len) {
            _.dst[_.pos + i] = buf[i];
            i += 1;
        }
        _.pos += buf.len;
    }
}

/// Heap-backed `StrConsumer` appending into an `OwnedBytes`.
///
/// Mirrors `impl StrConsumer for String` in `base64::write::encoder_string_writer`.
@cfg(FEATURE_ALLOC)
pub struct StringConsumer {
    /// Allocator used for buffer growth.
    pub alloc: std.mem.Allocator,
    /// Target UTF-8 byte buffer.
    pub list: *OwnedBytes,

    /// Construct a `StringConsumer` targeting `list`.
    pub static fn new(alloc: std.mem.Allocator, list: *OwnedBytes): StringConsumer {
        return StringConsumer {
            alloc: alloc,
            list: list,
        };
    }

    /// Returns the accumulated UTF-8 Base64 slice.
    pub fn asStr(): []const u8 {
        return _.list.items;
    }
}

@cfg(FEATURE_ALLOC)
impl StrConsumer for StringConsumer {
    pub fn consume(*_, buf: []const u8): WriterErr!void {
        _.list.appendSlice(buf) catch return err.OutOfMemory;
    }
}

/// A `Base64Writer` that Base64-encodes incoming bytes before delegating to a `SliceWriter`.
///
/// Mirrors `base64::write::EncoderWriter<'e, E, W>`:
/// - Buffers 1..2 leftover raw bytes in `extra_input` across arbitrary `write()` boundaries.
/// - Buffers up to 1024 encoded bytes in `output` to handle partial delegate writes cleanly.
/// - `flush()` flushes encoded complete triples without prematurely emitting final padding.
/// - `finish()` encodes any remaining 1..2 raw bytes with optional padding and returns the delegate.
@cfg(FEATURE_STD)
pub struct EncoderWriter {
    /// Base64 encoding engine.
    pub engine: GeneralPurpose,
    /// Delegate byte writer.
    pub delegate: SliceWriter,
    /// Partial raw input triple (0..2 bytes) carried across `write()` calls.
    extra_input: [3]u8,
    /// Number of occupied bytes in `extra_input` (`0..2`).
    pub extra_input_occupied_len: usize,
    /// Encoded output buffer holding bytes not yet accepted by `delegate`.
    output: [1024]u8,
    /// Number of pending encoded bytes in `output[0..output_occupied_len]`.
    pub output_occupied_len: usize,
    /// Set to `true` once `finish()` completes successfully.
    pub finished: bool,

    /// Create a new `EncoderWriter` delegating to `delegate` with `engine`.
    pub static fn new(delegate: SliceWriter, engine: GeneralPurpose): EncoderWriter {
        return EncoderWriter {
            engine: engine,
            delegate: delegate,
            extra_input: [0; 3],
            extra_input_occupied_len: 0,
            output: [0; 1024],
            output_occupied_len: 0,
            finished: false,
        };
    }

    /// Write as much of `output[0..current_output_len]` as `delegate` accepts, shifting any
    /// unwritten tail back to index 0 and updating `output_occupied_len`.
    fn writeToDelegate(*_, current_output_len: usize): WriterErr!void {
        let consumed = _.delegate.write(_.output[0..current_output_len])?;
        if (consumed < current_output_len) {
            let rem = current_output_len - consumed;
            let i: usize = 0;
            while (i < rem) {
                _.output[i] = _.output[consumed + i];
                i += 1;
            }
            _.output_occupied_len = rem;
        } else {
            _.output_occupied_len = 0;
        }
    }

    /// Drain all pending encoded bytes in `output` to `delegate`.
    fn writeAllEncodedOutput(*_): WriterErr!void {
        while (_.output_occupied_len > 0) {
            let cur = _.output_occupied_len;
            _.writeToDelegate(cur)?;
            if (_.output_occupied_len == cur) {
                return err.WriteZero;
            }
        }
    }

    /// Encode and flush all remaining buffered input (1..2 trailing bytes + padding).
    fn writeFinalLeftovers(*_): WriterErr!void {
        if (_.finished) {
            return;
        }
        _.writeAllEncodedOutput()?;
        if (_.extra_input_occupied_len > 0) {
            let encoded_len = _.engine.encodeSlice(
                _.extra_input[0.._.extra_input_occupied_len],
                _.output[0..WRITER_BUF_SIZE],
            ) catch return err.BufferFull;
            _.output_occupied_len = encoded_len;
            _.writeAllEncodedOutput()?;
            _.extra_input_occupied_len = 0;
        }
    }

    /// Write the entire `input` slice, looping over partial writes and buffered drains.
    pub fn writeAll(*_, input: []const u8): WriterErr!void {
        if (_.finished) {
            return err.AlreadyFinished;
        }
        let offset: usize = 0;
        while (offset < input.len) {
            if (_.output_occupied_len > 0) {
                _.writeAllEncodedOutput()?;
            }
            let n = _.write(input[offset..])?;
            offset += n;
        }
    }

    /// Finalize encoding (flushing any 1..2 leftover raw bytes and padding) and return `delegate`.
    pub fn finish(*_): WriterErr!SliceWriter {
        if (_.finished) {
            return err.AlreadyFinished;
        }
        _.writeFinalLeftovers()?;
        _.finished = true;
        return _.delegate;
    }

    /// Unwrap this `EncoderWriter` without flushing remaining partial input.
    pub fn intoInner(*_): WriterErr!SliceWriter {
        if (_.finished) {
            return err.AlreadyFinished;
        }
        _.finished = true;
        return _.delegate;
    }
}

@cfg(FEATURE_STD)
impl Base64Writer for EncoderWriter {
    pub fn write(*_, input: []const u8): WriterErr!usize {
        if (_.finished) {
            return err.AlreadyFinished;
        }
        if (input.len == 0) {
            return 0;
        }

        // First drain any leftover encoded output from a previous partial delegate write.
        if (_.output_occupied_len > 0) {
            let cur = _.output_occupied_len;
            _.writeToDelegate(cur)?;
            return 0;
        }

        let extra_input_read_len: usize = 0;
        let orig_extra_len = _.extra_input_occupied_len;
        let encoded_size: usize = 0;
        let max_input_len: usize = WRITER_MAX_INPUT_LEN;
        let work_input = input;

        if (_.extra_input_occupied_len > 0) {
            if (work_input.len + _.extra_input_occupied_len >= MIN_ENCODE_CHUNK_SIZE) {
                extra_input_read_len = MIN_ENCODE_CHUNK_SIZE - _.extra_input_occupied_len;
                let i: usize = 0;
                while (i < extra_input_read_len) {
                    _.extra_input[_.extra_input_occupied_len + i] = work_input[i];
                    i += 1;
                }
                * = _.engine.internalEncode(_.extra_input[0..MIN_ENCODE_CHUNK_SIZE], _.output[0..WRITER_BUF_SIZE]);
                work_input = work_input[extra_input_read_len..];
                _.extra_input_occupied_len = 0;
                encoded_size = 4;
                max_input_len = WRITER_MAX_INPUT_LEN - MIN_ENCODE_CHUNK_SIZE;
            } else {
                // Both extra and input have length 1.
                _.extra_input[_.extra_input_occupied_len] = work_input[0];
                _.extra_input_occupied_len += 1;
                return 1;
            }
        } else if (work_input.len < MIN_ENCODE_CHUNK_SIZE) {
            let i: usize = 0;
            while (i < work_input.len) {
                _.extra_input[i] = work_input[i];
                i += 1;
            }
            _.extra_input_occupied_len = work_input.len;
            return work_input.len;
        }

        let complete_chunks_len = work_input.len - (work_input.len % MIN_ENCODE_CHUNK_SIZE);
        let chunks_to_encode = if (complete_chunks_len < max_input_len) complete_chunks_len else max_input_len;

        encoded_size += _.engine.internalEncode(
            work_input[0..chunks_to_encode],
            _.output[encoded_size..WRITER_BUF_SIZE],
        );

        _.writeToDelegate(encoded_size) catch |e| {
            _.extra_input_occupied_len = orig_extra_len;
            return e;
        };

        return extra_input_read_len + chunks_to_encode;
    }

    pub fn flush(*_): WriterErr!void {
        if (_.finished) {
            return err.AlreadyFinished;
        }
        _.writeAllEncodedOutput()?;
        _.delegate.flush()?;
    }
}

/// A `Base64Writer` that encodes data and accumulates valid UTF-8 Base64 output into a `SliceStrConsumer`.
///
/// Mirrors `base64::write::EncoderStringWriter`.
@cfg(FEATURE_STD)
pub struct EncoderStringWriter {
    /// Internal `EncoderWriter` backed by the consumer's buffer.
    encoder: EncoderWriter,

    /// Create an `EncoderStringWriter` appending into `consumer` with `engine`.
    pub static fn fromConsumer(consumer: SliceStrConsumer, engine: GeneralPurpose): EncoderStringWriter {
        let sw = SliceWriter {
            dst: consumer.dst,
            pos: consumer.pos,
            max_write_len: 0,
        };
        return EncoderStringWriter {
            encoder: EncoderWriter.new(sw, engine),
        };
    }

    /// Write all bytes of `input`, encoding into the underlying consumer.
    pub fn writeAll(*_, input: []const u8): WriterErr!void {
        _.encoder.writeAll(input)?;
    }

    /// Finalize encoding (including trailing padding) and return the completed `SliceStrConsumer`.
    pub fn intoInner(*_): WriterErr!SliceStrConsumer {
        let sw = _.encoder.finish()?;
        return SliceStrConsumer {
            dst: sw.dst,
            pos: sw.pos,
        };
    }
}

@cfg(FEATURE_STD)
impl Base64Writer for EncoderStringWriter {
    pub fn write(*_, data: []const u8): WriterErr!usize {
        return _.encoder.write(data);
    }

    pub fn flush(*_): WriterErr!void {
        _.encoder.flush()?;
    }
}

/// Self-verification suite mirroring `base64::write::encoder_tests` and `encoder_string_writer::tests`.
@cfg(FEATURE_STD)
pub fn verifyWriteEncoderSuite(): bool {
    // 1. Basic writeAll + finish: "asdf" -> "YXNkZg=="
    let out0: [32]u8 = [0; 32];
    let ew0 = EncoderWriter.new(SliceWriter.new(out0[0..32]), ENGINE_STANDARD);
    ew0.writeAll("asdf") catch return false;
    let sw0 = ew0.finish() catch return false;
    if (!std.mem.eql(u8, sw0.written(), "YXNkZg==")) return false;

    // 2. Empty input produces empty output
    let ew_empty = EncoderWriter.new(SliceWriter.new(out0[0..32]), ENGINE_STANDARD);
    let sw_empty = ew_empty.finish() catch return false;
    if (sw_empty.written().len != 0) return false;

    // 3. Flush does NOT emit premature padding
    let ew_flush = EncoderWriter.new(SliceWriter.new(out0[0..32]), ENGINE_STANDARD);
    ew_flush.writeAll("a") catch return false;
    ew_flush.flush() catch return false;
    ew_flush.writeAll("s") catch return false;
    ew_flush.flush() catch return false;
    ew_flush.writeAll("df") catch return false;
    let sw_flush = ew_flush.finish() catch return false;
    if (!std.mem.eql(u8, sw_flush.written(), "YXNkZg==")) return false;

    // 4. Write after finish returns AlreadyFinished
    let saw_after_finish = false;
    * = ew_flush.write("x") catch {
        saw_after_finish = true;
    };
    if (!saw_after_finish) return false;

    // 5. Multi-KB test across short/trickle delegate writers (limits: 0, 1, 2, 3, 4, 7, 19)
    let raw: [1600]u8 = [0; 1600];
    let i: usize = 0;
    while (i < 1600) {
        raw[i] = ((i * 97 + 23) & 0xFF) as u8;
        i += 1;
    }
    let expected: [2200]u8 = [0; 2200];
    let exp_len = ENGINE_STANDARD.encodeSlice(raw[0..1600], expected[0..2200]) catch return false;

    let limits: [7]usize = [0, 1, 2, 3, 4, 7, 19];
    let actual: [2200]u8 = [0; 2200];
    let l_idx: usize = 0;
    while (l_idx < 7) {
        let ew = EncoderWriter.new(SliceWriter.withLimit(actual[0..2200], limits[l_idx]), ENGINE_STANDARD);
        let pos: usize = 0;
        while (pos < 1600) {
            let step = ((pos % 13) + 1);
            let rem = 1600 - pos;
            let take = if (step < rem) step else rem;
            ew.writeAll(raw[pos..pos + take]) catch return false;
            pos += take;
        }
        let sw = ew.finish() catch return false;
        if (!std.mem.eql(u8, sw.written(), expected[0..exp_len])) return false;
        l_idx += 1;
    }

    // 6. EncoderStringWriter with prefix + split writes (mirroring encoder_string_writer.rs)
    let str_buf: [64]u8 = [0; 64];
    let pref = "base64: ";
    let p: usize = 0;
    while (p < pref.len) {
        str_buf[p] = pref[p];
        p += 1;
    }
    let consumer = SliceStrConsumer {
        dst: str_buf[0..64],
        pos: pref.len,
    };
    let esw = EncoderStringWriter.fromConsumer(consumer, ENGINE_STANDARD);
    esw.writeAll("as") catch return false;
    esw.writeAll("df") catch return false;
    let done_consumer = esw.intoInner() catch return false;
    if (!std.mem.eql(u8, done_consumer.asStr(), "base64: YXNkZg==")) return false;

    // 7. No-pad EncoderStringWriter
    let np_buf: [64]u8 = [0; 64];
    let esw_np = EncoderStringWriter.fromConsumer(SliceStrConsumer.new(np_buf[0..64]), ENGINE_URL_SAFE_NO_PAD);
    esw_np.writeAll("asdf") catch return false;
    let done_np = esw_np.intoInner() catch return false;
    if (!std.mem.eql(u8, done_np.asStr(), "YXNkZg")) return false;

    return true;
}
