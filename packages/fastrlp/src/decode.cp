// RLP decoding primitives, strict canonical validation, and streaming `Rlp` list decoder.
// 1:1 port of `fastrlp/src/decode.rs`.

import { Vec } from "cap:collections";
import {
    Header,
    BufCursor,
    DecodeError,
    DecodeResult,
} from "./types.cp";

pub type ByteSlice = []const u8;
pub type ByteVec = Vec<u8>;
pub type U64Vec = Vec<u64>;
pub type OptBytes = ([]const u8)?;
pub type OptU64 = u64?;
pub type OptU32 = u32?;
pub type OptU16 = u16?;
pub type OptU8 = u8?;
pub type OptBool = bool?;

/// Validate UTF-8 byte sequence (RFC 3629).
fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b < 0x80) {
            i += 1;
        } else if ((b & 0xe0) == 0xc0) {
            if (i + 1 >= bytes.len || (bytes[i + 1] & 0xc0) != 0x80) {
                return false;
            }
            const cp: u32 = (@as(u32, b & 0x1f) << 6) | @as(u32, bytes[i + 1] & 0x3f);
            if (cp < 0x80) {
                return false;
            }
            i += 2;
        } else if ((b & 0xf0) == 0xe0) {
            if (i + 2 >= bytes.len || (bytes[i + 1] & 0xc0) != 0x80 || (bytes[i + 2] & 0xc0) != 0x80) {
                return false;
            }
            const cp: u32 = (@as(u32, b & 0x0f) << 12) | (@as(u32, bytes[i + 1] & 0x3f) << 6) | @as(u32, bytes[i + 2] & 0x3f);
            if (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff)) {
                return false;
            }
            i += 3;
        } else if ((b & 0xf8) == 0xf0) {
            if (i + 3 >= bytes.len || (bytes[i + 1] & 0xc0) != 0x80 || (bytes[i + 2] & 0xc0) != 0x80 || (bytes[i + 3] & 0xc0) != 0x80) {
                return false;
            }
            const cp: u32 = (@as(u32, b & 0x07) << 18) | (@as(u32, bytes[i + 1] & 0x3f) << 12) | (@as(u32, bytes[i + 2] & 0x3f) << 6) | @as(u32, bytes[i + 3] & 0x3f);
            if (cp < 0x10000 || cp > 0x10ffff) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// Parse big-endian unsigned integer up to 8 bytes, rejecting leading zero bytes.
/// Mirrors `static_left_pad::<8>` + `u64::from_be_bytes`.
fn parseBeU64NoLeadingZero(data: []const u8): u64? {
    if (data.len > 8) {
        return null;
    }
    if (data.len == 0) {
        return 0;
    }
    if (data[0] == 0) {
        return null;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < data.len) {
        acc = (acc << 8) | @as(u64, data[i]);
        i += 1;
    }
    return acc;
}

/// Parse big-endian unsigned integer up to 16 bytes, rejecting leading zero bytes.
fn parseBeU128NoLeadingZero(data: []const u8): u128? {
    if (data.len > 16) {
        return null;
    }
    if (data.len == 0) {
        return 0;
    }
    if (data[0] == 0) {
        return null;
    }
    let acc: u128 = 0;
    let i: usize = 0;
    while (i < data.len) {
        acc = (acc << 8) | @as(u128, data[i]);
        i += 1;
    }
    return acc;
}

/// Decode an RLP `Header` from `cursor` (`Header::decode`).
/// Enforces canonical single-byte encoding, no leading zeros in length-of-length,
/// no non-canonical long length (< 56), and verifies full payload availability.
pub fn decodeHeader(cursor: *BufCursor): DecodeResult<Header> {
    if (!cursor.hasRemaining()) {
        return DecodeResult<Header>.fromErr(DecodeError.inputTooShort(null), Header.defaultValue());
    }

    const b = cursor.peek();
    let h = Header.defaultValue();

    if (b < 0x80) {
        h = Header.create(false, 1);
    } else if (b < 0xB8) {
        cursor.advance(1);
        const plen: usize = @as(usize, b - 0x80);
        h = Header.create(false, plen);
        if (h.payload_length == 1) {
            if (!cursor.hasRemaining()) {
                return DecodeResult<Header>.fromErr(DecodeError.inputTooShort(null), Header.defaultValue());
            }
            if (cursor.peek() < 0x80) {
                return DecodeResult<Header>.fromErr(DecodeError.nonCanonicalSingleByte(), Header.defaultValue());
            }
        }
    } else if (b < 0xC0) {
        cursor.advance(1);
        const lenOfLen: usize = @as(usize, b - 0xB7);
        if (lenOfLen > cursor.remaining()) {
            return DecodeResult<Header>.fromErr(
                DecodeError.inputTooShort(lenOfLen - cursor.remaining()),
                Header.defaultValue(),
            );
        }
        const lenSlice = cursor.takeSlice(lenOfLen);
        const parsedOpt = parseBeU64NoLeadingZero(lenSlice);
        if (parsedVal := parsedOpt) {
            const payloadLen: usize = @as(usize, @intCast(parsedVal));
            if (payloadLen < 56) {
                return DecodeResult<Header>.fromErr(DecodeError.nonCanonicalSize(), Header.defaultValue());
            }
            h = Header.create(false, payloadLen);
        } else {
            return DecodeResult<Header>.fromErr(DecodeError.leadingZero(), Header.defaultValue());
        }
    } else if (b < 0xF8) {
        cursor.advance(1);
        h = Header.create(true, @as(usize, b - 0xC0));
    } else {
        cursor.advance(1);
        const lenOfLen: usize = @as(usize, b - 0xF7);
        if (lenOfLen > cursor.remaining()) {
            return DecodeResult<Header>.fromErr(
                DecodeError.inputTooShort(lenOfLen - cursor.remaining()),
                Header.defaultValue(),
            );
        }
        const lenSlice = cursor.takeSlice(lenOfLen);
        const parsedOpt = parseBeU64NoLeadingZero(lenSlice);
        if (parsedVal := parsedOpt) {
            const payloadLen: usize = @as(usize, @intCast(parsedVal));
            if (payloadLen < 56) {
                return DecodeResult<Header>.fromErr(DecodeError.nonCanonicalSize(), Header.defaultValue());
            }
            h = Header.create(true, payloadLen);
        } else {
            return DecodeResult<Header>.fromErr(DecodeError.leadingZero(), Header.defaultValue());
        }
    }

    if (h.payload_length > cursor.remaining()) {
        return DecodeResult<Header>.fromErr(
            DecodeError.inputTooShort(h.payload_length - cursor.remaining()),
            Header.defaultValue(),
        );
    }

    return DecodeResult<Header>.fromOk(h);
}

/// Decode an RLP-encoded byte slice (zero-copy view into `cursor.data`).
pub fn decodeBytes(cursor: *BufCursor): DecodeResult<ByteSlice> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<ByteSlice>.fromErr(hr.err, "");
    }
    if (hr.value.list) {
        return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedList(), "");
    }
    const payload = cursor.takeSlice(hr.value.payload_length);
    return DecodeResult<ByteSlice>.fromOk(payload);
}

/// Decode an RLP-encoded byte slice expecting an exact byte length `expectedLen`.
pub fn decodeBytesExact(cursor: *BufCursor, expectedLen: usize): DecodeResult<ByteSlice> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<ByteSlice>.fromErr(hr.err, "");
    }
    if (hr.value.list) {
        return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedList(), "");
    }
    if (hr.value.payload_length != expectedLen) {
        return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedLength(), "");
    }
    const payload = cursor.takeSlice(expectedLen);
    return DecodeResult<ByteSlice>.fromOk(payload);
}

/// Decode an RLP-encoded UTF-8 string.
pub fn decodeString(cursor: *BufCursor): DecodeResult<ByteSlice> {
    const br = decodeBytes(cursor);
    if (!br.isOk()) {
        return br;
    }
    if (!isValidUtf8(br.value)) {
        return DecodeResult<ByteSlice>.fromErr(DecodeError.custom("invalid string"), "");
    }
    return br;
}

/// Internal integer decoder up to `maxBytes` (1, 2, 4, or 8).
fn decodeUintMax8(cursor: *BufCursor, maxBytes: usize): DecodeResult<u64> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<u64>.fromErr(hr.err, 0);
    }
    if (hr.value.list) {
        return DecodeResult<u64>.fromErr(DecodeError.unexpectedList(), 0);
    }
    if (hr.value.payload_length > maxBytes) {
        return DecodeResult<u64>.fromErr(DecodeError.overflow(), 0);
    }
    const slice = cursor.takeSlice(hr.value.payload_length);
    const valOpt = parseBeU64NoLeadingZero(slice);
    if (val := valOpt) {
        return DecodeResult<u64>.fromOk(val);
    }
    return DecodeResult<u64>.fromErr(DecodeError.leadingZero(), 0);
}

/// Decode an RLP-encoded `u8`.
pub fn decodeU8(cursor: *BufCursor): DecodeResult<u8> {
    const r = decodeUintMax8(cursor, 1);
    if (!r.isOk()) {
        return DecodeResult<u8>.fromErr(r.err, 0);
    }
    return DecodeResult<u8>.fromOk(@as(u8, @intCast(r.value)));
}

/// Decode an RLP-encoded `u16`.
pub fn decodeU16(cursor: *BufCursor): DecodeResult<u16> {
    const r = decodeUintMax8(cursor, 2);
    if (!r.isOk()) {
        return DecodeResult<u16>.fromErr(r.err, 0);
    }
    return DecodeResult<u16>.fromOk(@as(u16, @intCast(r.value)));
}

/// Decode an RLP-encoded `u32`.
pub fn decodeU32(cursor: *BufCursor): DecodeResult<u32> {
    const r = decodeUintMax8(cursor, 4);
    if (!r.isOk()) {
        return DecodeResult<u32>.fromErr(r.err, 0);
    }
    return DecodeResult<u32>.fromOk(@as(u32, @intCast(r.value)));
}

/// Decode an RLP-encoded `u64`.
pub fn decodeU64(cursor: *BufCursor): DecodeResult<u64> {
    return decodeUintMax8(cursor, 8);
}

/// Decode an RLP-encoded `usize`.
pub fn decodeUsize(cursor: *BufCursor): DecodeResult<usize> {
    const r = decodeUintMax8(cursor, 8);
    if (!r.isOk()) {
        return DecodeResult<usize>.fromErr(r.err, 0);
    }
    return DecodeResult<usize>.fromOk(@as(usize, @intCast(r.value)));
}

/// Decode an RLP-encoded `u128`.
pub fn decodeU128(cursor: *BufCursor): DecodeResult<u128> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<u128>.fromErr(hr.err, 0);
    }
    if (hr.value.list) {
        return DecodeResult<u128>.fromErr(DecodeError.unexpectedList(), 0);
    }
    if (hr.value.payload_length > 16) {
        return DecodeResult<u128>.fromErr(DecodeError.overflow(), 0);
    }
    const slice = cursor.takeSlice(hr.value.payload_length);
    const valOpt = parseBeU128NoLeadingZero(slice);
    if (val := valOpt) {
        return DecodeResult<u128>.fromOk(val);
    }
    return DecodeResult<u128>.fromErr(DecodeError.leadingZero(), 0);
}

/// Decode an RLP-encoded `bool` (`0x80` -> `false`, `0x01` -> `true`).
pub fn decodeBool(cursor: *BufCursor): DecodeResult<bool> {
    const r = decodeU8(cursor);
    if (!r.isOk()) {
        return DecodeResult<bool>.fromErr(r.err, false);
    }
    if (r.value == 0) {
        return DecodeResult<bool>.fromOk(false);
    }
    if (r.value == 1) {
        return DecodeResult<bool>.fromOk(true);
    }
    return DecodeResult<bool>.fromErr(DecodeError.custom("invalid bool value, must be 0 or 1"), false);
}

/// Decode a big-endian 256-bit unsigned integer into a 32-byte zero-left-padded `Vec<u8>`.
pub fn decodeU256Be(cursor: *BufCursor): DecodeResult<ByteVec> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<ByteVec>.fromErr(hr.err, Vec.new());
    }
    if (hr.value.list) {
        return DecodeResult<ByteVec>.fromErr(DecodeError.unexpectedList(), Vec.new());
    }
    if (hr.value.payload_length > 32) {
        return DecodeResult<ByteVec>.fromErr(DecodeError.overflow(), Vec.new());
    }
    const slice = cursor.takeSlice(hr.value.payload_length);
    if (slice.len > 0 && slice[0] == 0) {
        return DecodeResult<ByteVec>.fromErr(DecodeError.leadingZero(), Vec.new());
    }
    let out: Vec<u8> = Vec.new();
    const pad: usize = @as(usize, 32) - slice.len;
    let i: usize = 0;
    while (i < pad) {
        out.push(0);
        i += 1;
    }
    let j: usize = 0;
    while (j < slice.len) {
        out.push(slice[j]);
        j += 1;
    }
    return DecodeResult<ByteVec>.fromOk(out);
}

/// Decode an RLP list of `u64` elements into a `Vec<u64>`.
pub fn decodeListU64(cursor: *BufCursor): DecodeResult<U64Vec> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) {
        return DecodeResult<U64Vec>.fromErr(hr.err, Vec.new());
    }
    if (!hr.value.list) {
        return DecodeResult<U64Vec>.fromErr(DecodeError.unexpectedString(), Vec.new());
    }
    const payloadSlice = cursor.takeSlice(hr.value.payload_length);
    let sub = BufCursor.create(payloadSlice);
    let items: Vec<u64> = Vec.new();
    while (sub.hasRemaining()) {
        const elem = decodeU64(&sub);
        if (!elem.isOk()) {
            items.deinit();
            return DecodeResult<U64Vec>.fromErr(elem.err, Vec.new());
        }
        items.push(elem.value);
    }
    return DecodeResult<U64Vec>.fromOk(items);
}

/// Streaming RLP list decoder mirroring `fastrlp::Rlp<'a>`.
pub struct Rlp {
    pub payload_view: BufCursor;

    /// Construct an `Rlp` decoder from an RLP-encoded list payload.
    /// Returns `UnexpectedString` if the outer header is not a list.
    pub static fn create(payload: []const u8): DecodeResult<Rlp> {
        let cur = BufCursor.create(payload);
        const hr = decodeHeader(&cur);
        if (!hr.isOk()) {
            return DecodeResult<Rlp>.fromErr(hr.err, Rlp { payload_view: BufCursor.create("") });
        }
        if (!hr.value.list) {
            return DecodeResult<Rlp>.fromErr(
                DecodeError.unexpectedString(),
                Rlp { payload_view: BufCursor.create("") },
            );
        }
        const view = cur.takeSlice(hr.value.payload_length);
        return DecodeResult<Rlp>.fromOk(Rlp {
            payload_view: BufCursor.create(view),
        });
    }

    /// Return true if no unread items remain in the list.
    pub fn isEmpty(): bool {
        return !_.payload_view.hasRemaining();
    }

    /// Return the number of unread bytes remaining in the list payload.
    pub fn remaining(): usize {
        return _.payload_view.remaining();
    }

    /// Decode the next byte-slice item, or `null` inside `DecodeResult` when exhausted.
    pub fn getNextBytes(*_): DecodeResult<OptBytes> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptBytes>.fromOk(null);
        }
        const r = decodeBytes(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptBytes>.fromErr(r.err, null);
        }
        return DecodeResult<OptBytes>.fromOk(r.value);
    }

    /// Decode the next `u64` item, or `null` when exhausted.
    pub fn getNextU64(*_): DecodeResult<OptU64> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptU64>.fromOk(null);
        }
        const r = decodeU64(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptU64>.fromErr(r.err, null);
        }
        return DecodeResult<OptU64>.fromOk(r.value);
    }

    /// Decode the next `u32` item, or `null` when exhausted.
    pub fn getNextU32(*_): DecodeResult<OptU32> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptU32>.fromOk(null);
        }
        const r = decodeU32(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptU32>.fromErr(r.err, null);
        }
        return DecodeResult<OptU32>.fromOk(r.value);
    }

    /// Decode the next `u16` item, or `null` when exhausted.
    pub fn getNextU16(*_): DecodeResult<OptU16> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptU16>.fromOk(null);
        }
        const r = decodeU16(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptU16>.fromErr(r.err, null);
        }
        return DecodeResult<OptU16>.fromOk(r.value);
    }

    /// Decode the next `u8` item, or `null` when exhausted.
    pub fn getNextU8(*_): DecodeResult<OptU8> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptU8>.fromOk(null);
        }
        const r = decodeU8(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptU8>.fromErr(r.err, null);
        }
        return DecodeResult<OptU8>.fromOk(r.value);
    }

    /// Decode the next `bool` item, or `null` when exhausted.
    pub fn getNextBool(*_): DecodeResult<OptBool> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptBool>.fromOk(null);
        }
        const r = decodeBool(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptBool>.fromErr(r.err, null);
        }
        return DecodeResult<OptBool>.fromOk(r.value);
    }

    /// Decode the next UTF-8 string item, or `null` when exhausted.
    pub fn getNextString(*_): DecodeResult<OptBytes> {
        if (!_.payload_view.hasRemaining()) {
            return DecodeResult<OptBytes>.fromOk(null);
        }
        const r = decodeString(&_.payload_view);
        if (!r.isOk()) {
            return DecodeResult<OptBytes>.fromErr(r.err, null);
        }
        return DecodeResult<OptBytes>.fromOk(r.value);
    }
}
