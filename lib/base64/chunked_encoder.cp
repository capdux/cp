// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: chunked_encoder.cp — Zero-allocation 1024-byte stack-buffered ChunkedEncoder and Sink trait.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { ALPHABET_STANDARD, PAD_BYTE } from "./alphabet.cp";
import { Engine, addPadding } from "./engine.cp";
import {
    GeneralPurpose,
    GeneralPurposeConfig,
    CONFIG_PAD,
    CONFIG_NO_PAD,
    ENGINE_STANDARD,
    ENGINE_URL_SAFE_NO_PAD,
} from "./general_purpose.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Stack buffer size (in Base64 bytes) used by `ChunkedEncoder`.
pub const CHUNKED_BUF_SIZE: usize = 1024;

/// Number of raw input bytes encoded per chunk (`1024 / 4 * 3 = 768`).
pub const CHUNKED_INPUT_SIZE: usize = (CHUNKED_BUF_SIZE / 4) * 3;

/// Error set for `Sink` implementations receiving encoded Base64 chunks.
pub err SinkErr {
    /// Destination buffer did not have enough space for the encoded chunk.
    BufferFull,
    /// Memory allocation failed while growing the sink.
    OutOfMemory,
    /// Underlying I/O or formatting error.
    WriteFailed,
}

/// Output mechanism for `ChunkedEncoder`'s encoded Base64 chunks.
///
/// Mirrors `base64::chunked_encoder::Sink`.
pub trait Sink {
    /// Handle a chunk of encoded Base64 data (guaranteed valid ASCII / UTF-8 bytes).
    pub fn writeEncodedBytes(*_, encoded: []const u8): SinkErr!void;
}

/// A `Sink` that appends encoded Base64 bytes into an `OwnedBytes`.
///
/// Mirrors `base64::chunked_encoder::StringSink`.
@cfg(FEATURE_ALLOC)
pub struct StringSink {
    /// Allocator used when growing `buf`.
    pub alloc: std.mem.Allocator,
    /// Target byte list receiving UTF-8 Base64 output.
    pub buf: *OwnedBytes,

    /// Construct a `StringSink` targeting `buf` with `alloc`.
    pub static fn new(alloc: std.mem.Allocator, buf: *OwnedBytes): StringSink {
        return StringSink {
            alloc: alloc,
            buf: buf,
        };
    }

    /// Returns the number of bytes currently accumulated in the target list.
    pub fn len(): usize {
        return _.buf.items.len;
    }
}

@cfg(FEATURE_ALLOC)
impl Sink for StringSink {
    pub fn writeEncodedBytes(*_, encoded: []const u8): SinkErr!void {
        _.buf.appendSlice(encoded) catch return err.OutOfMemory;
    }
}

/// A zero-allocation `Sink` that writes encoded Base64 bytes into a fixed caller slice.
pub struct SliceSink {
    /// Destination buffer.
    pub dst: []u8,
    /// Number of bytes written so far.
    pub written: usize,

    /// Construct a `SliceSink` over `dst`.
    pub static fn new(dst: []u8): SliceSink {
        return SliceSink {
            dst: dst,
            written: 0,
        };
    }

    /// Returns the slice of bytes written so far.
    pub fn writtenSlice(): []const u8 {
        return _.dst[0.._.written];
    }

    /// Returns remaining free capacity in bytes.
    pub fn remaining(): usize {
        return _.dst.len - _.written;
    }

    /// Reset write cursor to 0.
    pub fn reset(*_) {
        _.written = 0;
    }
}

impl Sink for SliceSink {
    pub fn writeEncodedBytes(*_, encoded: []const u8): SinkErr!void {
        if (_.written + encoded.len > _.dst.len) {
            return err.BufferFull;
        }
        let i: usize = 0;
        while (i < encoded.len) {
            _.dst[_.written + i] = encoded[i];
            i += 1;
        }
        _.written += encoded.len;
    }
}

/// A `Sink` that discards bytes while tracking total encoded byte count and chunk count.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CountingSink {
    /// Total encoded bytes observed.
    pub total_bytes: usize,
    /// Total number of `writeEncodedBytes` calls observed.
    pub chunks_seen: usize,
    /// FNV-1a 64-bit checksum of all emitted bytes for integrity testing.
    pub checksum: u64,

    /// Create a new zeroed `CountingSink`.
    pub static fn new(): CountingSink {
        return CountingSink {
            total_bytes: 0,
            chunks_seen: 0,
            checksum: 14695981039346656037,
        };
    }
}

impl Sink for CountingSink {
    pub fn writeEncodedBytes(*_, encoded: []const u8): SinkErr!void {
        _.total_bytes += encoded.len;
        _.chunks_seen += 1;
        let i: usize = 0;
        while (i < encoded.len) {
            _.checksum = (_.checksum ^ (encoded[i] as u64)) *% 1099511628211;
            i += 1;
        }
    }
}

/// A Base64 encoder that emits encoded bytes in fixed 1024-byte stack-buffered chunks
/// without heap allocation.
///
/// Mirrors `base64::chunked_encoder::ChunkedEncoder`.
@[Copy, Clone, Debug]
pub struct ChunkedEncoder {
    /// Underlying `GeneralPurpose` engine used to encode each chunk.
    pub engine: GeneralPurpose,

    /// Create a `ChunkedEncoder` using `engine`.
    pub static fn new(engine: GeneralPurpose): ChunkedEncoder {
        return ChunkedEncoder { engine: engine };
    }

    /// Encode `bytes` into `StringSink` in 768-byte raw / 1024-byte Base64 chunks.
    @cfg(FEATURE_ALLOC)
    pub fn encodeToStringSink(bytes: []const u8, sink: *StringSink): SinkErr!void {
        let buf: [1024]u8 = [0; 1024];
        let offset: usize = 0;
        while (offset < bytes.len) {
            let rem = bytes.len - offset;
            let take = if (rem < CHUNKED_INPUT_SIZE) rem else CHUNKED_INPUT_SIZE;
            let chunk = bytes[offset..offset + take];
            let len = _.engine.internalEncode(chunk, buf[0..CHUNKED_BUF_SIZE]);
            if (take != CHUNKED_INPUT_SIZE && _.engine.encodePadding()) {
                len += addPadding(len, buf[len..CHUNKED_BUF_SIZE]);
            }
            sink.writeEncodedBytes(buf[0..len])?;
            offset += take;
        }
    }

    /// Encode `bytes` into `SliceSink` in 768-byte raw / 1024-byte Base64 chunks.
    pub fn encodeToSliceSink(bytes: []const u8, sink: *SliceSink): SinkErr!void {
        let buf: [1024]u8 = [0; 1024];
        let offset: usize = 0;
        while (offset < bytes.len) {
            let rem = bytes.len - offset;
            let take = if (rem < CHUNKED_INPUT_SIZE) rem else CHUNKED_INPUT_SIZE;
            let chunk = bytes[offset..offset + take];
            let len = _.engine.internalEncode(chunk, buf[0..CHUNKED_BUF_SIZE]);
            if (take != CHUNKED_INPUT_SIZE && _.engine.encodePadding()) {
                len += addPadding(len, buf[len..CHUNKED_BUF_SIZE]);
            }
            sink.writeEncodedBytes(buf[0..len])?;
            offset += take;
        }
    }

    /// Encode `bytes` into `CountingSink` to measure length, chunks, and checksum.
    pub fn encodeToCountingSink(bytes: []const u8, sink: *CountingSink): SinkErr!void {
        let buf: [1024]u8 = [0; 1024];
        let offset: usize = 0;
        while (offset < bytes.len) {
            let rem = bytes.len - offset;
            let take = if (rem < CHUNKED_INPUT_SIZE) rem else CHUNKED_INPUT_SIZE;
            let chunk = bytes[offset..offset + take];
            let len = _.engine.internalEncode(chunk, buf[0..CHUNKED_BUF_SIZE]);
            if (take != CHUNKED_INPUT_SIZE && _.engine.encodePadding()) {
                len += addPadding(len, buf[len..CHUNKED_BUF_SIZE]);
            }
            sink.writeEncodedBytes(buf[0..len])?;
            offset += take;
        }
    }
}

/// Self-verification suite mirroring `base64::chunked_encoder::tests`.
@cfg(FEATURE_STD)
pub fn verifyChunkedEncoderSuite(): bool {
    let enc = ChunkedEncoder.new(ENGINE_STANDARD);
    let out_buf: [2048]u8 = [0; 2048];

    // 1. Empty input
    let sink0 = SliceSink.new(out_buf[0..2048]);
    enc.encodeToSliceSink("", &sink0) catch return false;
    if (sink0.written != 0) return false;

    // 2. Slow loop only (< 8 bytes): "foobar" -> "Zm9vYmFy"
    let sink1 = SliceSink.new(out_buf[0..2048]);
    enc.encodeToSliceSink("foobar", &sink1) catch return false;
    if (!std.mem.eql(u8, sink1.writtenSlice(), "Zm9vYmFy")) return false;

    // 3. Intermediate loop: "foobarbazqux" -> "Zm9vYmFyYmF6cXV4"
    let sink2 = SliceSink.new(out_buf[0..2048]);
    enc.encodeToSliceSink("foobarbazqux", &sink2) catch return false;
    if (!std.mem.eql(u8, sink2.writtenSlice(), "Zm9vYmFyYmF6cXV4")) return false;

    // 4. Fast loop (> 32 bytes): "foobarbazquxquuxcorgegraultgarplyz"
    let sink3 = SliceSink.new(out_buf[0..2048]);
    enc.encodeToSliceSink("foobarbazquxquuxcorgegraultgarplyz", &sink3) catch return false;
    if (!std.mem.eql(u8, sink3.writtenSlice(), "Zm9vYmFyYmF6cXV4cXV1eGNvcmdlZ3JhdWx0Z2FycGx5eg==")) {
        return false;
    }

    // 5. Multi-chunk (> 768 bytes) matches direct GeneralPurpose.encodeSlice
    let big_in: [1200]u8 = [0; 1200];
    let i: usize = 0;
    while (i < 1200) {
        big_in[i] = ((i * 31 + 7) & 0xFF) as u8;
        i += 1;
    }
    let direct_out: [2048]u8 = [0; 2048];
    let direct_len = ENGINE_STANDARD.encodeSlice(big_in[0..1200], direct_out[0..2048]) catch return false;

    let sink4 = SliceSink.new(out_buf[0..2048]);
    enc.encodeToSliceSink(big_in[0..1200], &sink4) catch return false;
    if (!std.mem.eql(u8, sink4.writtenSlice(), direct_out[0..direct_len])) return false;

    // 6. CountingSink matches byte count and chunks (> 1 chunk for 1200 bytes)
    let csink = CountingSink.new();
    enc.encodeToCountingSink(big_in[0..1200], &csink) catch return false;
    if (csink.total_bytes != direct_len || csink.chunks_seen != 2) return false;

    // 7. No-pad chunked encoding matches ENGINE_URL_SAFE_NO_PAD
    let enc_np = ChunkedEncoder.new(ENGINE_URL_SAFE_NO_PAD);
    let direct_np_len = ENGINE_URL_SAFE_NO_PAD.encodeSlice(big_in[0..1001], direct_out[0..2048]) catch return false;
    let sink5 = SliceSink.new(out_buf[0..2048]);
    enc_np.encodeToSliceSink(big_in[0..1001], &sink5) catch return false;
    if (!std.mem.eql(u8, sink5.writtenSlice(), direct_out[0..direct_np_len])) return false;

    return true;
}
