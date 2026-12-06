// Source: crates.io/utf8-zero@0.8.1 (https://github.com/algesten/utf8-zero, MIT OR Apache-2.0) | Upstream LOC: 565 -> CP LOC: 948 (167.8%)
//
// Zero-copy, incremental UTF-8 decoding with error handling.
//
// Three levels of API:
//
// * `decode()` -- low-level, single-shot decode of a byte slice. Returns the valid
//   prefix and either an invalid sequence or an incomplete suffix that can be completed
//   with more input.
// * `LossyDecoder` -- a push-based streaming decoder. Feed it chunks of bytes and it
//   pushes valid `string` slices into a sink, replacing errors with U+FFFD.
// * `BufReadDecoder` -- a pull-based streaming decoder wrapping a buffered byte stream,
//   with both strict and lossy modes.

/// The replacement character, U+FFFD (UTF-8 bytes: 0xEF, 0xBF, 0xBD).
/// In lossy decoding, insert it for every decoding error.
pub const REPLACEMENT_CHARACTER: string = "\xEF\xBF\xBD";

// ============================================================================
// 1. RFC 3629 UTF-8 Validation (core::str::from_utf8 maximal subpart parity)
// ============================================================================

/// Low-level UTF-8 validation error, matching Rust `core::str::Utf8Error`.
///
/// - `valid_up_to`: index of the first invalid or incomplete byte.
/// - `error_len`: `Some(n)` (1..=3) for the maximal subpart of an ill-formed
///   sequence, or `null` if the input ended unexpectedly mid-codepoint.
pub struct Utf8Error {
    pub valid_up_to: usize = 0;
    pub error_len: usize? = null;

    /// Returns the index in the given byte slice up to which valid UTF-8 was verified.
    pub fn validUpTo(): usize {
        return _.valid_up_to;
    }

    /// Provides more information about the failure:
    /// - `null`: the end of the input was reached unexpectedly (incomplete code point).
    /// - `n`: an unexpected byte was encountered; skip `n` bytes to recover.
    pub fn errorLen(): usize? {
        return _.error_len;
    }
}

/// Validates a byte slice according to RFC 3629 / Unicode maximal subpart rules.
/// Returns `null` if the entire slice is valid UTF-8, or a `Utf8Error` describing
/// the first invalid or incomplete sequence.
pub fn validateUtf8(input: []const u8): Utf8Error? {
    let i: usize = 0;
    const len = input.len;

    while (i < len) {
        const b0 = input[i];

        // 1-byte ASCII: 0x00..=0x7F
        if (b0 < 0x80) {
            i += 1;
            continue;
        }

        // 2-byte sequence: 0xC2..=0xDF, 0x80..=0xBF
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = input[i + 1];
            if ((b1 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            i += 2;
            continue;
        }

        // 3-byte sequence: 0xE0..=0xEF
        if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 1 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = input[i + 1];
            let b1_ok = false;
            if (b0 == 0xE0) {
                b1_ok = b1 >= 0xA0 && b1 <= 0xBF;
            } else if (b0 == 0xED) {
                b1_ok = b1 >= 0x80 && b1 <= 0x9F;
            } else {
                b1_ok = (b1 & 0xC0) == 0x80;
            }
            if (!b1_ok) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b2 = input[i + 2];
            if ((b2 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 2 };
            }
            i += 3;
            continue;
        }

        // 4-byte sequence: 0xF0..=0xF4
        if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 1 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = input[i + 1];
            let b1_ok = false;
            if (b0 == 0xF0) {
                b1_ok = b1 >= 0x90 && b1 <= 0xBF;
            } else if (b0 == 0xF4) {
                b1_ok = b1 >= 0x80 && b1 <= 0x8F;
            } else {
                b1_ok = (b1 & 0xC0) == 0x80;
            }
            if (!b1_ok) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b2 = input[i + 2];
            if ((b2 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 2 };
            }
            if (i + 3 >= len) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b3 = input[i + 3];
            if ((b3 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 3 };
            }
            i += 4;
            continue;
        }

        // Invalid leading byte (0x80..=0xC1 or 0xF5..=0xFF)
        return Utf8Error { valid_up_to: i, error_len: 1 };
    }

    return null;
}

// ============================================================================
// 2. Incomplete & Single-Shot decode() API (src/lib.rs)
// ============================================================================

/// Outcome of `Incomplete.tryCompleteOffsets`.
pub enum CompleteOffsetStatus {
    /// Still incomplete; more input bytes are required.
    NeedMore,
    /// Completed a valid UTF-8 code point in `buffer`.
    Valid,
    /// Encountered an invalid byte sequence in `buffer`.
    Invalid,
}

/// Internal offset result from `Incomplete.tryCompleteOffsets`.
pub struct CompleteOffsets {
    pub consumed: usize = 0;
    pub status: CompleteOffsetStatus = CompleteOffsetStatus.NeedMore;
}

/// Result returned by `Incomplete.tryComplete` when completion succeeds or fails.
///
/// - `is_ok == true`: `valid_str` holds the completed valid UTF-8 code point.
/// - `is_ok == false`: `invalid_bytes` holds the invalid byte sequence.
/// - `remaining_input`: the unconsumed tail of the input slice passed to `tryComplete`.
pub struct CompleteResult {
    pub is_ok: bool = false;
    pub valid_str: string = "";
    pub invalid_bytes: []const u8 = "";
    pub remaining_input: []const u8 = "";
}

/// An incomplete byte sequence for a multi-byte UTF-8 code point.
///
/// Feed more bytes via `tryComplete()` to finish decoding.
pub struct Incomplete {
    /// Internal buffer holding the incomplete bytes (up to 4).
    pub buffer: [4]u8 = [0, 0, 0, 0];
    /// How many bytes in `buffer` are occupied.
    pub buffer_len: u8 = 0;

    /// Create an empty `Incomplete` with no buffered bytes.
    pub static fn empty(): Incomplete {
        return Incomplete {
            buffer: [0, 0, 0, 0],
            buffer_len: 0,
        };
    }

    /// Returns `true` if no bytes are buffered.
    pub fn isEmpty(): bool {
        return _.buffer_len == 0;
    }

    /// Create an `Incomplete` pre-filled with the given bytes (up to 4).
    pub static fn new(bytes: []const u8): Incomplete {
        let inc = Incomplete.empty();
        const n: usize = if (bytes.len < 4) bytes.len else 4;
        let i: usize = 0;
        while (i < n) {
            inc.buffer[i] = bytes[i];
            i += 1;
        }
        inc.buffer_len = n as u8;
        return inc;
    }

    /// Borrow the currently buffered bytes without clearing them.
    pub fn asBytes(): []const u8 {
        return _.buffer[0..(_.buffer_len as usize)];
    }

    /// Reset `buffer_len` to 0 and return the previously buffered slice.
    pub fn takeBuffer(*_): []const u8 {
        const len = _.buffer_len as usize;
        _.buffer_len = 0;
        return _.buffer[0..len];
    }

    /// Attempt to complete the buffered incomplete sequence using `input`.
    ///
    /// - `null`: still incomplete, call `tryComplete` again with more input.
    ///   If no more input is available, the buffered bytes form an invalid sequence.
    /// - `CompleteResult`: done with this `Incomplete`. To keep decoding, pass
    ///   `remaining_input` to `decode()`.
    pub fn tryComplete(*_, input: []const u8): CompleteResult? {
        const offsets = _.tryCompleteOffsets(input);
        if (offsets.status == CompleteOffsetStatus.NeedMore) {
            return null;
        }
        const remaining_input = input[offsets.consumed..];
        const result_bytes = _.takeBuffer();
        if (offsets.status == CompleteOffsetStatus.Valid) {
            return CompleteResult {
                is_ok: true,
                valid_str: result_bytes,
                invalid_bytes: "",
                remaining_input: remaining_input,
            };
        }
        return CompleteResult {
            is_ok: false,
            valid_str: "",
            invalid_bytes: result_bytes,
            remaining_input: remaining_input,
        };
    }

    /// Low-level completion routine computing how many bytes from `input` were
    /// consumed and updating `_.buffer` / `_.buffer_len`.
    ///
    /// - `NeedMore`: not enough input yet.
    /// - `Invalid`: invalid bytes are now in `buffer[0..buffer_len]`.
    /// - `Valid`: valid UTF-8 code point is now in `buffer[0..buffer_len]`.
    pub fn tryCompleteOffsets(*_, input: []const u8): CompleteOffsets {
        const initial_buffer_len = _.buffer_len as usize;
        const available = 4 - initial_buffer_len;
        const copied_from_input: usize = if (available < input.len) available else input.len;

        let i: usize = 0;
        while (i < copied_from_input) {
            _.buffer[initial_buffer_len + i] = input[i];
            i += 1;
        }

        const spliced_len = initial_buffer_len + copied_from_input;
        const spliced = _.buffer[0..spliced_len];

        if (err := validateUtf8(spliced)) {
            const valid_up_to = err.valid_up_to;
            if (valid_up_to > 0) {
                const consumed = valid_up_to - initial_buffer_len;
                _.buffer_len = valid_up_to as u8;
                return CompleteOffsets {
                    consumed: consumed,
                    status: CompleteOffsetStatus.Valid,
                };
            }
            if (invalid_len := err.error_len) {
                const consumed = invalid_len - initial_buffer_len;
                _.buffer_len = invalid_len as u8;
                return CompleteOffsets {
                    consumed: consumed,
                    status: CompleteOffsetStatus.Invalid,
                };
            }
            _.buffer_len = spliced_len as u8;
            return CompleteOffsets {
                consumed: copied_from_input,
                status: CompleteOffsetStatus.NeedMore,
            };
        }

        _.buffer_len = spliced_len as u8;
        return CompleteOffsets {
            consumed: copied_from_input,
            status: CompleteOffsetStatus.Valid,
        };
    }
}

/// Discriminant for `DecodeError`.
pub enum DecodeErrorKind {
    /// An invalid byte sequence was encountered.
    Invalid,
    /// Input ended mid-codepoint with an incomplete suffix.
    Incomplete,
}

/// Error from `decode()` when the input is not entirely valid UTF-8.
pub struct DecodeError {
    /// Whether this error is `Invalid` or `Incomplete`.
    pub kind: DecodeErrorKind = DecodeErrorKind.Invalid;
    /// The leading valid UTF-8 portion of the input.
    pub valid_prefix: string = "";
    /// For `Invalid`: the bytes that form the invalid sequence.
    pub invalid_sequence: []const u8 = "";
    /// For `Invalid`: the bytes after the invalid sequence, not yet decoded.
    pub remaining_input: []const u8 = "";
    /// For `Incomplete`: the trailing bytes that start a multi-byte code point.
    pub incomplete_suffix: Incomplete = Incomplete.empty();

    /// Returns `true` if this error represents an invalid byte sequence.
    pub fn isInvalid(): bool {
        return _.kind == DecodeErrorKind.Invalid;
    }

    /// Returns `true` if this error represents an incomplete trailing sequence.
    pub fn isIncomplete(): bool {
        return _.kind == DecodeErrorKind.Incomplete;
    }

    /// Formats a human-readable diagnostic message into `out`, matching Rust's
    /// `fmt::Display` for `DecodeError`.
    pub fn formatDisplay(out: []u8): string {
        let pos: usize = 0;
        if (_.kind == DecodeErrorKind.Invalid) {
            pos = appendStr(out, pos, "found invalid byte sequence ");
            pos = appendHexSlice(out, pos, _.invalid_sequence);
            pos = appendStr(out, pos, " after ");
            pos = appendUsize(out, pos, _.valid_prefix.len);
            pos = appendStr(out, pos, " valid bytes, followed by ");
            pos = appendUsize(out, pos, _.remaining_input.len);
            pos = appendStr(out, pos, " more unprocessed bytes");
        } else {
            pos = appendStr(out, pos, "found incomplete byte sequence ");
            pos = appendHexSlice(out, pos, _.incomplete_suffix.asBytes());
            pos = appendStr(out, pos, " after ");
            pos = appendUsize(out, pos, _.valid_prefix.len);
            pos = appendStr(out, pos, " bytes");
        }
        return out[0..pos];
    }
}

/// Result returned by `decode()`.
pub struct DecodeResult {
    pub is_ok: bool = true;
    pub valid: string = "";
    pub err_info: DecodeError = DecodeError {};

    /// Returns `true` if the entire input was valid UTF-8.
    pub fn isOk(): bool {
        return _.is_ok;
    }

    /// Returns `true` if decoding stopped on an invalid or incomplete sequence.
    pub fn isErr(): bool {
        return !_.is_ok;
    }

    /// Returns the valid string if `isOk()`, otherwise `fallback`.
    pub fn unwrapOr(fallback: string): string {
        if (_.is_ok) {
            return _.valid;
        }
        return fallback;
    }
}

/// Decode a byte slice as UTF-8, returning the valid prefix on error.
///
/// Unlike strict all-or-nothing validation, this distinguishes between invalid
/// and incomplete byte sequences so that callers can request more input.
pub fn decode(input: []const u8): DecodeResult {
    if (err := validateUtf8(input)) {
        const valid = input[0..err.valid_up_to];
        const after_valid = input[err.valid_up_to..];

        if (invalid_len := err.error_len) {
            const invalid = after_valid[0..invalid_len];
            const rest = after_valid[invalid_len..];
            return DecodeResult {
                is_ok: false,
                valid: "",
                err_info: DecodeError {
                    kind: DecodeErrorKind.Invalid,
                    valid_prefix: valid,
                    invalid_sequence: invalid,
                    remaining_input: rest,
                    incomplete_suffix: Incomplete.empty(),
                },
            };
        }

        return DecodeResult {
            is_ok: false,
            valid: "",
            err_info: DecodeError {
                kind: DecodeErrorKind.Incomplete,
                valid_prefix: valid,
                invalid_sequence: "",
                remaining_input: "",
                incomplete_suffix: Incomplete.new(after_valid),
            },
        };
    }

    return DecodeResult {
        is_ok: true,
        valid: input,
        err_info: DecodeError {},
    };
}

/// Convenience wrapper for decoding a `string` slice.
pub fn decodeStr(input: string): DecodeResult {
    return decode(input);
}

// ============================================================================
// 3. Push-Based Streaming LossyDecoder (src/lossy.rs)
// ============================================================================

/// Trait for sinks that receive decoded UTF-8 string chunks from `LossyDecoder`.
pub trait LossySink {
    fn pushStr(*_, s: string);
}

/// Zero-allocation caller-buffer-backed `LossySink`.
pub struct BufLossySink {
    pub buf: []u8;
    pub len: usize = 0;
    pub truncated: bool = false;

    /// Create a new buffer sink wrapping caller-provided storage `buf`.
    pub static fn new(buf: []u8): BufLossySink {
        return BufLossySink {
            buf: buf,
            len: 0,
            truncated: false,
        };
    }

    /// Append a valid UTF-8 string slice into the buffer.
    pub fn pushStr(*_, s: string) {
        if (s.len == 0) {
            return;
        }
        const rem = _.buf.len - _.len;
        const n: usize = if (s.len <= rem) s.len else rem;
        if (n < s.len) {
            _.truncated = true;
        }
        let i: usize = 0;
        while (i < n) {
            _.buf[_.len + i] = s[i];
            i += 1;
        }
        _.len += n;
    }

    /// View the accumulated UTF-8 output written so far.
    pub fn asStr(): string {
        return _.buf[0.._.len];
    }

    /// Reset write position to zero.
    pub fn reset(*_) {
        _.len = 0;
        _.truncated = false;
    }
}

/// A push-based, lossy decoder for UTF-8.
/// Errors are replaced with the U+FFFD replacement character.
///
/// Users "push" bytes into the decoder via `feed()`, which in turn pushes valid
/// `string` slices into a sink. Call `finish()` at EOF to flush any trailing
/// incomplete byte sequence as U+FFFD (matching Rust `Drop` semantics).
pub struct LossyDecoder {
    pub incomplete: Incomplete = Incomplete.empty();

    /// Create a new streaming lossy decoder.
    pub static fn new(): LossyDecoder {
        return LossyDecoder {
            incomplete: Incomplete.empty(),
        };
    }

    /// Returns `true` if the decoder currently holds an incomplete multi-byte prefix.
    pub fn hasIncomplete(): bool {
        return !_.incomplete.isEmpty();
    }

    /// Feed one chunk of input into the decoder, pushing decoded slices into `sink`.
    ///
    /// If the UTF-8 byte sequence for one code point was split across this chunk
    /// and previous chunks, it is seamlessly pieced back together.
    pub fn feed(*_, input_chunk: []const u8, sink: *BufLossySink) {
        let input = input_chunk;

        if (_.incomplete.buffer_len > 0) {
            if (step := _.incomplete.tryComplete(input)) {
                if (step.is_ok) {
                    sink.pushStr(step.valid_str);
                } else {
                    sink.pushStr(REPLACEMENT_CHARACTER);
                }
                input = step.remaining_input;
            } else {
                return;
            }
        }

        while (true) {
            const res = decode(input);
            if (res.is_ok) {
                sink.pushStr(res.valid);
                return;
            }
            if (res.err_info.kind == DecodeErrorKind.Incomplete) {
                sink.pushStr(res.err_info.valid_prefix);
                _.incomplete = res.err_info.incomplete_suffix;
                return;
            }
            sink.pushStr(res.err_info.valid_prefix);
            sink.pushStr(REPLACEMENT_CHARACTER);
            input = res.err_info.remaining_input;
        }
    }

    /// Signal end of input. If the last chunk ended with an incomplete byte
    /// sequence for a code point, emits `REPLACEMENT_CHARACTER` and clears state.
    pub fn finish(*_, sink: *BufLossySink) {
        if (_.incomplete.buffer_len > 0) {
            _.incomplete.buffer_len = 0;
            sink.pushStr(REPLACEMENT_CHARACTER);
        }
    }
}

/// Single-shot lossy UTF-8 decoding into a caller-provided buffer `out`.
pub fn decodeLossy(input: []const u8, out: []u8): string {
    let sink = BufLossySink.new(out);
    let decoder = LossyDecoder.new();
    decoder.feed(input, &sink);
    decoder.finish(&sink);
    return sink.asStr();
}

// ============================================================================
// 4. Pull-Based Streaming BufReadDecoder (src/read.rs)
// ============================================================================

/// Underlying I/O error classification for `BufReadDecoderError`.
pub enum BufReadIoError {
    None,
    UnexpectedEof,
    Interrupted,
    Other,
}

/// Error discriminant returned by `BufReadDecoder.nextStrict()`.
pub enum BufReadDecoderErrorKind {
    /// Represents one UTF-8 error in the byte stream.
    InvalidByteSequence,
    /// An I/O error from the underlying byte stream.
    Io,
}

/// Detailed error returned by `BufReadDecoder.nextStrict()`.
pub struct BufReadDecoderError {
    pub kind: BufReadDecoderErrorKind = BufReadDecoderErrorKind.InvalidByteSequence;
    pub invalid_bytes: []const u8 = "";
    pub io_error: BufReadIoError = BufReadIoError.None;

    /// Replace UTF-8 errors with `REPLACEMENT_CHARACTER`; propagate I/O errors.
    pub fn lossy(): string? {
        if (_.kind == BufReadDecoderErrorKind.Io) {
            return null;
        }
        return REPLACEMENT_CHARACTER;
    }

    /// Returns `true` if this error is an invalid UTF-8 byte sequence.
    pub fn isInvalidByteSequence(): bool {
        return _.kind == BufReadDecoderErrorKind.InvalidByteSequence;
    }

    /// Returns `true` if this error originated from the underlying reader.
    pub fn isIo(): bool {
        return _.kind == BufReadDecoderErrorKind.Io;
    }

    /// Formats a human-readable diagnostic into `out`.
    pub fn formatDisplay(out: []u8): string {
        let pos: usize = 0;
        if (_.kind == BufReadDecoderErrorKind.InvalidByteSequence) {
            pos = appendStr(out, pos, "invalid byte sequence: ");
            pos = appendHexSlice(out, pos, _.invalid_bytes);
        } else {
            pos = appendStr(out, pos, "underlying bytestream error");
        }
        return out[0..pos];
    }
}

/// Buffered reader trait mirroring `std::io::BufRead`.
pub trait BufRead {
    fn fillBuf(*_): ([]const u8)?;
    fn consume(*_, amt: usize);
}

/// In-memory buffered byte reader with configurable chunk size (useful for
/// streaming tests, chunk boundary splits, and zero-alloc pull decoding).
pub struct SliceBufReader {
    pub data: []const u8;
    pub pos: usize = 0;
    pub chunk_size: usize = 64;
    pub fail_at: usize? = null;
    pub fail_error: BufReadIoError = BufReadIoError.Other;

    /// Wrap a byte slice with a given maximum chunk size per `fillBuf()` call.
    pub static fn new(data: []const u8, chunk_size: usize): SliceBufReader {
        const cs: usize = if (chunk_size == 0) 1 else chunk_size;
        return SliceBufReader {
            data: data,
            pos: 0,
            chunk_size: cs,
            fail_at: null,
            fail_error: BufReadIoError.Other,
        };
    }

    /// Configure an injected I/O error once `pos >= offset`.
    pub fn withFailAt(*_, offset: usize, err_kind: BufReadIoError) {
        _.fail_at = offset;
        _.fail_error = err_kind;
    }

    /// Returns the next buffered chunk without advancing `pos`, or `null` on I/O error.
    pub fn fillBuf(*_): ([]const u8)? {
        if (fail_off := _.fail_at) {
            if (_.pos >= fail_off) {
                return null;
            }
        }
        if (_.pos >= _.data.len) {
            return _.data[_.data.len.._.data.len];
        }
        const rem = _.data.len - _.pos;
        const take: usize = if (rem < _.chunk_size) rem else _.chunk_size;
        return _.data[_.pos.._.pos + take];
    }

    /// Advance the reader by `amt` bytes.
    pub fn consume(*_, amt: usize) {
        if (_.pos + amt <= _.data.len) {
            _.pos += amt;
        } else {
            _.pos = _.data.len;
        }
    }
}

/// One decoded chunk or error from `BufReadDecoder.nextStrict()`.
pub struct BufReadStrictItem {
    pub is_ok: bool = true;
    pub text: string = "";
    pub err_info: BufReadDecoderError = BufReadDecoderError {};
}

/// One decoded chunk or I/O error from `BufReadDecoder.nextLossy()`.
pub struct BufReadLossyItem {
    pub is_ok: bool = true;
    pub text: string = "";
    pub io_error: BufReadIoError = BufReadIoError.None;
}

/// Result of `BufReadDecoder.readToBufLossy()`.
pub struct ReadLossyResult {
    pub is_ok: bool = true;
    pub text: string = "";
    pub io_error: BufReadIoError = BufReadIoError.None;
}

enum BytesSource {
    BufRead,
    Incomplete,
}

/// Wraps a buffered byte stream (`SliceBufReader`) and decodes it as UTF-8
/// chunk by chunk in either strict or lossy mode.
pub struct BufReadDecoder {
    pub buf_read: SliceBufReader;
    pub bytes_consumed: usize = 0;
    pub incomplete: Incomplete = Incomplete.empty();

    /// Wrap a `SliceBufReader` for incremental UTF-8 decoding.
    pub static fn new(buf_read: SliceBufReader): BufReadDecoder {
        return BufReadDecoder {
            buf_read: buf_read,
            bytes_consumed: 0,
            incomplete: Incomplete.empty(),
        };
    }

    /// Convenience constructor wrapping a byte slice with a chunk size.
    pub static fn fromSlice(data: []const u8, chunk_size: usize): BufReadDecoder {
        return BufReadDecoder.new(SliceBufReader.new(data, chunk_size));
    }

    /// Decode and consume the next chunk of UTF-8 input in strict mode.
    ///
    /// Returns `null` on clean EOF. Otherwise returns a `BufReadStrictItem`
    /// containing either a valid UTF-8 `text` slice or a `BufReadDecoderError`.
    pub fn nextStrict(*_): BufReadStrictItem? {
        let source = BytesSource.BufRead;
        let byte_count: usize = 0;
        let result_ok = true;

        while (true) {
            if (_.bytes_consumed > 0) {
                _.buf_read.consume(_.bytes_consumed);
                _.bytes_consumed = 0;
            }
            const buf_opt = _.buf_read.fillBuf();
            if (buf_opt == null) {
                return BufReadStrictItem {
                    is_ok: false,
                    text: "",
                    err_info: BufReadDecoderError {
                        kind: BufReadDecoderErrorKind.Io,
                        invalid_bytes: "",
                        io_error: _.buf_read.fail_error,
                    },
                };
            }
            const buf = buf_opt ?? "";

            if (_.incomplete.isEmpty()) {
                if (buf.len == 0) {
                    return null;
                }
                if (err := validateUtf8(buf)) {
                    const valid_up_to = err.valid_up_to;
                    if (valid_up_to > 0) {
                        source = BytesSource.BufRead;
                        byte_count = valid_up_to;
                        result_ok = true;
                        break;
                    }
                    if (invalid_len := err.error_len) {
                        source = BytesSource.BufRead;
                        byte_count = invalid_len;
                        result_ok = false;
                        break;
                    }
                    _.bytes_consumed = buf.len;
                    _.incomplete = Incomplete.new(buf);
                    continue;
                } else {
                    source = BytesSource.BufRead;
                    byte_count = buf.len;
                    result_ok = true;
                    break;
                }
            } else {
                if (buf.len == 0) {
                    source = BytesSource.Incomplete;
                    result_ok = false;
                    break;
                }
                const offsets = _.incomplete.tryCompleteOffsets(buf);
                _.bytes_consumed = offsets.consumed;
                if (offsets.status == CompleteOffsetStatus.NeedMore) {
                    continue;
                }
                source = BytesSource.Incomplete;
                result_ok = offsets.status == CompleteOffsetStatus.Valid;
                break;
            }
        }

        let bytes: []const u8 = "";
        if (source == BytesSource.BufRead) {
            _.bytes_consumed = byte_count;
            const buf_opt2 = _.buf_read.fillBuf();
            if (buf_opt2 == null) {
                return BufReadStrictItem {
                    is_ok: false,
                    text: "",
                    err_info: BufReadDecoderError {
                        kind: BufReadDecoderErrorKind.Io,
                        invalid_bytes: "",
                        io_error: _.buf_read.fail_error,
                    },
                };
            }
            const buf2 = buf_opt2 ?? "";
            bytes = buf2[0..byte_count];
        } else {
            bytes = _.incomplete.takeBuffer();
        }

        if (result_ok) {
            return BufReadStrictItem {
                is_ok: true,
                text: bytes,
                err_info: BufReadDecoderError {},
            };
        }
        return BufReadStrictItem {
            is_ok: false,
            text: "",
            err_info: BufReadDecoderError {
                kind: BufReadDecoderErrorKind.InvalidByteSequence,
                invalid_bytes: bytes,
                io_error: BufReadIoError.None,
            },
        };
    }

    /// Same as `nextStrict()`, but replaces UTF-8 errors with `REPLACEMENT_CHARACTER`.
    pub fn nextLossy(*_): BufReadLossyItem? {
        if (item := _.nextStrict()) {
            if (item.is_ok) {
                return BufReadLossyItem {
                    is_ok: true,
                    text: item.text,
                    io_error: BufReadIoError.None,
                };
            }
            if (rep := item.err_info.lossy()) {
                return BufReadLossyItem {
                    is_ok: true,
                    text: rep,
                    io_error: BufReadIoError.None,
                };
            }
            return BufReadLossyItem {
                is_ok: false,
                text: "",
                io_error: item.err_info.io_error,
            };
        }
        return null;
    }

    /// Decodes the entire buffered stream lossily into `out`, mirroring
    /// `BufReadDecoder::read_to_string_lossy`.
    pub static fn readToBufLossy(reader: SliceBufReader, out: []u8): ReadLossyResult {
        let decoder = BufReadDecoder.new(reader);
        let sink = BufLossySink.new(out);
        while (item := decoder.nextLossy()) {
            if (!item.is_ok) {
                return ReadLossyResult {
                    is_ok: false,
                    text: sink.asStr(),
                    io_error: item.io_error,
                };
            }
            sink.pushStr(item.text);
        }
        return ReadLossyResult {
            is_ok: true,
            text: sink.asStr(),
            io_error: BufReadIoError.None,
        };
    }
}

// ============================================================================
// 5. Internal Formatting Helpers (zero-alloc Display support)
// ============================================================================

const HEX_DIGITS: string = "0123456789abcdef";

fn appendStr(out: []u8, start: usize, s: string): usize {
    let pos = start;
    let i: usize = 0;
    while (i < s.len && pos < out.len) {
        out[pos] = s[i];
        pos += 1;
        i += 1;
    }
    return pos;
}

fn appendUsize(out: []u8, start: usize, val: usize): usize {
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    if (v == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        while (v > 0 && n < 24) {
            tmp[n] = ('0' as u8) + ((v % 10) as u8);
            v = v / 10;
            n += 1;
        }
    }
    let pos = start;
    let i = n;
    while (i > 0 && pos < out.len) {
        i -= 1;
        out[pos] = tmp[i];
        pos += 1;
    }
    return pos;
}

fn appendHexSlice(out: []u8, start: usize, bytes: []const u8): usize {
    let pos = appendStr(out, start, "[");
    let i: usize = 0;
    while (i < bytes.len) {
        if (i > 0) {
            pos = appendStr(out, pos, ", ");
        }
        const b = bytes[i];
        if (pos < out.len) {
            out[pos] = HEX_DIGITS[((b >> 4) & 0x0F) as usize];
            pos += 1;
        }
        if (pos < out.len) {
            out[pos] = HEX_DIGITS[(b & 0x0F) as usize];
            pos += 1;
        }
        i += 1;
    }
    pos = appendStr(out, pos, "]");
    return pos;
}
