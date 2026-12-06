// Source: crates.io/chunked_transfer@1.5.0 (https://github.com/frewsxcv/rust-chunked-transfer, MIT OR Apache-2.0) | Upstream LOC: 360 -> CP LOC: 510 (141.7%)
//
// Encoder and decoder for HTTP chunked transfer coding (RFC 7230 § 4.1).
//
// Provides:
// - `Decoder`: streaming HTTP chunked transfer decoder supporting arbitrary read
//   buffer sizes, chunk extensions (`;ext=val`), and RFC 7230 CRLF validation.
// - `Encoder`: streaming HTTP chunked transfer encoder with configurable chunk
//   size (`withChunksSize`) and immediate-flush mode (`withFlushAfterWrite`).
// - `DecoderError` & `ChunkedError`: structured error types matching upstream.

import { Vec } from "cap:collections";

// ============================================================================
// 1. Errors & Constants
// ============================================================================

/// Error set returned during HTTP chunked transfer decoding or encoding.
pub err ChunkedError {
    /// Malformed chunk header, invalid hex digit, or unexpected framing byte.
    InvalidInput,
    /// Input stream ended unexpectedly before the terminating `0\r\n\r\n` chunk.
    UnexpectedEof,
    /// Chunk size overflowed `usize`.
    ChunkSizeOverflow,
    /// Output buffer capacity exceeded.
    BufferTooSmall,
}

/// Descriptive error struct mirroring Rust `chunked_transfer::DecoderError`.
pub struct DecoderError {
    pub message: string = "Error while decoding chunks";

    /// Returns a human-readable description of the decoder error.
    pub fn description(): string {
        return _.message;
    }

    /// Formats the error message for display.
    pub fn display(): string {
        return _.message;
    }
}

/// Maximum supported chunk size (`u32::MAX`), matching upstream `MAX_CHUNK_SIZE`.
pub const MAX_CHUNK_SIZE: usize = 4294967295;

/// Default chunk size used by `Encoder.init()` (8192 bytes).
pub const DEFAULT_CHUNK_SIZE: usize = 8192;

/// Reserved header space for hex length (up to 8 hex digits for u32) + `\r\n`.
pub const MAX_HEADER_SIZE: usize = 10;

// ============================================================================
// 2. Streaming Source & Sink Traits
// ============================================================================

/// Byte input stream trait used by chunked `Decoder`.
pub trait ChunkRead {
    /// Reads up to `buf.len` bytes into `buf`, returning the number of bytes read.
    /// Returns 0 on EOF.
    fn read(*_, buf: []u8): usize ! ChunkedError;
}

/// Byte output stream trait used by chunked `Encoder`.
pub trait ChunkWrite {
    /// Writes bytes from `data` into the sink, returning bytes written.
    fn write(*_, data: []const u8): usize ! ChunkedError;

    /// Flushes any buffered data.
    fn flush(*_): ! ChunkedError;
}

/// In-memory byte slice reader implementing `ChunkRead`.
pub struct SliceReader implements ChunkRead {
    pub data: []const u8;
    pub pos: usize = 0;

    /// Creates a new `SliceReader` from a byte slice.
    pub static fn init(data: []const u8): SliceReader {
        return SliceReader { data: data, pos: 0 };
    }

    /// Returns remaining unread byte count.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    /// Reads the next single byte, or returns `null` on EOF.
    pub fn nextByte(*_): u8? {
        if (_.pos >= _.data.len) return null;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Reads up to `buf.len` bytes into `buf`.
    pub fn read(*_, buf: []u8): usize ! ChunkedError {
        const avail = _.remaining();
        if (avail == 0) return 0;
        const n = if (buf.len < avail) buf.len else avail;
        let i: usize = 0;
        while (i < n) {
            buf[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += n;
        return n;
    }
}

// ============================================================================
// 3. Internal Hex Parsing & Formatting Helpers
// ============================================================================

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn hexDigitValue(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

/// Parses an ASCII hexadecimal chunk size (trimming leading/trailing spaces/tabs).
fn parseHexChunkSize(bytes: []const u8): usize ! ChunkedError {
    let start: usize = 0;
    let end: usize = bytes.len;
    while (start < end && isAsciiWhitespace(bytes[start])) {
        start += 1;
    }
    while (end > start && isAsciiWhitespace(bytes[end - 1])) {
        end -= 1;
    }
    if (start == end) {
        return ChunkedError.InvalidInput;
    }

    let value: usize = 0;
    let i: usize = start;
    while (i < end) {
        const digit = hexDigitValue(bytes[i]) ?? return ChunkedError.InvalidInput;
        if (value > (MAX_CHUNK_SIZE / 16)) {
            return ChunkedError.ChunkSizeOverflow;
        }
        value = value * 16 + (digit as usize);
        i += 1;
    }
    return value;
}

/// Formats `value` as lowercase hexadecimal followed by `\r\n` into `out`,
/// returning the number of bytes written.
fn formatHexHeader(value: usize, out: []u8): usize {
    const hex_chars: []const u8 = "0123456789abcdef";
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v: usize = value;

    if (v == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        while (v > 0) {
            tmp[n] = hex_chars[v & 0xF];
            v = v >> 4;
            n += 1;
        }
    }

    let idx: usize = 0;
    while (idx < n) {
        out[idx] = tmp[n - 1 - idx];
        idx += 1;
    }
    out[n] = '\r';
    out[n + 1] = '\n';
    return n + 2;
}

// ============================================================================
// 4. Decoder — Streaming HTTP Chunked Transfer Decoder (`decoder.rs`)
// ============================================================================

/// Reads HTTP chunks (RFC 7230 § 4.1) and returns decoded payload bytes.
///
/// Mirrors Rust `chunked_transfer::Decoder<R>`.
pub struct Decoder implements ChunkRead {
    /// Underlying byte source where encoded chunks come from.
    pub source: SliceReader;
    /// Remaining size of the chunk currently being read, or `null` when
    /// positioned at the boundary before the next chunk-size header.
    pub remaining_chunks_size: usize? = null;
    /// True once the terminating `0\r\n\r\n` chunk has been consumed.
    pub eof: bool = false;

    /// Creates a new `Decoder` reading from an encoded byte slice.
    pub static fn init(encoded: []const u8): Decoder {
        return Decoder {
            source: SliceReader.init(encoded),
            remaining_chunks_size: null,
            eof: false,
        };
    }

    /// Creates a new `Decoder` from an existing `SliceReader`.
    pub static fn fromReader(source: SliceReader): Decoder {
        return Decoder {
            source: source,
            remaining_chunks_size: null,
            eof: false,
        };
    }

    /// Returns the remaining bytes left in the chunk currently being read.
    pub fn remainingChunksSize(): usize? {
        return _.remaining_chunks_size;
    }

    /// Unwraps the `Decoder` into its inner `SliceReader`.
    pub fn intoInner(): SliceReader {
        return _.source;
    }

    /// Gets a copy/reference of the underlying reader state.
    pub fn getRef(): SliceReader {
        return _.source;
    }

    /// Reads and parses the next hexadecimal chunk size line, skipping any
    /// optional `;chunk-ext` extension up to `\r\n`.
    fn readChunkSize(*_): usize ! ChunkedError {
        let size_buf: [64]u8 = [0; 64];
        let size_len: usize = 0;
        let has_ext: bool = false;

        while (true) {
            const byte = _.source.nextByte() ?? return ChunkedError.InvalidInput;
            if (byte == '\r') {
                break;
            }
            if (byte == ';') {
                has_ext = true;
                break;
            }
            if (size_len >= 64) {
                return ChunkedError.InvalidInput;
            }
            size_buf[size_len] = byte;
            size_len += 1;
        }

        // Ignore chunk extensions for now (RFC 7230 § 4.1.1)
        if (has_ext) {
            while (true) {
                const byte = _.source.nextByte() ?? return ChunkedError.InvalidInput;
                if (byte == '\r') {
                    break;
                }
            }
        }

        _.readLineFeed()?;
        return parseHexChunkSize(size_buf[0..size_len]);
    }

    /// Reads and verifies a single `\r` byte.
    fn readCarriageReturn(*_): ! ChunkedError {
        const b = _.source.nextByte() ?? return ChunkedError.InvalidInput;
        if (b != '\r') return ChunkedError.InvalidInput;
    }

    /// Reads and verifies a single `\n` byte.
    fn readLineFeed(*_): ! ChunkedError {
        const b = _.source.nextByte() ?? return ChunkedError.InvalidInput;
        if (b != '\n') return ChunkedError.InvalidInput;
    }

    /// Reads decoded payload bytes into `buf`, returning the number of bytes read.
    /// Returns `0` when the terminating zero-length chunk (`0\r\n\r\n`) is reached.
    pub fn read(*_, buf: []u8): usize ! ChunkedError {
        if (_.eof) {
            return 0;
        }

        let rem: usize = 0;
        if (cur := _.remaining_chunks_size) {
            rem = cur;
        } else {
            // First possibility: not in a chunk, so parse the next chunk size.
            const chunk_size = _.readChunkSize()?;

            // If the chunk size is 0, consume trailing CRLF and signal EOF.
            if (chunk_size == 0) {
                _.readCarriageReturn()?;
                _.readLineFeed()?;
                _.eof = true;
                return 0;
            }

            rem = chunk_size;
        }

        // Second possibility: caller buffer is smaller than remaining chunk bytes.
        if (buf.len < rem) {
            const n = _.source.read(buf)?;
            if (n == 0) return ChunkedError.UnexpectedEof;
            _.remaining_chunks_size = rem - n;
            return n;
        }

        // Third possibility: caller buffer can hold the rest of the current chunk.
        const n = _.source.read(buf[0..rem])?;
        if (n == 0) return ChunkedError.UnexpectedEof;

        if (n == rem) {
            _.readCarriageReturn()?;
            _.readLineFeed()?;
            _.remaining_chunks_size = null;
        } else {
            _.remaining_chunks_size = rem - n;
        }

        return n;
    }

    /// Reads all remaining decoded bytes into `out`, returning total bytes appended.
    pub fn readToEnd(*_, out: *Vec<u8>): usize ! ChunkedError {
        let total: usize = 0;
        let scratch: [1024]u8 = [0; 1024];
        while (true) {
            const n = _.read(scratch[0..1024])?;
            if (n == 0) break;
            let i: usize = 0;
            while (i < n) {
                out.push(scratch[i]);
                i += 1;
            }
            total += n;
        }
        return total;
    }
}

// ============================================================================
// 5. Encoder — Streaming HTTP Chunked Transfer Encoder (`encoder.rs`)
// ============================================================================

/// Splits incoming payload data into RFC 7230 § 4.1 HTTP chunks.
///
/// Mirrors Rust `chunked_transfer::Encoder<W>`.
pub struct Encoder implements ChunkWrite {
    /// Destination buffer holding encoded chunked output bytes.
    pub output: Vec<u8>;
    /// Maximum payload bytes per chunk.
    pub chunks_size: usize = DEFAULT_CHUNK_SIZE;
    /// Internal staging buffer for the current pending chunk.
    pub buffer: Vec<u8>;
    /// If true, flushes the internal buffer immediately after every `write`.
    pub flush_after_write: bool = false;
    /// Whether the terminating `0\r\n\r\n` marker has been written.
    pub finished: bool = false;

    /// Creates a new `Encoder` with the default chunk size of 8192 bytes.
    pub static fn init(): Encoder {
        return Encoder.withChunksSize(DEFAULT_CHUNK_SIZE);
    }

    /// Creates a new `Encoder` with a custom chunk size (clamped to `MAX_CHUNK_SIZE`).
    pub static fn withChunksSize(chunks: usize): Encoder {
        const clamped = if (chunks == 0) 1 else if (chunks > MAX_CHUNK_SIZE) MAX_CHUNK_SIZE else chunks;
        return Encoder {
            output: Vec.new(),
            chunks_size: clamped,
            buffer: Vec.new(),
            flush_after_write: false,
            finished: false,
        };
    }

    /// Creates a new `Encoder` that flushes its internal buffer after every `write`.
    pub static fn withFlushAfterWrite(): Encoder {
        return Encoder {
            output: Vec.new(),
            chunks_size: DEFAULT_CHUNK_SIZE,
            buffer: Vec.new(),
            flush_after_write: true,
            finished: false,
        };
    }

    /// Returns true if no un-flushed payload bytes are staged in the buffer.
    pub fn isBufferEmpty(): bool {
        return _.buffer.len == 0;
    }

    /// Returns the number of staged payload bytes waiting to be sent.
    pub fn bufferLen(): usize {
        return _.buffer.len;
    }

    /// Returns the encoded bytes produced so far.
    pub fn asBytes(): []const u8 {
        return _.output.asSlice();
    }

    /// Emits the currently buffered chunk as `<hex-len>\r\n<data>\r\n`.
    fn send(*_): ! ChunkedError {
        // Never send an empty chunk; `0\r\n\r\n` is reserved for `finish()`.
        if (_.isBufferEmpty()) {
            return;
        }

        let header: [18]u8 = [0; 18];
        const header_len = formatHexHeader(_.buffer.len, header[0..18]);

        let i: usize = 0;
        while (i < header_len) {
            _.output.push(header[i]);
            i += 1;
        }

        const payload = _.buffer.asSlice();
        let j: usize = 0;
        while (j < payload.len) {
            _.output.push(payload[j]);
            j += 1;
        }

        _.output.push('\r');
        _.output.push('\n');
        _.buffer.clear();
    }

    /// Writes `data` into the chunked encoder, emitting full chunks as needed.
    pub fn write(*_, data: []const u8): usize ! ChunkedError {
        let offset: usize = 0;
        while (offset < data.len) {
            const remaining_space = _.chunks_size - _.buffer.len;
            const avail = data.len - offset;
            const to_copy = if (remaining_space < avail) remaining_space else avail;

            let i: usize = 0;
            while (i < to_copy) {
                _.buffer.push(data[offset + i]);
                i += 1;
            }
            offset += to_copy;

            const more_to_write = offset < data.len;
            if (_.flush_after_write || more_to_write) {
                _.send()?;
            }
        }
        return data.len;
    }

    /// Writes all bytes of `data` into the encoder.
    pub fn writeAll(*_, data: []const u8): ! ChunkedError {
        * = _.write(data)?;
    }

    /// Flushes any staged payload bytes as a complete chunk.
    pub fn flush(*_): ! ChunkedError {
        _.send()?;
    }

    /// Flushes remaining data and appends the RFC 7230 terminating `0\r\n\r\n` chunk.
    /// Mirrors Rust `impl Drop for Encoder<W>`.
    pub fn finish(*_): ! ChunkedError {
        if (_.finished) return;
        _.flush()?;
        _.output.push('0');
        _.output.push('\r');
        _.output.push('\n');
        _.output.push('\r');
        _.output.push('\n');
        _.finished = true;
    }

    /// Releases internal buffers.
    pub fn deinit(*_) {
        _.output.deinit();
        _.buffer.deinit();
    }
}

// ============================================================================
// 6. Convenience One-Shot Helpers
// ============================================================================

/// Encodes `data` into HTTP chunked transfer format with the given `chunk_size`.
pub fn encodeChunked(data: []const u8, chunk_size: usize): Vec<u8> ! ChunkedError {
    let enc = Encoder.withChunksSize(chunk_size);
    defer enc.buffer.deinit();
    enc.writeAll(data)?;
    enc.finish()?;
    return move enc.output;
}

/// Decodes a complete HTTP chunked transfer stream into a `Vec<u8>`.
pub fn decodeChunked(encoded: []const u8): Vec<u8> ! ChunkedError {
    let decoder = Decoder.init(encoded);
    let out: Vec<u8> = Vec.new();
    * = decoder.readToEnd(&out)?;
    return move out;
}
