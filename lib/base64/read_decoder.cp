// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: read_decoder.cp — Buffered streaming DecoderReader mirroring base64::read::DecoderReader.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { PAD_BYTE } from "./alphabet.cp";
import {
    DecodeError,
    DecodeErrorKind,
    DecodeOutcome,
    DecodePaddingMode,
    DecodeSliceErrorKind,
    Engine,
} from "./engine.cp";
import {
    GeneralPurpose,
    GeneralPurposeConfig,
    ENGINE_STANDARD,
    ENGINE_STANDARD_NO_PAD,
    ENGINE_URL_SAFE,
    ENGINE_URL_SAFE_NO_PAD,
} from "./general_purpose.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Internal stack buffer size for `DecoderReader` (1024 Base64 bytes).
pub const READER_BUF_SIZE: usize = 1024;

/// Number of Base64 symbols per complete input quantum.
const BASE64_CHUNK_SIZE: usize = 4;

/// Number of raw bytes decoded from one complete Base64 quantum.
const DECODED_CHUNK_SIZE: usize = 3;

/// Error set for `Base64Reader` and `DecoderReader` operations.
pub err ReaderErr {
    /// Encountered invalid Base64 data in the stream.
    InvalidData,
    /// Underlying reader reported an I/O failure.
    IoError,
    /// Heap allocation failed during `readToEnd`.
    OutOfMemory,
    /// Destination buffer overflowed in fixed-slice read helper.
    BufferTooSmall,
}

/// Minimal `Read`-like byte source abstraction for `DecoderReader`.
pub trait Base64Reader {
    /// Pull up to `buf.len` bytes into `buf`, returning `0` on EOF.
    pub fn read(*_, buf: []u8): ReaderErr!usize;
}

/// Simple in-memory slice reader implementing `Base64Reader`.
///
/// Mirrors `std::io::Cursor<&[u8]>` in Rust `base64::read` examples and tests.
@[Copy, Clone, Debug]
pub struct SliceReader {
    /// Backing read-only byte slice.
    pub data: []const u8,
    /// Current read cursor.
    pub pos: usize,
    /// Optional per-call read limit (`0` means unlimited) for simulating trickle/short reads.
    pub max_read_len: usize,

    /// Create a `SliceReader` that delivers as many bytes as requested per `read()`.
    pub static fn new(data: []const u8): SliceReader {
        return SliceReader {
            data: data,
            pos: 0,
            max_read_len: 0,
        };
    }

    /// Create a `SliceReader` that delivers at most `limit` bytes per `read()` call.
    pub static fn withLimit(data: []const u8, limit: usize): SliceReader {
        return SliceReader {
            data: data,
            pos: 0,
            max_read_len: limit,
        };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    /// Reset read cursor to 0.
    pub fn reset(*_) {
        _.pos = 0;
    }
}

impl Base64Reader for SliceReader {
    pub fn read(*_, buf: []u8): ReaderErr!usize {
        if (buf.len == 0 || _.pos >= _.data.len) {
            return 0;
        }
        let avail = _.data.len - _.pos;
        let want = if (buf.len < avail) buf.len else avail;
        let to_copy = if (_.max_read_len > 0 && want > _.max_read_len) _.max_read_len else want;
        let i: usize = 0;
        while (i < to_copy) {
            buf[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += to_copy;
        return to_copy;
    }
}

/// A `Base64Reader` implementation that decodes Base64 data pulled from an underlying `SliceReader`.
///
/// Mirrors `base64::read::DecoderReader<'e, E, R>`:
/// - Maintains a 1024-byte Base64 input buffer to minimize delegate `read()` calls.
/// - Maintains a 3-byte `decoded_chunk_buffer` so callers may pass 1-byte or 2-byte output slices.
/// - Tracks `input_consumed_len` and `padding_offset` so error offsets match non-streaming decodes.
@cfg(FEATURE_STD)
pub struct DecoderReader {
    /// Base64 decoding engine.
    pub engine: GeneralPurpose,
    /// Underlying encoded byte source.
    pub inner: SliceReader,
    /// Buffered Base64 bytes read from `inner`.
    b64_buffer: [1024]u8,
    /// Start offset of unread buffered Base64 bytes in `b64_buffer`.
    pub b64_offset: usize,
    /// Number of valid buffered Base64 bytes starting at `b64_offset`.
    pub b64_len: usize,
    /// Overflow buffer holding 0..2 leftover decoded bytes when caller passes `buf.len < 3`.
    decoded_chunk_buffer: [3]u8,
    /// Start offset in `decoded_chunk_buffer`.
    pub decoded_offset: usize,
    /// Number of unread decoded bytes in `decoded_chunk_buffer`.
    pub decoded_len: usize,
    /// Total Base64 bytes consumed so far (used for exact error offsets).
    pub input_consumed_len: usize,
    /// Offset of previously observed `'='` padding byte, if any.
    pub padding_offset: usize?,
    /// Detailed last `DecodeError` if a `ReaderErr.InvalidData` was returned.
    pub last_decode_error: DecodeError?,

    /// Create a new `DecoderReader` reading Base64 bytes from `reader` using `engine`.
    pub static fn new(reader: SliceReader, engine: GeneralPurpose): DecoderReader {
        return DecoderReader {
            engine: engine,
            inner: reader,
            b64_buffer: [0; 1024],
            b64_offset: 0,
            b64_len: 0,
            decoded_chunk_buffer: [0; 3],
            decoded_offset: 0,
            decoded_len: 0,
            input_consumed_len: 0,
            padding_offset: null,
            last_decode_error: null,
        };
    }

    /// Unwrap this `DecoderReader`, returning the underlying `SliceReader`.
    pub fn intoInner(): SliceReader {
        return _.inner;
    }

    /// Copy as many buffered decoded bytes as possible into `buf`.
    fn flushDecodedBuf(*_, buf: []u8): usize {
        let copy_len = if (_.decoded_len < buf.len) _.decoded_len else buf.len;
        let i: usize = 0;
        while (i < copy_len) {
            buf[i] = _.decoded_chunk_buffer[_.decoded_offset + i];
            i += 1;
        }
        _.decoded_offset += copy_len;
        _.decoded_len -= copy_len;
        return copy_len;
    }

    /// Pull more Base64 bytes from the underlying delegate reader into remaining buffer space.
    fn readFromDelegate(*_): ReaderErr!usize {
        let start = _.b64_offset + _.b64_len;
        let n = _.inner.read(_.b64_buffer[start..READER_BUF_SIZE])?;
        _.b64_len += n;
        return n;
    }

    /// Decode `b64_len_to_decode` bytes from `b64_buffer` into `buf`, adjusting error offsets
    /// and enforcing cross-block padding consistency.
    fn decodeToBuf(*_, b64_len_to_decode: usize, buf: []u8): ReaderErr!usize {
        let b64_slice = _.b64_buffer[_.b64_offset.._.b64_offset + b64_len_to_decode];
        let outcome = _.engine.internalDecode(b64_slice, buf);
        if (!outcome.ok) {
            if (outcome.error_info.kind == DecodeSliceErrorKind.DecodeError) {
                let de = outcome.error_info.decode_error;
                switch (de.kind) {
                    .InvalidByte => {
                        if (de.byte == PAD_BYTE) {
                            if (first_pad := _.padding_offset) {
                                _.last_decode_error = DecodeError.invalidByte(first_pad, PAD_BYTE);
                                return err.InvalidData;
                            }
                        }
                        _.last_decode_error = DecodeError.invalidByte(_.input_consumed_len + de.offset, de.byte);
                        return err.InvalidData;
                    },
                    .InvalidLength => {
                        _.last_decode_error = DecodeError.invalidLength(_.input_consumed_len + de.offset);
                        return err.InvalidData;
                    },
                    .InvalidLastSymbol => {
                        _.last_decode_error = DecodeError.invalidLastSymbol(_.input_consumed_len + de.offset, de.byte);
                        return err.InvalidData;
                    },
                    .InvalidPadding => {
                        _.last_decode_error = DecodeError.invalidPadding();
                        return err.InvalidData;
                    },
                }
            }
            return err.InvalidData;
        }

        let meta = outcome.metadata;
        if (prev_pad := _.padding_offset) {
            if (meta.decoded_len > 0) {
                _.last_decode_error = DecodeError.invalidByte(prev_pad, PAD_BYTE);
                return err.InvalidData;
            }
        }

        if (_.padding_offset == null) {
            if (rel_pad := meta.padding_offset) {
                _.padding_offset = _.input_consumed_len + rel_pad;
            }
        }

        _.input_consumed_len += b64_len_to_decode;
        _.b64_offset += b64_len_to_decode;
        _.b64_len -= b64_len_to_decode;
        return meta.decoded_len;
    }

    /// Read all remaining decoded bytes into `dst`, returning the total decoded byte count.
    pub fn readAllInto(*_, dst: []u8, step_size: usize): ReaderErr!usize {
        let total: usize = 0;
        let chunk_sz = if (step_size == 0) 64 else step_size;
        while (true) {
            let rem = dst.len - total;
            if (rem == 0) {
                let probe: [1]u8 = [0; 1];
                let extra = _.read(probe[0..1])?;
                if (extra == 0) {
                    return total;
                }
                return err.BufferTooSmall;
            }
            let take = if (rem < chunk_sz) rem else chunk_sz;
            let n = _.read(dst[total..total + take])?;
            if (n == 0) {
                return total;
            }
            total += n;
        }
    }

    /// Read all remaining decoded bytes into a heap-backed `OwnedBytes`.
    @cfg(FEATURE_ALLOC)
    pub fn readToEnd(*_, alloc: std.mem.Allocator, out: *OwnedBytes): ReaderErr!usize {
        * = alloc;
        let total: usize = 0;
        let tmp: [256]u8 = [0; 256];
        while (true) {
            let n = _.read(tmp[0..256])?;
            if (n == 0) {
                return total;
            }
            out.appendSlice(tmp[0..n]) catch return err.OutOfMemory;
            total += n;
        }
    }
}

@cfg(FEATURE_STD)
impl Base64Reader for DecoderReader {
    pub fn read(*_, buf: []u8): ReaderErr!usize {
        if (buf.len == 0) {
            return 0;
        }

        if (_.decoded_len > 0) {
            return _.flushDecodedBuf(buf);
        }

        let at_eof = false;
        while (_.b64_len < BASE64_CHUNK_SIZE) {
            // Compact remaining b64 bytes to index 0 before refilling.
            if (_.b64_offset > 0 && _.b64_len > 0) {
                let i: usize = 0;
                while (i < _.b64_len) {
                    _.b64_buffer[i] = _.b64_buffer[_.b64_offset + i];
                    i += 1;
                }
            }
            _.b64_offset = 0;

            let n = _.readFromDelegate()?;
            if (n == 0) {
                at_eof = true;
                break;
            }
        }

        if (_.b64_len == 0) {
            return 0;
        }

        if (buf.len < DECODED_CHUNK_SIZE) {
            let decoded_chunk: [3]u8 = [0; 3];
            let to_decode = if (_.b64_len < BASE64_CHUNK_SIZE) _.b64_len else BASE64_CHUNK_SIZE;
            let decoded = _.decodeToBuf(to_decode, decoded_chunk[0..3])?;
            let i: usize = 0;
            while (i < decoded) {
                _.decoded_chunk_buffer[i] = decoded_chunk[i];
                i += 1;
            }
            _.decoded_offset = 0;
            _.decoded_len = decoded;
            return _.flushDecodedBuf(buf);
        }

        let b64_fit = (buf.len / DECODED_CHUNK_SIZE) * BASE64_CHUNK_SIZE;
        let b64_avail = if (at_eof) _.b64_len else (_.b64_len - (_.b64_len % BASE64_CHUNK_SIZE));
        let actual_decode_len = if (b64_fit < b64_avail) b64_fit else b64_avail;
        return _.decodeToBuf(actual_decode_len, buf);
    }
}

/// Self-verification suite mirroring `base64::read::decoder_tests`.
@cfg(FEATURE_STD)
pub fn verifyReadDecoderSuite(): bool {
    // 1. Simple standard decode: "YXNkZg==" -> "asdf"
    let r0 = SliceReader.new("YXNkZg==");
    let d0 = DecoderReader.new(r0, ENGINE_STANDARD);
    let out0: [16]u8 = [0; 16];
    let n0 = d0.readAllInto(out0[0..16], 16) catch return false;
    if (!std.mem.eql(u8, out0[0..n0], "asdf")) return false;

    // 2. Empty input returns 0 bytes
    let r_empty = SliceReader.new("");
    let d_empty = DecoderReader.new(r_empty, ENGINE_STANDARD);
    let n_empty = d_empty.read(out0[0..16]) catch return false;
    if (n_empty != 0) return false;

    // 3. Multi-KB roundtrip across varying read step sizes (1, 2, 3, 4, 7, 17, 64, 1024)
    //    and delegate trickle limits (1, 2, 3, 5, 13, 0=unlimited)
    let raw: [1500]u8 = [0; 1500];
    let i: usize = 0;
    while (i < 1500) {
        raw[i] = ((i * 53 + 11) & 0xFF) as u8;
        i += 1;
    }
    let encoded: [2100]u8 = [0; 2100];
    let enc_len = ENGINE_STANDARD.encodeSlice(raw[0..1500], encoded[0..2100]) catch return false;

    let step_sizes: [8]usize = [1, 2, 3, 4, 7, 17, 64, 1024];
    let trickle_limits: [6]usize = [0, 1, 2, 3, 5, 13];
    let dec_buf: [1500]u8 = [0; 1500];

    let s_idx: usize = 0;
    while (s_idx < 8) {
        let t_idx: usize = 0;
        while (t_idx < 6) {
            let sr = SliceReader.withLimit(encoded[0..enc_len], trickle_limits[t_idx]);
            let dr = DecoderReader.new(sr, ENGINE_STANDARD);
            let dec_len = dr.readAllInto(dec_buf[0..1500], step_sizes[s_idx]) catch return false;
            if (dec_len != 1500) return false;
            if (!std.mem.eql(u8, dec_buf[0..1500], raw[0..1500])) return false;
            t_idx += 1;
        }
        s_idx += 1;
    }

    // 4. Invalid byte offset tracking across buffer boundary (offset > 1024)
    let bad_enc: [2100]u8 = [0; 2100];
    let k: usize = 0;
    while (k < enc_len) {
        bad_enc[k] = encoded[k];
        k += 1;
    }
    bad_enc[1050] = '!';
    let sr_bad = SliceReader.new(bad_enc[0..enc_len]);
    let dr_bad = DecoderReader.new(sr_bad, ENGINE_STANDARD);
    let saw_err = false;
    * = dr_bad.readAllInto(dec_buf[0..1500], 64) catch {
        saw_err = true;
    };
    if (!saw_err) return false;
    if (de := dr_bad.last_decode_error) {
        if (de.kind != DecodeErrorKind.InvalidByte || de.offset != 1050 || de.byte != '!') {
            return false;
        }
    } else {
        return false;
    }

    // 5. Trailing data after valid padding reports InvalidByte at first padding offset
    let sr_pad = SliceReader.new("YXNkZg==YXNkZg==");
    let dr_pad = DecoderReader.new(sr_pad, ENGINE_STANDARD);
    let saw_pad_err = false;
    * = dr_pad.readAllInto(out0[0..16], 3) catch {
        saw_pad_err = true;
    };
    if (!saw_pad_err) return false;
    if (de := dr_pad.last_decode_error) {
        if (de.kind != DecodeErrorKind.InvalidByte || de.offset != 6 || de.byte != PAD_BYTE) {
            return false;
        }
    } else {
        return false;
    }

    // 6. URL-safe no-pad stream decode
    let enc_np_len = ENGINE_URL_SAFE_NO_PAD.encodeSlice(raw[0..503], encoded[0..2100]) catch return false;
    let sr_np = SliceReader.withLimit(encoded[0..enc_np_len], 3);
    let dr_np = DecoderReader.new(sr_np, ENGINE_URL_SAFE_NO_PAD);
    let dec_np_len = dr_np.readAllInto(dec_buf[0..1500], 2) catch return false;
    if (dec_np_len != 503 || !std.mem.eql(u8, dec_buf[0..503], raw[0..503])) return false;

    return true;
}
