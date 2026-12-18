// RLP decoding primitives, strict canonical validation, and streaming `Rlp` list decoder.
const std = @import("std");
import { CpVec } from "cap:col";
import { Header, BufCursor, DecodeError, DecodeResult } from "./types.cp";

pub type ByteSlice = []const u8;
pub type ByteVec = CpVec<u8>;
pub type U64Vec = CpVec<u64>;
pub type OptBytes = ([]const u8)?;
pub type OptU64 = u64?;
pub type OptU32 = u32?;
pub type OptU16 = u16?;
pub type OptU8 = u8?;
pub type OptBool = bool?;

fn parseBeU64NoLeadingZero(data: []const u8): u64? {
    if (data.len > 8) return null;
    if (data.len == 0) return 0;
    if (data[0] == 0) return null;
    let acc: u64 = 0;
    for (b of data) acc = (acc << 8) | @as(u64, b);
    return acc;
}

fn parseBeU128NoLeadingZero(data: []const u8): u128? {
    if (data.len > 16) return null;
    if (data.len == 0) return 0;
    if (data[0] == 0) return null;
    let acc: u128 = 0;
    for (b of data) acc = (acc << 8) | @as(u128, b);
    return acc;
}

fn decodeLongHeader(cursor: *BufCursor, lenOfLen: usize, isList: bool): DecodeResult<Header> {
    if (lenOfLen > cursor.remaining()) {
        return DecodeResult<Header>.fromErr(DecodeError.inputTooShort(lenOfLen - cursor.remaining()), Header.defaultValue());
    }
    const parsedOpt = parseBeU64NoLeadingZero(cursor.takeSlice(lenOfLen));
    if (parsedVal := parsedOpt) {
        const payloadLen: usize = @as(usize, @intCast(parsedVal));
        if (payloadLen < 56) {
            return DecodeResult<Header>.fromErr(DecodeError.nonCanonicalSize(), Header.defaultValue());
        }
        return DecodeResult<Header>.fromOk(Header.create(isList, payloadLen));
    }
    return DecodeResult<Header>.fromErr(DecodeError.leadingZero(), Header.defaultValue());
}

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
        h = Header.create(false, @as(usize, b - 0x80));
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
        const lr = decodeLongHeader(cursor, @as(usize, b - 0xB7), false);
        if (!lr.isOk()) return lr;
        h = lr.value;
    } else if (b < 0xF8) {
        cursor.advance(1);
        h = Header.create(true, @as(usize, b - 0xC0));
    } else {
        cursor.advance(1);
        const lr = decodeLongHeader(cursor, @as(usize, b - 0xF7), true);
        if (!lr.isOk()) return lr;
        h = lr.value;
    }

    if (h.payload_length > cursor.remaining()) {
        return DecodeResult<Header>.fromErr(DecodeError.inputTooShort(h.payload_length - cursor.remaining()), Header.defaultValue());
    }
    return DecodeResult<Header>.fromOk(h);
}

pub fn decodeBytes(cursor: *BufCursor): DecodeResult<ByteSlice> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<ByteSlice>.fromErr(hr.err, "");
    if (hr.value.list) return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedList(), "");
    return DecodeResult<ByteSlice>.fromOk(cursor.takeSlice(hr.value.payload_length));
}

pub fn decodeBytesExact(cursor: *BufCursor, expectedLen: usize): DecodeResult<ByteSlice> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<ByteSlice>.fromErr(hr.err, "");
    if (hr.value.list) return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedList(), "");
    if (hr.value.payload_length != expectedLen) return DecodeResult<ByteSlice>.fromErr(DecodeError.unexpectedLength(), "");
    return DecodeResult<ByteSlice>.fromOk(cursor.takeSlice(expectedLen));
}

pub fn decodeString(cursor: *BufCursor): DecodeResult<ByteSlice> {
    const br = decodeBytes(cursor);
    if (!br.isOk()) return br;
    if (!std.unicode.utf8ValidateSlice(br.value)) {
        return DecodeResult<ByteSlice>.fromErr(DecodeError.custom("invalid string"), "");
    }
    return br;
}

fn decodeUintMax8(cursor: *BufCursor, maxBytes: usize): DecodeResult<u64> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<u64>.fromErr(hr.err, 0);
    if (hr.value.list) return DecodeResult<u64>.fromErr(DecodeError.unexpectedList(), 0);
    if (hr.value.payload_length > maxBytes) return DecodeResult<u64>.fromErr(DecodeError.overflow(), 0);
    if (val := parseBeU64NoLeadingZero(cursor.takeSlice(hr.value.payload_length))) {
        return DecodeResult<u64>.fromOk(val);
    }
    return DecodeResult<u64>.fromErr(DecodeError.leadingZero(), 0);
}

pub fn decodeU8(cursor: *BufCursor): DecodeResult<u8> {
    const r = decodeUintMax8(cursor, 1);
    return if (r.isOk()) DecodeResult<u8>.fromOk(@as(u8, @intCast(r.value))) else DecodeResult<u8>.fromErr(r.err, 0);
}

pub fn decodeU16(cursor: *BufCursor): DecodeResult<u16> {
    const r = decodeUintMax8(cursor, 2);
    return if (r.isOk()) DecodeResult<u16>.fromOk(@as(u16, @intCast(r.value))) else DecodeResult<u16>.fromErr(r.err, 0);
}

pub fn decodeU32(cursor: *BufCursor): DecodeResult<u32> {
    const r = decodeUintMax8(cursor, 4);
    return if (r.isOk()) DecodeResult<u32>.fromOk(@as(u32, @intCast(r.value))) else DecodeResult<u32>.fromErr(r.err, 0);
}

pub fn decodeU64(cursor: *BufCursor): DecodeResult<u64> {
    return decodeUintMax8(cursor, 8);
}

pub fn decodeUsize(cursor: *BufCursor): DecodeResult<usize> {
    const r = decodeUintMax8(cursor, 8);
    return if (r.isOk()) DecodeResult<usize>.fromOk(@as(usize, @intCast(r.value))) else DecodeResult<usize>.fromErr(r.err, 0);
}

pub fn decodeU128(cursor: *BufCursor): DecodeResult<u128> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<u128>.fromErr(hr.err, 0);
    if (hr.value.list) return DecodeResult<u128>.fromErr(DecodeError.unexpectedList(), 0);
    if (hr.value.payload_length > 16) return DecodeResult<u128>.fromErr(DecodeError.overflow(), 0);
    if (val := parseBeU128NoLeadingZero(cursor.takeSlice(hr.value.payload_length))) {
        return DecodeResult<u128>.fromOk(val);
    }
    return DecodeResult<u128>.fromErr(DecodeError.leadingZero(), 0);
}

pub fn decodeBool(cursor: *BufCursor): DecodeResult<bool> {
    const r = decodeU8(cursor);
    if (!r.isOk()) return DecodeResult<bool>.fromErr(r.err, false);
    if (r.value == 0) return DecodeResult<bool>.fromOk(false);
    if (r.value == 1) return DecodeResult<bool>.fromOk(true);
    return DecodeResult<bool>.fromErr(DecodeError.custom("invalid bool value, must be 0 or 1"), false);
}

pub fn decodeU256Be(cursor: *BufCursor): DecodeResult<ByteVec> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<ByteVec>.fromErr(hr.err, CpVec<u8>.new());
    if (hr.value.list) return DecodeResult<ByteVec>.fromErr(DecodeError.unexpectedList(), CpVec<u8>.new());
    if (hr.value.payload_length > 32) return DecodeResult<ByteVec>.fromErr(DecodeError.overflow(), CpVec<u8>.new());
    const slice = cursor.takeSlice(hr.value.payload_length);
    if (slice.len > 0 && slice[0] == 0) return DecodeResult<ByteVec>.fromErr(DecodeError.leadingZero(), CpVec<u8>.new());
    let out: CpVec<u8> = CpVec<u8>.new();
    const pad: usize = @as(usize, 32) - slice.len;
    let i: usize = 0;
    while (i < pad) { out.push(0); i += 1; }
    for (b of slice) out.push(b);
    return DecodeResult<ByteVec>.fromOk(out);
}

pub fn decodeListU64(cursor: *BufCursor): DecodeResult<U64Vec> {
    const hr = decodeHeader(cursor);
    if (!hr.isOk()) return DecodeResult<U64Vec>.fromErr(hr.err, CpVec<u64>.new());
    if (!hr.value.list) return DecodeResult<U64Vec>.fromErr(DecodeError.unexpectedString(), CpVec<u64>.new());
    let sub = BufCursor.create(cursor.takeSlice(hr.value.payload_length));
    let items: CpVec<u64> = CpVec<u64>.new();
    while (sub.hasRemaining()) {
        const elem = decodeU64(&sub);
        if (!elem.isOk()) {
            items.deinit();
            return DecodeResult<U64Vec>.fromErr(elem.err, CpVec<u64>.new());
        }
        items.push(elem.value);
    }
    return DecodeResult<U64Vec>.fromOk(items);
}

pub struct Rlp {
    pub payload_view: BufCursor;

    pub static fn create(payload: []const u8): DecodeResult<Rlp> {
        let cur = BufCursor.create(payload);
        const hr = decodeHeader(&cur);
        if (!hr.isOk()) return DecodeResult<Rlp>.fromErr(hr.err, Rlp { payload_view: BufCursor.create("") });
        if (!hr.value.list) return DecodeResult<Rlp>.fromErr(DecodeError.unexpectedString(), Rlp { payload_view: BufCursor.create("") });
        return DecodeResult<Rlp>.fromOk(Rlp { payload_view: BufCursor.create(cur.takeSlice(hr.value.payload_length)) });
    }

    pub fn isEmpty(): bool { return !_.payload_view.hasRemaining(); }
    pub fn remaining(): usize { return _.payload_view.remaining(); }

    pub fn getNextBytes(*_): DecodeResult<OptBytes> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptBytes>.fromOk(null);
        const r = decodeBytes(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptBytes>.fromOk(r.value) else DecodeResult<OptBytes>.fromErr(r.err, null);
    }

    pub fn getNextU64(*_): DecodeResult<OptU64> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptU64>.fromOk(null);
        const r = decodeU64(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptU64>.fromOk(r.value) else DecodeResult<OptU64>.fromErr(r.err, null);
    }

    pub fn getNextU32(*_): DecodeResult<OptU32> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptU32>.fromOk(null);
        const r = decodeU32(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptU32>.fromOk(r.value) else DecodeResult<OptU32>.fromErr(r.err, null);
    }

    pub fn getNextU16(*_): DecodeResult<OptU16> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptU16>.fromOk(null);
        const r = decodeU16(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptU16>.fromOk(r.value) else DecodeResult<OptU16>.fromErr(r.err, null);
    }

    pub fn getNextU8(*_): DecodeResult<OptU8> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptU8>.fromOk(null);
        const r = decodeU8(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptU8>.fromOk(r.value) else DecodeResult<OptU8>.fromErr(r.err, null);
    }

    pub fn getNextBool(*_): DecodeResult<OptBool> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptBool>.fromOk(null);
        const r = decodeBool(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptBool>.fromOk(r.value) else DecodeResult<OptBool>.fromErr(r.err, null);
    }

    pub fn getNextString(*_): DecodeResult<OptBytes> {
        if (!_.payload_view.hasRemaining()) return DecodeResult<OptBytes>.fromOk(null);
        const r = decodeString(&_.payload_view);
        return if (r.isOk()) DecodeResult<OptBytes>.fromOk(r.value) else DecodeResult<OptBytes>.fromErr(r.err, null);
    }
}
