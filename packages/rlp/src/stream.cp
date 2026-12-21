// Streaming RLP encoder (mirrors `src/stream.rs` & `src/impls.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { EncoderError } from "./error.cp";

struct ListInfo {
    position: usize,
    current: usize,
    max: usize?,

    static fn init(position: usize, max: usize?): ListInfo {
        return ListInfo {
            position: position,
            current: 0,
            max: max,
        };
    }
}

/// Low-level RLP byte/header encoder operating on an `ArrayList(u8)`.
pub struct BasicEncoder {
    alloc: std.mem.Allocator,
    buffer: *std.ArrayList(u8),
    start_pos: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        buffer: *std.ArrayList(u8),
        start_pos: usize,
    ): BasicEncoder {
        return BasicEncoder {
            alloc: alloc,
            buffer: buffer,
            start_pos: start_pos,
        };
    }

    fn totalWritten(): usize {
        return _.buffer.*.items.len - _.start_pos;
    }

    /// Insert big-endian minimal length bytes at `position` (relative to `start_pos`).
    /// Returns the number of inserted bytes (1..=8).
    fn insertSize(*_, size: usize, position: usize): u8 ! EncoderError {
        let be_buf: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let tmp = size;
        let n: usize = 0;
        while (tmp > 0) {
            be_buf[7 - n] = @intCast(tmp & 0xFF);
            tmp >>= 8;
            n += 1;
        }
        if (n == 0) {
            n = 1;
        }
        const slice = be_buf[8 - n .. 8];
        const abs_pos = _.start_pos + position;
        const old_len = _.buffer.*.items.len;
        _.buffer.*.ensureUnusedCapacity(_.alloc, n) catch return EncoderError.OutOfMemory;
        _.buffer.*.appendSliceAssumeCapacity(slice);
        // Shift existing tail [abs_pos..old_len] right by n bytes, and place `slice` at [abs_pos..abs_pos+n]
        if (abs_pos < old_len) {
            let i: usize = old_len;
            while (i > abs_pos) {
                i -= 1;
                _.buffer.*.items[i + n] = _.buffer.*.items[i];
            }
            for (k of 0..n) {
                _.buffer.*.items[abs_pos + k] = slice[k];
            }
        }
        return @intCast(n);
    }

    /// Patch the reserved 1-byte list header at `start_pos + pos - 1` (and insert length bytes if > 55).
    pub fn insertListPayload(*_, len: usize, pos: usize): void ! EncoderError {
        if (len <= 55) {
            _.buffer.*.items[_.start_pos + pos - 1] = 0xC0 + @as(u8, @intCast(len));
        } else {
            const inserted = try _.insertSize(len, pos);
            _.buffer.*.items[_.start_pos + pos - 1] = 0xF7 + inserted;
        }
    }

    /// Encode a byte slice as an RLP data item and append it to the buffer.
    pub fn encodeValue(*_, value: []const u8): void ! EncoderError {
        if (value.len == 0) {
            _.buffer.*.append(_.alloc, 0x80) catch return EncoderError.OutOfMemory;
            return;
        }
        if (value.len == 1 && value[0] < 0x80) {
            _.buffer.*.append(_.alloc, value[0]) catch return EncoderError.OutOfMemory;
            return;
        }
        if (value.len <= 55) {
            _.buffer.*.ensureUnusedCapacity(_.alloc, 1 + value.len) catch return EncoderError.OutOfMemory;
            _.buffer.*.appendAssumeCapacity(0x80 + @as(u8, @intCast(value.len)));
            _.buffer.*.appendSliceAssumeCapacity(value);
            return;
        }
        // Long string (> 55 bytes)
        let be_buf: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        let tmp = value.len;
        let len_bytes: usize = 0;
        while (tmp > 0) {
            be_buf[7 - len_bytes] = @intCast(tmp & 0xFF);
            tmp >>= 8;
            len_bytes += 1;
        }
        _.buffer.*.ensureUnusedCapacity(_.alloc, 1 + len_bytes + value.len) catch return EncoderError.OutOfMemory;
        _.buffer.*.appendAssumeCapacity(0xB7 + @as(u8, @intCast(len_bytes)));
        _.buffer.*.appendSliceAssumeCapacity(be_buf[8 - len_bytes .. 8]);
        _.buffer.*.appendSliceAssumeCapacity(value);
    }
}

/// Appendable RLP encoder supporting nested bounded and unbounded lists (mirrors `rlp::RlpStream`).
pub struct RlpStream {
    alloc: std.mem.Allocator,
    unfinished_lists: std.ArrayList(ListInfo),
    start_pos: usize,
    buffer: std.ArrayList(u8),
    finished_list: bool,

    /// Initialize an empty `RlpStream`.
    pub static fn init(alloc: std.mem.Allocator): RlpStream {
        return RlpStream {
            alloc: alloc,
            unfinished_lists: .empty,
            start_pos: 0,
            buffer: .empty,
            finished_list: false,
        };
    }

    /// Initialize an `RlpStream` pre-allocated with `capacity` bytes.
    pub static fn initWithCapacity(
        alloc: std.mem.Allocator,
        capacity: usize,
    ): RlpStream ! EncoderError {
        let buf = OwnedBytes.init(alloc);
        buf.reserve(capacity) catch return EncoderError.OutOfMemory;
        return RlpStream {
            alloc: alloc,
            unfinished_lists: .empty,
            start_pos: 0,
            buffer: buf,
            finished_list: false,
        };
    }

    /// Initialize an `RlpStream` and immediately begin a bounded list of `list_len` items.
    pub static fn initList(
        alloc: std.mem.Allocator,
        list_len: usize,
    ): RlpStream ! EncoderError {
        let s = RlpStream.init(alloc);
        errdefer s.deinit();
        try s.beginList(list_len);
        return s;
    }

    /// Release all internal buffers owned by this stream.
    pub fn deinit(*_) {
        _.unfinished_lists.deinit(_.alloc);
        _.buffer.deinit(_.alloc);
    }

    fn totalWritten(): usize {
        return _.buffer.items.len - _.start_pos;
    }

    /// Return a `BasicEncoder` borrowing this stream's buffer.
    pub fn encoder(*_): BasicEncoder {
        return BasicEncoder.init(_.alloc, &_.buffer, _.start_pos);
    }

    /// Append empty data (`0x80`, representing null / 0 / empty string).
    pub fn appendEmptyData(*_): void ! EncoderError {
        _.buffer.append(_.alloc, 0x80) catch return EncoderError.OutOfMemory;
        try _.noteAppended(1);
    }

    /// Append pre-serialized raw RLP bytes representing `item_count` items.
    pub fn appendRaw(*_, bytes: []const u8, item_count: usize): void ! EncoderError {
        _.buffer.appendSlice(_.alloc, bytes) catch return EncoderError.OutOfMemory;
        try _.noteAppended(item_count);
    }

    /// Append a byte slice as an RLP data item.
    pub fn appendBytes(*_, value: []const u8): void ! EncoderError {
        _.finished_list = false;
        let enc = _.encoder();
        try enc.encodeValue(value);
        if (!_.finished_list) {
            try _.noteAppended(1);
        }
    }

    /// Append a UTF-8 string as an RLP data item.
    pub fn appendString(*_, value: []const u8): void ! EncoderError {
        try _.appendBytes(value);
    }

    /// Append a `bool` (`false` -> `0x80`, `true` -> `0x01`).
    pub fn appendBool(*_, value: bool): void ! EncoderError {
        if (value) {
            const one: [1]u8 = [ 1 ];
            try _.appendBytes(&one);
            return;
        }
        try _.appendEmptyData();
    }

    /// Append an unsigned integer (`u8`, `u16`, `u32`, `u64`, `u128`, `usize`) in canonical minimal big-endian form.
    pub fn appendUint(*_, comptime T: type, value: T): void ! EncoderError {
        if (value == 0) {
            try _.appendEmptyData();
            return;
        }
        const byte_count = @sizeOf(T);
        let buf: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ];
        let tmp = value;
        let n: usize = 0;
        while (tmp > 0) {
            buf[15 - n] = @intCast(tmp & 0xFF);
            if (byte_count > 1) {
                tmp >>= 8;
            } else {
                tmp = @as(T, 0);
            }
            n += 1;
        }
        try _.appendBytes(buf[16 - n .. 16]);
    }

    pub fn appendU8(*_, value: u8): void ! EncoderError { try _.appendUint(u8, value); }
    pub fn appendU16(*_, value: u16): void ! EncoderError { try _.appendUint(u16, value); }
    pub fn appendU32(*_, value: u32): void ! EncoderError { try _.appendUint(u32, value); }
    pub fn appendU64(*_, value: u64): void ! EncoderError { try _.appendUint(u64, value); }
    pub fn appendU128(*_, value: u128): void ! EncoderError { try _.appendUint(u128, value); }
    pub fn appendUsize(*_, value: usize): void ! EncoderError { try _.appendUint(usize, value); }

    /// Append an optional byte slice (`null` -> empty data `0x80`, non-null -> encoded bytes).
    pub fn appendOptionalBytes(*_, value: ([]const u8)?): void ! EncoderError {
        if (v := value) {
            try _.appendBytes(v);
            return;
        }
        try _.appendEmptyData();
    }

    /// Append a list of byte slices.
    pub fn appendListBytes(*_, values: []const []const u8): void ! EncoderError {
        try _.beginList(values.len);
        for (i of 0..values.len) {
            try _.appendBytes(values[i]);
        }
    }

    /// Append a list of `u64` values.
    pub fn appendListU64(*_, values: []const u64): void ! EncoderError {
        try _.beginList(values.len);
        for (i of 0..values.len) {
            try _.appendU64(values[i]);
        }
    }

    /// Begin a new bounded list with `list_len` expected items.
    pub fn beginList(*_, list_len: usize): void ! EncoderError {
        _.finished_list = false;
        if (list_len == 0) {
            // Empty list is immediately 0xC0
            _.buffer.append(_.alloc, 0xC0) catch return EncoderError.OutOfMemory;
            try _.noteAppended(1);
            _.finished_list = true;
            return;
        }
        // Reserve 1 placeholder byte for the list prefix
        _.buffer.append(_.alloc, 0) catch return EncoderError.OutOfMemory;
        const pos = _.totalWritten();
        _.unfinished_lists.append(_.alloc, ListInfo.init(pos, list_len)) catch {
            return EncoderError.OutOfMemory;
        };
    }

    /// Begin a new unbounded list; must later be closed via `finalizeUnboundedList()`.
    pub fn beginUnboundedList(*_): void ! EncoderError {
        _.finished_list = false;
        _.buffer.append(_.alloc, 0) catch return EncoderError.OutOfMemory;
        const pos = _.totalWritten();
        _.unfinished_lists.append(_.alloc, ListInfo.init(pos, null)) catch {
            return EncoderError.OutOfMemory;
        };
    }

    /// Finalize the innermost open unbounded list.
    pub fn finalizeUnboundedList(*_): void ! EncoderError {
        if (_.unfinished_lists.items.len == 0) {
            return EncoderError.InvalidListState;
        }
        const top = _.unfinished_lists.items[_.unfinished_lists.items.len - 1];
        if (top.max != null) {
            return EncoderError.InvalidListState;
        }
        * = _.unfinished_lists.pop();
        const payload_len = _.totalWritten() - top.position;
        let enc = _.encoder();
        try enc.insertListPayload(payload_len, top.position);
        try _.noteAppended(1);
        _.finished_list = true;
    }

    /// Estimate the total encoded size in bytes if `add` extra bytes are appended.
    pub fn estimateSize(add: usize): usize {
        let total = _.totalWritten() + add;
        let base_size = total;
        let idx = _.unfinished_lists.items.len;
        while (idx > 0) {
            idx -= 1;
            const info = _.unfinished_lists.items[idx];
            const list_payload = total - info.position;
            if (list_payload > 55) {
                let tmp = list_payload;
                let size_bytes: usize = 0;
                while (tmp > 0) {
                    tmp >>= 8;
                    size_bytes += 1;
                }
                base_size += size_bytes;
                total += size_bytes;
            }
        }
        return base_size;
    }

    /// Return current estimated RLP size in bytes.
    pub fn len(): usize {
        return _.estimateSize(0);
    }

    /// Returns true if no bytes have been written to the stream.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Clear all written bytes and unfinished list state.
    pub fn clear(*_) {
        _.buffer.shrinkRetainingCapacity(_.start_pos);
        _.unfinished_lists.clearRetainingCapacity();
        _.finished_list = false;
    }

    /// Returns true if all opened lists have been finalized.
    pub fn isFinished(): bool {
        return _.unfinished_lists.items.len == 0;
    }

    /// Borrow the raw encoded bytes currently in the buffer.
    pub fn asRaw(): []const u8 {
        return _.buffer.items;
    }

    /// Return a copy of the finished RLP bytes owned by the caller.
    /// Returns `EncoderError.UnfinishedList` if any list is still open.
    pub fn out(alloc: std.mem.Allocator): ([]u8) ! EncoderError {
        if (!_.isFinished()) {
            return EncoderError.UnfinishedList;
        }
        return unsafe { alloc.dupe(u8, _.buffer.items) } catch EncoderError.OutOfMemory;
    }

    /// Transfer ownership of the finished internal byte slice out of the stream.
    pub fn toOwnedSlice(*_): ([]u8) ! EncoderError {
        if (!_.isFinished()) {
            return EncoderError.UnfinishedList;
        }
        return _.buffer.toOwnedSlice(_.alloc) catch EncoderError.OutOfMemory;
    }

    fn noteAppended(*_, inserted_items: usize): void ! EncoderError {
        if (_.unfinished_lists.items.len == 0) {
            return;
        }
        const back = _.unfinished_lists.items.len - 1;
        _.unfinished_lists.items[back].current += inserted_items;

        let should_finish = false;
        if (max_val := _.unfinished_lists.items[back].max) {
            if (_.unfinished_lists.items[back].current > max_val) {
                return EncoderError.ListOverflow;
            }
            should_finish = _.unfinished_lists.items[back].current == max_val;
        }

        if (should_finish) {
            const finished = _.unfinished_lists.pop().?;
            const payload_len = _.totalWritten() - finished.position;
            let enc = _.encoder();
            try enc.insertListPayload(payload_len, finished.position);
            try _.noteAppended(1);
        }
        _.finished_list = should_finish;
    }
}
