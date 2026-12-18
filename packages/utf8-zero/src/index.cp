// Source: crates.io/utf8-zero@0.8.1 (https://github.com/algesten/utf8-zero, MIT OR Apache-2.0) | Upstream LOC: 565 -> CP LOC: 494 (87.4%)

const std = @import("std");

/// The replacement character, U+FFFD (UTF-8 bytes: 0xEF, 0xBF, 0xBD).
pub const REPLACEMENT_CHARACTER: string = "\xEF\xBF\xBD";

/// Low-level UTF-8 validation error, matching Rust `core::str::Utf8Error`.
pub struct Utf8Error {
    pub valid_up_to: usize = 0;
    pub error_len: usize? = null;

    pub fn validUpTo(): usize {
        return _.valid_up_to;
    }

    pub fn errorLen(): usize? {
        return _.error_len;
    }
}

/// Validates a byte slice according to RFC 3629 / Unicode maximal subpart rules.

pub fn validateUtf8(input: []const u8): Utf8Error? {
    let i: usize = 0;
    const len = input.len;
    while (i < len) {
        const b0 = input[i];
        if (b0 < 0x80) { i += 1; continue; }
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            if ((input[i + 1] & 0xC0) != 0x80) return Utf8Error { valid_up_to: i, error_len: 1 };
            i += 2;
            continue;
        }
        if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 1 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            const b1 = input[i + 1];
            const b1_ok = if (b0 == 0xE0) (b1 >= 0xA0 && b1 <= 0xBF)
                else if (b0 == 0xED) (b1 >= 0x80 && b1 <= 0x9F)
                else (b1 & 0xC0) == 0x80;
            if (!b1_ok) return Utf8Error { valid_up_to: i, error_len: 1 };
            if (i + 2 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            if ((input[i + 2] & 0xC0) != 0x80) return Utf8Error { valid_up_to: i, error_len: 2 };
            i += 3;
            continue;
        }
        if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 1 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            const b1 = input[i + 1];
            const b1_ok = if (b0 == 0xF0) (b1 >= 0x90 && b1 <= 0xBF)
                else if (b0 == 0xF4) (b1 >= 0x80 && b1 <= 0x8F)
                else (b1 & 0xC0) == 0x80;
            if (!b1_ok) return Utf8Error { valid_up_to: i, error_len: 1 };
            if (i + 2 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            if ((input[i + 2] & 0xC0) != 0x80) return Utf8Error { valid_up_to: i, error_len: 2 };
            if (i + 3 >= len) return Utf8Error { valid_up_to: i, error_len: null };
            if ((input[i + 3] & 0xC0) != 0x80) return Utf8Error { valid_up_to: i, error_len: 3 };
            i += 4;
            continue;
        }
        return Utf8Error { valid_up_to: i, error_len: 1 };
    }
    return null;
}

/// Outcome of `Incomplete.tryCompleteOffsets`.
pub enum CompleteOffsetStatus {
    NeedMore,
    Valid,
    Invalid,
}

/// Internal offset result from `Incomplete.tryCompleteOffsets`.
pub struct CompleteOffsets {
    pub consumed: usize = 0;
    pub status: CompleteOffsetStatus = CompleteOffsetStatus.NeedMore;
}

/// Result returned by `Incomplete.tryComplete` when completion succeeds or fails.
pub struct CompleteResult {
    pub is_ok: bool = false;
    pub valid_str: string = "";
    pub invalid_bytes: []const u8 = "";
    pub remaining_input: []const u8 = "";
}

/// An incomplete byte sequence for a multi-byte UTF-8 code point.
pub struct Incomplete {
    pub buffer: [4]u8 = [0, 0, 0, 0];
    pub buffer_len: u8 = 0;

    pub static fn empty(): Incomplete {
        return Incomplete {};
    }

    pub fn isEmpty(): bool {
        return _.buffer_len == 0;
    }

    pub static fn new(bytes: []const u8): Incomplete {
        let inc = Incomplete {};
        const n = @min(bytes.len, 4);
        @memcpy(inc.buffer[0..n], bytes[0..n]);
        inc.buffer_len = n as u8;
        return inc;
    }

    pub fn asBytes(): []const u8 { return _.buffer[0..(_.buffer_len as usize)]; }

    pub fn takeBuffer(*_): []const u8 {
        const len = _.buffer_len as usize;
        _.buffer_len = 0;
        return _.buffer[0..len];
    }

    pub fn tryComplete(*_, input: []const u8): CompleteResult? {
        const offsets = _.tryCompleteOffsets(input);
        if (offsets.status == CompleteOffsetStatus.NeedMore) return null;
        const rem = input[offsets.consumed..];
        const bytes = _.takeBuffer();
        if (offsets.status == CompleteOffsetStatus.Valid) {
            return CompleteResult { is_ok: true, valid_str: bytes, remaining_input: rem };
        }
        return CompleteResult { is_ok: false, invalid_bytes: bytes, remaining_input: rem };
    }

    pub fn tryCompleteOffsets(*_, input: []const u8): CompleteOffsets {
        const init_len = _.buffer_len as usize;
        const first = _.buffer[0];
        const expected_len: usize = if (first < 0xE0) 2 else if (first < 0xF0) 3 else 4;
        const needed = if (expected_len > init_len) expected_len - init_len else 0;
        const copied = @min(needed, input.len);
        @memcpy(_.buffer[init_len .. init_len + copied], input[0..copied]);
        const spliced_len = init_len + copied;

        if (err := validateUtf8(_.buffer[0..spliced_len])) {
            if (err.valid_up_to > 0) {
                _.buffer_len = err.valid_up_to as u8;
                return CompleteOffsets { consumed: err.valid_up_to - init_len, status: CompleteOffsetStatus.Valid };
            }
            if (inv := err.error_len) {
                _.buffer_len = inv as u8;
                return CompleteOffsets { consumed: inv - init_len, status: CompleteOffsetStatus.Invalid };
            }
            _.buffer_len = spliced_len as u8;
            return CompleteOffsets { consumed: copied, status: CompleteOffsetStatus.NeedMore };
        }
        _.buffer_len = spliced_len as u8;
        return CompleteOffsets { consumed: copied, status: CompleteOffsetStatus.Valid };
    }
}

/// Discriminant for `DecodeError`.
pub enum DecodeErrorKind {
    Invalid,
    Incomplete,
}

/// Error from `decode()` when the input is not entirely valid UTF-8.
pub struct DecodeError {
    pub kind: DecodeErrorKind = DecodeErrorKind.Invalid;
    pub valid_prefix: string = "";
    pub invalid_sequence: []const u8 = "";
    pub remaining_input: []const u8 = "";
    pub incomplete_suffix: Incomplete = Incomplete.empty();

    pub fn isInvalid(): bool {
        return _.kind == DecodeErrorKind.Invalid;
    }

    pub fn isIncomplete(): bool {
        return _.kind == DecodeErrorKind.Incomplete;
    }

    pub fn formatDisplay(out: []u8): string {
        if (_.kind == DecodeErrorKind.Invalid) {
            return std.fmt.bufPrint(
                out,
                "found invalid byte sequence {any} after {d} valid bytes, followed by {d} more unprocessed bytes",
                .{ _.invalid_sequence, _.valid_prefix.len, _.remaining_input.len },
            ) catch out[0..0];
        }
        return std.fmt.bufPrint(
            out,
            "found incomplete byte sequence {any} after {d} bytes",
            .{ _.incomplete_suffix.asBytes(), _.valid_prefix.len },
        ) catch out[0..0];
    }
}

/// Result returned by `decode()`.
pub struct DecodeResult {
    pub is_ok: bool = true;
    pub valid: string = "";
    pub err_info: DecodeError = DecodeError {};

    pub fn isOk(): bool {
        return _.is_ok;
    }

    pub fn isErr(): bool {
        return !_.is_ok;
    }

    pub fn unwrapOr(fallback: string): string {
        return if (_.is_ok) _.valid else fallback;
    }
}

pub fn decode(input: []const u8): DecodeResult {
    if (err := validateUtf8(input)) {
        const valid = input[0..err.valid_up_to];
        const after = input[err.valid_up_to..];
        if (inv := err.error_len) {
            return DecodeResult {
                is_ok: false,
                err_info: DecodeError {
                    kind: DecodeErrorKind.Invalid,
                    valid_prefix: valid,
                    invalid_sequence: after[0..inv],
                    remaining_input: after[inv..],
                },
            };
        }
        return DecodeResult {
            is_ok: false,
            err_info: DecodeError {
                kind: DecodeErrorKind.Incomplete,
                valid_prefix: valid,
                incomplete_suffix: Incomplete.new(after),
            },
        };
    }
    return DecodeResult { is_ok: true, valid: input };
}

pub fn decodeStr(input: string): DecodeResult { return decode(input); }

pub trait LossySink {
    fn pushStr(*_, s: string);
}

pub struct BufLossySink {
    pub buf: []u8;
    pub len: usize = 0;
    pub truncated: bool = false;

    pub static fn new(buf: []u8): BufLossySink { return BufLossySink { buf: buf }; }

    pub fn pushStr(*_, s: string) {
        if (s.len == 0) return;
        const n = @min(s.len, _.buf.len - _.len);
        if (n < s.len) _.truncated = true;
        @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
        _.len += n;
    }

    pub fn asStr(): string { return _.buf[0.._.len]; }
    pub fn reset(*_) { _.len = 0; _.truncated = false; }
}

pub struct LossyDecoder {
    pub incomplete: Incomplete = Incomplete.empty();

    pub static fn new(): LossyDecoder { return LossyDecoder {}; }
    pub fn hasIncomplete(): bool { return !_.incomplete.isEmpty(); }

    pub fn feed(*_, input_chunk: []const u8, sink: *BufLossySink) {
        let input = input_chunk;
        if (_.incomplete.buffer_len > 0) {
            if (step := _.incomplete.tryComplete(input)) {
                sink.pushStr(if (step.is_ok) step.valid_str else REPLACEMENT_CHARACTER);
                input = step.remaining_input;
            } else return;
        }
        while (true) {
            const res = decode(input);
            if (res.is_ok) { sink.pushStr(res.valid); return; }
            sink.pushStr(res.err_info.valid_prefix);
            if (res.err_info.kind == DecodeErrorKind.Incomplete) {
                _.incomplete = res.err_info.incomplete_suffix;
                return;
            }
            sink.pushStr(REPLACEMENT_CHARACTER);
            input = res.err_info.remaining_input;
        }
    }

    pub fn finish(*_, sink: *BufLossySink) {
        if (_.incomplete.buffer_len > 0) {
            _.incomplete.buffer_len = 0;
            sink.pushStr(REPLACEMENT_CHARACTER);
        }
    }
}

pub fn decodeLossy(input: []const u8, out: []u8): string {
    let sink = BufLossySink.new(out);
    let decoder = LossyDecoder.new();
    decoder.feed(input, &sink);
    decoder.finish(&sink);
    return sink.asStr();
}

/// Underlying I/O error classification for `BufReadDecoderError`.
pub enum BufReadIoError {
    None,
    UnexpectedEof,
    Interrupted,
    Other,
}

/// Error discriminant returned by `BufReadDecoder.nextStrict()`.
pub enum BufReadDecoderErrorKind {
    InvalidByteSequence,
    Io,
}

/// Detailed error returned by `BufReadDecoder.nextStrict()`.
pub struct BufReadDecoderError {
    pub kind: BufReadDecoderErrorKind = BufReadDecoderErrorKind.InvalidByteSequence;
    pub invalid_bytes: []const u8 = "";
    pub io_error: BufReadIoError = BufReadIoError.None;

    pub fn lossy(): string? {
        return if (_.kind == BufReadDecoderErrorKind.Io) null else REPLACEMENT_CHARACTER;
    }

    pub fn isInvalidByteSequence(): bool {
        return _.kind == BufReadDecoderErrorKind.InvalidByteSequence;
    }

    pub fn isIo(): bool {
        return _.kind == BufReadDecoderErrorKind.Io;
    }

    pub fn formatDisplay(out: []u8): string {
        if (_.kind == BufReadDecoderErrorKind.InvalidByteSequence) {
            return std.fmt.bufPrint(out, "invalid byte sequence: {any}", .{_.invalid_bytes}) catch out[0..0];
        }
        return std.fmt.bufPrint(out, "underlying bytestream error", .{}) catch out[0..0];
    }
}

pub trait BufRead {
    fn fillBuf(*_): ([]const u8)?;
    fn consume(*_, amt: usize);
}

pub struct SliceBufReader {
    pub data: []const u8;
    pub pos: usize = 0;
    pub chunk_size: usize = 64;
    pub fail_at: usize? = null;
    pub fail_error: BufReadIoError = BufReadIoError.Other;

    pub static fn new(data: []const u8, chunk_size: usize): SliceBufReader {
        return SliceBufReader { data: data, chunk_size: if (chunk_size == 0) 1 else chunk_size };
    }

    pub fn withFailAt(*_, offset: usize, err_kind: BufReadIoError) {
        _.fail_at = offset;
        _.fail_error = err_kind;
    }

    pub fn fillBuf(*_): ([]const u8)? {
        if (fail_off := _.fail_at) { if (_.pos >= fail_off) return null; }
        if (_.pos >= _.data.len) return _.data[_.data.len.._.data.len];
        const take = @min(_.data.len - _.pos, _.chunk_size);
        return _.data[_.pos .. _.pos + take];
    }

    pub fn consume(*_, amt: usize) {
        _.pos = @min(_.pos + amt, _.data.len);
    }
}

pub struct BufReadStrictItem {
    pub is_ok: bool = true;
    pub text: string = "";
    pub err_info: BufReadDecoderError = BufReadDecoderError {};
}

pub struct BufReadLossyItem {
    pub is_ok: bool = true;
    pub text: string = "";
    pub io_error: BufReadIoError = BufReadIoError.None;
}

pub struct ReadLossyResult {
    pub is_ok: bool = true;
    pub text: string = "";
    pub io_error: BufReadIoError = BufReadIoError.None;
}

enum BytesSource { BufRead, Incomplete }

pub struct BufReadDecoder {
    pub buf_read: SliceBufReader;
    pub bytes_consumed: usize = 0;
    pub incomplete: Incomplete = Incomplete.empty();

    pub static fn new(buf_read: SliceBufReader): BufReadDecoder {
        return BufReadDecoder { buf_read: buf_read };
    }

    pub static fn fromSlice(data: []const u8, chunk_size: usize): BufReadDecoder {
        return BufReadDecoder.new(SliceBufReader.new(data, chunk_size));
    }

    fn ioErrItem(): BufReadStrictItem {
        return BufReadStrictItem {
            is_ok: false,
            err_info: BufReadDecoderError { kind: BufReadDecoderErrorKind.Io, io_error: _.buf_read.fail_error },
        };
    }

    pub fn nextStrict(*_): BufReadStrictItem? {
        let source = BytesSource.BufRead;
        let byte_count: usize = 0;
        let result_ok = true;

        while (true) {
            if (_.bytes_consumed > 0) {
                _.buf_read.consume(_.bytes_consumed);
                _.bytes_consumed = 0;
            }
            const buf = _.buf_read.fillBuf() ?? return _.ioErrItem();

            if (_.incomplete.isEmpty()) {
                if (buf.len == 0) return null;
                if (err := validateUtf8(buf)) {
                    if (err.valid_up_to > 0) {
                        byte_count = err.valid_up_to;
                        result_ok = true;
                        break;
                    }
                    if (inv := err.error_len) {
                        byte_count = inv;
                        result_ok = false;
                        break;
                    }
                    _.bytes_consumed = buf.len;
                    _.incomplete = Incomplete.new(buf);
                    continue;
                }
                byte_count = buf.len;
                result_ok = true;
                break;
            } else {
                if (buf.len == 0) {
                    source = BytesSource.Incomplete;
                    result_ok = false;
                    break;
                }
                const offsets = _.incomplete.tryCompleteOffsets(buf);
                _.bytes_consumed = offsets.consumed;
                if (offsets.status == CompleteOffsetStatus.NeedMore) continue;
                source = BytesSource.Incomplete;
                result_ok = offsets.status == CompleteOffsetStatus.Valid;
                break;
            }
        }

        const bytes: []const u8 = if (source == BytesSource.BufRead) blk: {
            _.bytes_consumed = byte_count;
            const buf2 = _.buf_read.fillBuf() ?? return _.ioErrItem();
            break :blk buf2[0..byte_count];
        } else _.incomplete.takeBuffer();

        if (result_ok) return BufReadStrictItem { is_ok: true, text: bytes };
        return BufReadStrictItem {
            is_ok: false,
            err_info: BufReadDecoderError { kind: BufReadDecoderErrorKind.InvalidByteSequence, invalid_bytes: bytes },
        };
    }

    pub fn nextLossy(*_): BufReadLossyItem? {
        if (item := _.nextStrict()) {
            if (item.is_ok) return BufReadLossyItem { is_ok: true, text: item.text };
            if (rep := item.err_info.lossy()) return BufReadLossyItem { is_ok: true, text: rep };
            return BufReadLossyItem { is_ok: false, io_error: item.err_info.io_error };
        }
        return null;
    }

    pub static fn readToBufLossy(reader: SliceBufReader, out: []u8): ReadLossyResult {
        let decoder = BufReadDecoder.new(reader);
        let sink = BufLossySink.new(out);
        while (item := decoder.nextLossy()) {
            if (!item.is_ok) return ReadLossyResult { is_ok: false, text: sink.asStr(), io_error: item.io_error };
            sink.pushStr(item.text);
        }
        return ReadLossyResult { is_ok: true, text: sink.asStr() };
    }
}
