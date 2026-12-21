// packages/alloy-rlp/src/header.cp — RLP Header & PayloadView encoding/decoding
const std = @import("std");
import { ManagedVec } from "cap:col";

import { readU16BE, writeU64BE } from "cap:bin";
import { RlpError, RlpResult } from "./error.cp";

/// RLP prefix byte for 0-length string.
pub const EMPTY_STRING_CODE: u8 = 0x80;

/// RLP prefix byte for a 0-length list.
pub const EMPTY_LIST_CODE: u8 = 0xC0;

/// Determine the length in bytes of the length prefix of an RLP item.
pub fn lengthOfLength(payload_length: usize): usize {
    if (payload_length < 56) {
        return 1;
    }
    const bytes_total: usize = @sizeOf(usize);
    const lz: usize = @as(usize, @clz(payload_length));
    return 1 + bytes_total - (lz / 8);
}

/// Write trimmed big-endian bytes of a `u64` into `dst[0..8]` and return the active slice.
pub fn u64ToBeBytesTrimmed(val: u64, dst: *[8]u8): []const u8 {
    * = writeU64BE(dst[0..8], 0, val);
    if (val == 0) {
        return dst[8..8];
    }
    const lz: usize = @as(usize, @clz(val));
    const start: usize = lz / 8;
    return dst[start..8];
}

/// Write trimmed big-endian bytes of a `u128` into `dst[0..16]` and return the active slice.
pub fn u128ToBeBytesTrimmed(val: u128, dst: *[16]u8): []const u8 {
    const hi: u64 = @truncate(val >> 64);
    const lo: u64 = @truncate(val);
    * = writeU64BE(dst[0..16], 0, hi);
    * = writeU64BE(dst[0..16], 8, lo);
    if (val == 0) {
        return dst[16..16];
    }
    const lz: usize = @as(usize, @clz(val));
    const start: usize = lz / 8;
    return dst[start..16];
}

/// Structured representation of an RLP payload returned by `Header.decodeRaw`.
pub struct PayloadView {
    pub is_list: bool,
    pub bytes: []const u8,
    pub items: std.ArrayListUnmanaged([]const u8),
    pub allocator: std.mem.Allocator?,

    pub static fn fromString(s: []const u8): PayloadView {
        return PayloadView{
            .is_list = false,
            .bytes = s,
            .items = .empty,
            .allocator = null,
        };
    }

    pub static fn fromList(allocator: std.mem.Allocator, list_items: std.ArrayListUnmanaged([]const u8)): PayloadView {
        return PayloadView{
            .is_list = true,
            .bytes = "",
            .items = list_items,
            .allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.allocator) {
            _.items.deinit(alloc);
        }
    }

    pub fn itemCount(): usize {
        return _.items.items.len;
    }

    pub fn itemAt(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }
}

/// Cursor over an immutable byte slice for advancing RLP decode state.
pub struct SliceCursor {
    pub data: []const u8,

    pub static fn init(src: []const u8): SliceCursor {
        return SliceCursor{ .data = src };
    }

    pub fn remaining(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn peekByte(): u8? {
        if (_.data.len == 0) return null;
        return _.data[0];
    }

    pub fn advance(*_, cnt: usize): []const u8 {
        const out = _.data[0..cnt];
        _.data = _.data[cnt.._.data.len];
        return out;
    }
}

/// The header of an RLP item.
pub struct Header {
    /// True if list, false if byte string.
    pub list: bool = false,
    /// Length of the payload in bytes.
    pub payload_length: usize = 0,

    pub static fn init(is_list: bool, payload_len: usize): Header {
        return Header{
            .list = is_list,
            .payload_length = payload_len,
        };
    }

    /// Returns the length of the encoded header in bytes.
    pub fn length(): usize {
        return lengthOfLength(_.payload_length);
    }

    /// Returns the total length of the encoded header plus payload.
    pub fn lengthWithPayload(): usize {
        return _.length() + _.payload_length;
    }

    /// Equality check between two headers.
    pub fn eq(other: Header): bool {
        return _.list == other.list and _.payload_length == other.payload_length;
    }

    /// Encodes the header into an `ArrayListUnmanaged(u8)` buffer.
    pub fn encode(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): bool {
        if (_.payload_length < 56) {
            const code: u8 = if (_.list) EMPTY_LIST_CODE else EMPTY_STRING_CODE;
            out.append(allocator, code + (@as(u8, @intCast(_.payload_length)))) catch return false;
            return true;
        }
        let be_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        const len_be = u64ToBeBytesTrimmed(@as(u64, @intCast(_.payload_length)), &be_buf);
        const code: u8 = if (_.list) 0xF7 else 0xB7;
        out.append(allocator, code + (@as(u8, @intCast(len_be.len)))) catch return false;
        out.appendSlice(allocator, len_be) catch return false;
        return true;
    }

    /// Decodes an RLP header from `cursor`, advancing it past the header bytes.
    pub static fn decode(cursor: *SliceCursor): RlpResult(Header) {
        const first_opt = cursor.peekByte();
        if (first_opt == null) {
            return RlpResult(Header).errVal(RlpError.inputTooShort());
        }
        const b = first_opt ?? 0;
        let payload_len: usize = 0;
        let is_list = false;

        if (b <= 0x7F) {
            payload_len = 1;
        } else if (b <= 0xB7) {
            * = cursor.advance(1);
            payload_len = @as(usize, b - EMPTY_STRING_CODE);
            if (payload_len == 1) {
                const next_opt = cursor.peekByte();
                if (next_opt == null) {
                    return RlpResult(Header).errVal(RlpError.inputTooShort());
                }
                if ((next_opt ?? 0) < EMPTY_STRING_CODE) {
                    return RlpResult(Header).errVal(RlpError.nonCanonicalSingleByte());
                }
            }
        } else if (b <= 0xBF or b >= 0xF8) {
            * = cursor.advance(1);
            is_list = b >= 0xF8;
            const code: u8 = if (is_list) 0xF7 else 0xB7;
            const len_of_len: usize = @as(usize, b - code);
            if (cursor.remaining() < len_of_len) {
                return RlpResult(Header).errVal(RlpError.inputTooShort());
            }
            const len_slice = cursor.advance(len_of_len);
            if (len_slice[0] == 0) {
                return RlpResult(Header).errVal(RlpError.leadingZero());
            }
            let decoded_len: u64 = 0;
            if (len_of_len == 1) {
                decoded_len = @as(u64, len_slice[0]);
            } else if (len_of_len == 2) {
                decoded_len = @as(u64, readU16BE(len_slice, 0) ?? 0);
            } else {
                let i: usize = 0;
                while (i < len_of_len) {
                    decoded_len = (decoded_len << 8) | @as(u64, len_slice[i]);
                    i += 1;
                }
            }
            if (decoded_len > @as(u64, std.math.maxInt(usize))) {
                return RlpResult(Header).errVal(RlpError.custom("Input too big"));
            }
            payload_len = @as(usize, @intCast(decoded_len));
            if (payload_len < 56) {
                return RlpResult(Header).errVal(RlpError.nonCanonicalSize());
            }
        } else {
            * = cursor.advance(1);
            is_list = true;
            payload_len = @as(usize, b - EMPTY_LIST_CODE);
        }

        if (cursor.remaining() < payload_len) {
            return RlpResult(Header).errVal(RlpError.inputTooShort());
        }

        return RlpResult(Header).okVal(Header{
            .list = is_list,
            .payload_length = payload_len,
        });
    }

    /// Decodes the next payload from `cursor`, verifying whether it is a list or byte string.
    pub static fn decodeBytes(cursor: *SliceCursor, is_list: bool): RlpResult([]const u8) {
        const hdr_res = Header.decode(cursor);
        if (hdr_res.isErr()) {
            return RlpResult([]const u8).errVal(hdr_res.err);
        }
        const h = hdr_res.value;
        if (h.list != is_list) {
            const err = if (is_list) RlpError.unexpectedString() else RlpError.unexpectedList();
            return RlpResult([]const u8).errVal(err);
        }
        const bytes = cursor.advance(h.payload_length);
        return RlpResult([]const u8).okVal(bytes);
    }

    /// Decodes a UTF-8 validated string slice from `cursor`.
    pub static fn decodeStr(cursor: *SliceCursor): RlpResult([]const u8) {
        const res = Header.decodeBytes(cursor, false);
        if (res.isErr()) return res;
        if (!std.unicode.utf8ValidateSlice(res.value)) {
            return RlpResult([]const u8).errVal(RlpError.custom("invalid string"));
        }
        return res;
    }

    /// Extracts the next payload as a structured `PayloadView` (byte string or list of raw RLP items).
    pub static fn decodeRaw(allocator: std.mem.Allocator, cursor: *SliceCursor): RlpResult(PayloadView) {
        const hdr_res = Header.decode(cursor);
        if (hdr_res.isErr()) {
            return RlpResult(PayloadView).errVal(hdr_res.err);
        }
        const h = hdr_res.value;
        const payload = cursor.advance(h.payload_length);
        if (!h.list) {
            return RlpResult(PayloadView).okVal(PayloadView.fromString(payload));
        }

        let items = ManagedVec<[]const u8>.init(allocator);
        let rest = SliceCursor.init(payload);
        while (!rest.isEmpty()) {
            const item_start = rest.data;
            const sub_res = Header.decode(&rest);
            if (sub_res.isErr()) {
                items.deinit();
                return RlpResult(PayloadView).errVal(sub_res.err);
            }
            * = rest.advance(sub_res.value.payload_length);
            const item_len = item_start.len - rest.remaining();
            items.push(item_start[0..item_len]) catch {
                items.deinit();
                return RlpResult(PayloadView).errVal(RlpError.custom("out of memory"));
            };
        }
        return RlpResult(PayloadView).okVal(PayloadView.fromList(allocator, items));
    }
}
