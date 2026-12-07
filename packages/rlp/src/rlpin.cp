// RLP decoding view, PayloadInfo, Prototype, and iterator (mirrors `src/rlpin.rs` & `src/impls.rs`).

const std = @import("std");
import { DecoderError } from "./error.cp";

/// Cached (index, byte_offset) pair for O(1) sequential list indexing.
struct OffsetCache {
    index: usize,
    offset: usize,

    static fn init(index: usize, offset: usize): OffsetCache {
        return OffsetCache { index: index, offset: offset };
    }
}

/// RLP item prototype classification.
pub const Prototype = union(enum) {
    /// Empty (0 bytes).
    null_val: void,
    /// Byte string with payload length.
    data: usize,
    /// List with item count.
    list: usize,
};

/// Stores basic header and payload length metadata about an RLP item.
pub struct PayloadInfo {
    /// Header length in bytes.
    pub header_len: usize,
    /// Value payload length in bytes.
    pub value_len: usize,

    pub static fn init(header_len: usize, value_len: usize): PayloadInfo {
        return PayloadInfo { header_len: header_len, value_len: value_len };
    }

    /// Total size in bytes of this RLP item (`header_len + value_len`).
    pub fn total(): usize {
        return _.header_len + _.value_len;
    }

    /// Decode `PayloadInfo` from the leading header bytes of an RLP item.
    pub static fn from(header_bytes: []const u8): PayloadInfo ! DecoderError {
        if (header_bytes.len == 0) {
            return DecoderError.RlpIsTooShort;
        }
        const l = header_bytes[0];
        if (l <= 0x7F) {
            return PayloadInfo.init(0, 1);
        } else if (l <= 0xB7) {
            return PayloadInfo.init(1, (l - 0x80) as usize);
        } else if (l <= 0xBF) {
            const len_of_len = (l - 0xB7) as usize;
            return calculatePayloadInfo(header_bytes, len_of_len, false);
        } else if (l <= 0xF7) {
            return PayloadInfo.init(1, (l - 0xC0) as usize);
        } else {
            const len_of_len = (l - 0xF7) as usize;
            return calculatePayloadInfo(header_bytes, len_of_len, true);
        }
    }
}

/// Decode a big-endian unsigned integer (`usize`) from minimal big-endian bytes.
pub fn decodeUsize(bytes: []const u8): usize ! DecoderError {
    const max_bytes = @sizeOf(usize);
    if (bytes.len > max_bytes) {
        return DecoderError.RlpInvalidLength;
    }
    if (bytes.len == 0) {
        return 0;
    }
    if (bytes[0] == 0) {
        return DecoderError.RlpInvalidIndirection;
    }
    let val: usize = 0;
    for (i of 0..bytes.len) {
        val = (val << 8) | (bytes[i] as usize);
    }
    return val;
}

fn calculatePayloadInfo(
    header_bytes: []const u8,
    len_of_len: usize,
    is_list: bool,
): PayloadInfo ! DecoderError {
    const header_len = 1 + len_of_len;
    if (header_bytes.len < 2) {
        return DecoderError.RlpIsTooShort;
    }
    if (header_bytes[1] == 0) {
        return if (is_list) DecoderError.RlpListLenWithZeroPrefix else DecoderError.RlpDataLenWithZeroPrefix;
    }
    if (header_bytes.len < header_len) {
        return DecoderError.RlpIsTooShort;
    }
    const value_len = try decodeUsize(header_bytes[1..header_len]);
    if (value_len <= 55) {
        return DecoderError.RlpInvalidIndirection;
    }
    return PayloadInfo.init(header_len, value_len);
}

/// Low-level stateless RLP byte-slice decoder.
pub struct BasicDecoder {
    /// Parse `PayloadInfo` and validate that `bytes` holds the declared payload.
    pub static fn payloadInfo(bytes: []const u8): PayloadInfo ! DecoderError {
        const pi = try PayloadInfo.from(bytes);
        if (bytes.len == 0) {
            return DecoderError.RlpIsTooShort;
        }
        // Single-byte canonical check: 0x81 followed by byte < 0x80 is non-canonical
        if (bytes[0] == 0x81 && bytes.len >= 2 && bytes[1] < 0x80) {
            return DecoderError.RlpInvalidIndirection;
        }
        const total = std.math.add(usize, pi.header_len, pi.value_len) catch {
            return DecoderError.RlpInvalidLength;
        };
        if (total > bytes.len) {
            return DecoderError.RlpIsTooShort;
        }
        return pi;
    }

    /// Validate that `bytes` contains exactly one RLP item with no trailing bytes.
    pub static fn payloadInfoExact(bytes: []const u8): PayloadInfo ! DecoderError {
        const pi = try BasicDecoder.payloadInfo(bytes);
        const total = pi.total();
        if (total < bytes.len) {
            return DecoderError.RlpIsTooBig;
        }
        return pi;
    }
}

/// Result of `Rlp.atWithOffset`: the sub-item view and its byte offset in the parent slice.
pub struct RlpAtResult {
    pub rlp: Rlp,
    pub offset: usize,
}

/// Data-oriented view onto an RLP-encoded byte slice (mirrors `rlp::Rlp<'a>`).
pub struct Rlp {
    bytes: []const u8,
    offset_cache: OffsetCache?,
    count_cache: usize?,

    /// Construct a new `Rlp` view over `bytes`.
    pub static fn init(bytes: []const u8): Rlp {
        return Rlp {
            bytes: bytes,
            offset_cache: null,
            count_cache: null,
        };
    }

    /// Return the underlying raw RLP bytes.
    pub fn asRaw(): []const u8 {
        return _.bytes;
    }

    /// Return the `Prototype` (`null_val`, `data(len)`, or `list(count)`).
    pub fn prototype(): Prototype ! DecoderError {
        if (_.isData()) {
            const sz = try _.size();
            return Prototype { .data = sz };
        } else if (_.isList()) {
            const cnt = try _.itemCount();
            return Prototype { .list = cnt };
        } else {
            return Prototype { .null_val = {} };
        }
    }

    /// Compute `PayloadInfo` for this RLP item.
    pub fn payloadInfo(): PayloadInfo ! DecoderError {
        return BasicDecoder.payloadInfo(_.bytes);
    }

    /// Return the raw payload bytes of a data item (fails if this is a list).
    pub fn data(): ([]const u8) ! DecoderError {
        if (!_.isData()) {
            return DecoderError.RlpExpectedToBeData;
        }
        const pi = try BasicDecoder.payloadInfoExact(_.bytes);
        return _.bytes[pi.header_len .. pi.header_len + pi.value_len];
    }

    /// Return the number of items in a list (fails if this is not a list).
    pub fn itemCount(): usize ! DecoderError {
        if (!_.isList()) {
            return DecoderError.RlpExpectedToBeList;
        }
        if (cached := _.count_cache) {
            return cached;
        }
        const pi = try BasicDecoder.payloadInfo(_.bytes);
        const end = pi.total();
        let pos = pi.header_len;
        let count: usize = 0;
        while (pos < end) {
            const item_pi = try BasicDecoder.payloadInfo(_.bytes[pos..end]);
            pos += item_pi.total();
            count += 1;
        }
        if (pos != end) {
            return DecoderError.RlpInconsistentLengthAndData;
        }
        return count;
    }

    /// Return the payload byte length for data items, or item count for lists.
    pub fn size(): usize ! DecoderError {
        if (_.isData()) {
            const pi = try BasicDecoder.payloadInfo(_.bytes);
            return pi.value_len;
        }
        if (_.isList()) {
            return _.itemCount();
        }
        return 0;
    }

    /// Return the `index`-th child `Rlp` element of a list.
    pub fn at(index: usize): Rlp ! DecoderError {
        const res = try _.atWithOffset(index);
        return res.rlp;
    }

    /// Return the `index`-th child `Rlp` element and its byte offset inside this list.
    pub fn atWithOffset(index: usize): RlpAtResult ! DecoderError {
        if (!_.isList()) {
            return DecoderError.RlpExpectedToBeList;
        }
        const pi = try BasicDecoder.payloadInfo(_.bytes);
        const end = pi.total();
        let pos = pi.header_len;
        let cur: usize = 0;

        if (cache := _.offset_cache) {
            if (cache.index <= index && cache.offset <= end) {
                cur = cache.index;
                pos = cache.offset;
            }
        }

        while (cur < index) {
            if (pos >= end) {
                return DecoderError.RlpIncorrectListLen;
            }
            const item_pi = try BasicDecoder.payloadInfo(_.bytes[pos..end]);
            pos += item_pi.total();
            cur += 1;
        }

        if (pos >= end) {
            return DecoderError.RlpIncorrectListLen;
        }
        const target_pi = try BasicDecoder.payloadInfo(_.bytes[pos..end]);
        const target_end = pos + target_pi.total();
        return RlpAtResult {
            rlp: Rlp.init(_.bytes[pos..target_end]),
            offset: pos,
        };
    }

    /// Returns true if the underlying slice is empty (`bytes.len == 0`).
    pub fn isNull(): bool {
        return _.bytes.len == 0;
    }

    /// Returns true if this item represents empty data (`0x80`) or empty list (`0xC0`) or null.
    pub fn isEmpty(): bool {
        if (_.bytes.len == 0) {
            return true;
        }
        return _.bytes[0] == 0x80 || _.bytes[0] == 0xC0;
    }

    /// Returns true if this item can represent a valid minimal RLP integer.
    pub fn isInt(): bool {
        if (_.bytes.len == 0) {
            return false;
        }
        const b = _.bytes[0];
        return b < 0x80 || (b >= 0x80 && b < 0xC0);
    }

    /// Returns true if this item is RLP data (single byte or byte string).
    pub fn isData(): bool {
        return _.bytes.len > 0 && _.bytes[0] < 0xC0;
    }

    /// Returns true if this item is an RLP list.
    pub fn isList(): bool {
        return _.bytes.len > 0 && _.bytes[0] >= 0xC0;
    }

    /// Returns true if this item is a single literal byte (`0x00..=0x7F`).
    pub fn isLiteral(): bool {
        return _.bytes.len == 1 && _.bytes[0] < 0x80;
    }

    /// Decode this data item as a `bool` (`0x80` -> `false`, `0x01` -> `true`).
    pub fn asBool(): bool ! DecoderError {
        const d = try _.data();
        if (d.len == 0) {
            return false;
        }
        if (d.len == 1 && d[0] == 1) {
            return true;
        }
        return DecoderError.RlpInvalidIndirection;
    }

    /// Decode this data item as a big-endian unsigned integer of type `T` (`u8`, `u16`, `u32`, `u64`, `u128`, `usize`).
    pub fn asUint(comptime T: type): T ! DecoderError {
        const d = try _.data();
        const max_bytes = @sizeOf(T);
        if (d.len > max_bytes) {
            return DecoderError.RlpInvalidLength;
        }
        if (d.len == 0) {
            return @as(T, 0);
        }
        if (d[0] == 0) {
            return DecoderError.RlpInvalidIndirection;
        }
        let val: T = @as(T, 0);
        for (i of 0..d.len) {
            if (max_bytes > 1) {
                val = (val << 8) | @as(T, d[i]);
            } else {
                val = @as(T, d[i]);
            }
        }
        return val;
    }

    pub fn asU8(): u8 ! DecoderError { return _.asUint(u8); }
    pub fn asU16(): u16 ! DecoderError { return _.asUint(u16); }
    pub fn asU32(): u32 ! DecoderError { return _.asUint(u32); }
    pub fn asU64(): u64 ! DecoderError { return _.asUint(u64); }
    pub fn asU128(): u128 ! DecoderError { return _.asUint(u128); }
    pub fn asUsize(): usize ! DecoderError { return _.asUint(usize); }

    /// Decode this data item as a borrowed byte slice (alias of `data()`).
    pub fn asBytes(): ([]const u8) ! DecoderError {
        return _.data();
    }

    /// Decode this data item as an owned `[]u8` allocated with `alloc`.
    pub fn asOwnedBytes(alloc: std.mem.Allocator): ([]u8) ! DecoderError {
        const d = try _.data();
        return alloc.dupe(u8, d) catch DecoderError.OutOfMemory;
    }

    /// Decode the `index`-th element of a list as a borrowed byte slice.
    pub fn bytesAt(index: usize): ([]const u8) ! DecoderError {
        const elem = try _.at(index);
        return elem.data();
    }

    /// Decode the `index`-th element of a list as an unsigned integer `T`.
    pub fn uintAt(comptime T: type, index: usize): T ! DecoderError {
        const elem = try _.at(index);
        return elem.asUint(T);
    }

    /// Decode the `index`-th element of a list as `bool`.
    pub fn boolAt(index: usize): bool ! DecoderError {
        const elem = try _.at(index);
        return elem.asBool();
    }

    /// Decode all elements of a list as borrowed byte slices.
    pub fn asListBytes(alloc: std.mem.Allocator): std.ArrayList([]const u8) ! DecoderError {
        if (!_.isList()) {
            return DecoderError.RlpExpectedToBeList;
        }
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(alloc);

        let it = try _.iter();
        while (item := try it.next()) {
            const d = try item.data();
            out.append(alloc, d) catch return DecoderError.OutOfMemory;
        }
        return out;
    }

    /// Decode all elements of a list as `u64` values.
    pub fn asListU64(alloc: std.mem.Allocator): std.ArrayList(u64) ! DecoderError {
        if (!_.isList()) {
            return DecoderError.RlpExpectedToBeList;
        }
        let out: std.ArrayList(u64) = .empty;
        errdefer out.deinit(alloc);

        let it = try _.iter();
        while (item := try it.next()) {
            const v = try item.asU64();
            out.append(alloc, v) catch return DecoderError.OutOfMemory;
        }
        return out;
    }

    /// Return a streaming iterator over elements of an RLP list.
    pub fn iter(): RlpIterator ! DecoderError {
        if (!_.isList()) {
            return DecoderError.RlpExpectedToBeList;
        }
        const pi = try BasicDecoder.payloadInfo(_.bytes);
        return RlpIterator {
            rlp_bytes: _.bytes,
            pos: pi.header_len,
            end: pi.total(),
        };
    }

    /// Format this RLP item into a human-readable string (mirrors `Display for Rlp`).
    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8) ! DecoderError {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeDisplay(alloc, &out);
        return out.toOwnedSlice(alloc) catch DecoderError.OutOfMemory;
    }

    fn writeDisplay(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): void ! DecoderError {
        const proto = try _.prototype();
        switch (proto) {
            .null_val => {
                out.appendSlice(alloc, "null") catch return DecoderError.OutOfMemory;
            },
            .data => {
                const d = try _.data();
                out.appendSlice(alloc, "\"0x") catch return DecoderError.OutOfMemory;
                const hex_chars: []const u8 = "0123456789abcdef";
                for (i of 0..d.len) {
                    const b = d[i];
                    out.append(alloc, hex_chars[(b >> 4) & 0x0F]) catch return DecoderError.OutOfMemory;
                    out.append(alloc, hex_chars[b & 0x0F]) catch return DecoderError.OutOfMemory;
                }
                out.append(alloc, '"') catch return DecoderError.OutOfMemory;
            },
            .list => {
                out.append(alloc, '[') catch return DecoderError.OutOfMemory;
                let it = try _.iter();
                let first = true;
                while (item := try it.next()) {
                    if (!first) {
                        out.appendSlice(alloc, ", ") catch return DecoderError.OutOfMemory;
                    }
                    first = false;
                    try item.writeDisplay(alloc, out);
                }
                out.append(alloc, ']') catch return DecoderError.OutOfMemory;
            },
        }
    }
}

/// Iterator over the elements of an RLP list (mirrors `rlp::RlpIterator<'a>`).
pub struct RlpIterator {
    rlp_bytes: []const u8,
    pos: usize,
    end: usize,

    /// Return the next child `Rlp` item, or `null` when all items have been yielded.
    pub fn next(*_): (Rlp?) ! DecoderError {
        if (_.pos >= _.end) {
            return null;
        }
        const pi = try BasicDecoder.payloadInfo(_.rlp_bytes[_.pos .. _.end]);
        const item_end = _.pos + pi.total();
        const item = Rlp.init(_.rlp_bytes[_.pos .. item_end]);
        _.pos = item_end;
        return item;
    }
}
