// packages/parity-scale-codec/src/io.cp
// 1:1 port of parity-scale-codec@3.7.5 `Input`, `Output`, `CountedInput`,
// `DepthTrackingInput`, `MemTrackingInput`, `PrefixInput`, `DecodeFinished`, and `TypeInfo`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    DECODE_MAX_DEPTH_MSG,
    DECODE_OOM_MSG,
    NOT_ENOUGH_DATA_MSG,
    ScaleError,
    DecodeU8Result,
} from "./error.cp";

/// Type information passed to `Encode.encodedKind` matching `parity_scale_codec::TypeInfo`.
pub enum TypeInfo {
    /// A primitive or fixed-size scalar type.
    Primitive,
    /// A compact-encoded integer.
    Compact,
    /// A dynamically sized sequence / vector / string.
    Sequence,
    /// A composite struct or tuple.
    Composite,
    /// A tagged enum / variant type.
    Variant,
}

/// Marker type returned when decoding has finished and no further decoding should occur
/// (`parity_scale_codec::DecodeFinished`).
pub struct DecodeFinished {
    pub marker: u8,

    pub static fn finished(): DecodeFinished {
        return DecodeFinished { marker: 0 };
    }
}

/// Core byte-slice `Input` stream with optional recursion-depth tracking,
/// heap-memory tracking, byte counting, and single-byte prefix injection.
///
/// Mirrors `Input` for `&[u8]`, `CountedInput`, `DepthTrackingInput`,
/// `MemTrackingInput`, and `PrefixInput` in `parity-scale-codec@3.7.5`.
pub struct SliceInput {
    /// Remaining unread bytes.
    pub data: []const u8,
    /// Current read cursor offset into `data`.
    pub pos: usize,
    /// Optional single prefix byte (used by `Compact` decoding, matching `PrefixInput`).
    pub prefix: u8?,
    /// Total number of bytes successfully read (matching `CountedInput`).
    pub bytes_read: u64,
    /// Current recursion depth (`descendRef` / `ascendRef`).
    pub depth: u32,
    /// Optional maximum recursion depth (`DepthTrackingInput`).
    pub max_depth: u32?,
    /// Total heap memory accounted via `onBeforeAllocMem` (`MemTrackingInput`).
    pub used_mem: usize,
    /// Optional maximum heap memory limit (`MemTrackingInput`).
    pub mem_limit: usize?,

    /// Create a new `SliceInput` over `bytes`.
    pub static fn init(bytes: []const u8): SliceInput {
        return SliceInput {
            data: bytes,
            pos: 0,
            prefix: null,
            bytes_read: 0,
            depth: 0,
            max_depth: null,
            used_mem: 0,
            mem_limit: null,
        };
    }

    /// Create a `SliceInput` with a maximum recursion depth limit.
    pub static fn initWithDepthLimit(bytes: []const u8, limit: u32): SliceInput {
        return SliceInput {
            data: bytes,
            pos: 0,
            prefix: null,
            bytes_read: 0,
            depth: 0,
            max_depth: limit,
            used_mem: 0,
            mem_limit: null,
        };
    }

    /// Create a `SliceInput` with a maximum heap memory allocation limit.
    pub static fn initWithMemLimit(bytes: []const u8, limit: usize): SliceInput {
        return SliceInput {
            data: bytes,
            pos: 0,
            prefix: null,
            bytes_read: 0,
            depth: 0,
            max_depth: null,
            used_mem: 0,
            mem_limit: limit,
        };
    }

    /// Returns the number of unread bytes remaining (including any injected prefix byte).
    pub fn remainingLen(): usize {
        const base = _.data.len - _.pos;
        const extra: usize = if (_.prefix != null) 1 else 0;
        return base + extra;
    }

    /// Returns `true` if all bytes have been consumed.
    pub fn isEmpty(): bool {
        return _.remainingLen() == 0;
    }

    /// Returns the unread slice of the underlying buffer (excluding any prefix byte).
    pub fn remainingSlice(): []const u8 {
        return _.data[_.pos.._.data.len];
    }

    /// Returns the total number of bytes successfully read so far (`CountedInput::count`).
    pub fn count(): u64 {
        return _.bytes_read;
    }

    /// Returns the total heap memory accounted so far (`MemTrackingInput::used_mem`).
    pub fn usedMem(): usize {
        return _.used_mem;
    }

    /// Injects a single prefix byte to be returned before the next unread byte.
    pub fn setPrefix(*_, byte: u8) {
        _.prefix = byte;
    }

    /// Read a single byte from the input (`Input::read_byte`).
    pub fn readByte(*_): DecodeU8Result {
        if (p := _.prefix) {
            _.prefix = null;
            _.bytes_read = _.bytes_read +| 1;
            return DecodeU8Result.ok(p);
        }
        if (_.pos >= _.data.len) {
            return DecodeU8Result.fail(ScaleError.fromStr(NOT_ENOUGH_DATA_MSG));
        }
        const b = _.data[_.pos];
        _.pos += 1;
        _.bytes_read = _.bytes_read +| 1;
        return DecodeU8Result.ok(b);
    }

    /// Read exact `into.len` bytes into `into` (`Input::read`).
    /// On error, the input cursor and byte counter are not advanced.
    pub fn read(*_, into: []u8): ScaleError? {
        if (into.len == 0) return null;
        if (_.remainingLen() < into.len) {
            return ScaleError.fromStr(NOT_ENOUGH_DATA_MSG);
        }
        let dst_idx: usize = 0;
        if (p := _.prefix) {
            _.prefix = null;
            into[0] = p;
            dst_idx = 1;
        }
        const need = into.len - dst_idx;
        if (need > 0) {
            @memcpy(into[dst_idx..into.len], _.data[_.pos .. _.pos + need]);
            _.pos += need;
        }
        _.bytes_read = _.bytes_read +| @as(u64, @intCast(into.len));
        return null;
    }

    /// Enter a nested decoding frame, checking the optional depth limit (`Input::descend_ref`).
    pub fn descendRef(*_): ScaleError? {
        _.depth += 1;
        if (limit := _.max_depth) {
            if (_.depth > limit) {
                return ScaleError.fromStr(DECODE_MAX_DEPTH_MSG);
            }
        }
        return null;
    }

    /// Leave a nested decoding frame (`Input::ascend_ref`).
    pub fn ascendRef(*_) {
        if (_.depth > 0) {
            _.depth -= 1;
        }
    }

    /// Account for an upcoming heap allocation of `size` bytes (`Input::on_before_alloc_mem`).
    /// Returns `DECODE_OOM_MSG` if `used_mem >= mem_limit` (matching Parity's exact `>=` check).
    pub fn onBeforeAllocMem(*_, size: usize): ScaleError? {
        _.used_mem = _.used_mem +| size;
        if (limit := _.mem_limit) {
            if (_.used_mem >= limit) {
                return ScaleError.fromStr(DECODE_OOM_MSG);
            }
        }
        return null;
    }
}

/// Wrapper around `SliceInput` explicitly exposing `CountedInput` API.
pub struct CountedInput {
    pub inner: *SliceInput,
    pub counter: u64,

    pub static fn new(input: *SliceInput): CountedInput {
        return CountedInput {
            inner: input,
            counter: 0,
        };
    }

    pub fn count(): u64 {
        return _.counter;
    }

    pub fn remainingLen(): usize {
        return _.inner.remainingLen();
    }

    pub fn readByte(*_): DecodeU8Result {
        const res = _.inner.readByte();
        if (res.isOk()) {
            _.counter = _.counter +| 1;
        }
        return res;
    }

    pub fn read(*_, into: []u8): ScaleError? {
        if (err := _.inner.read(into)) return err;
        _.counter = _.counter +| @as(u64, @intCast(into.len));
        return null;
    }

    pub fn descendRef(*_): ScaleError? {
        return _.inner.descendRef();
    }

    pub fn ascendRef(*_) {
        _.inner.ascendRef();
    }

    pub fn onBeforeAllocMem(*_, size: usize): ScaleError? {
        return _.inner.onBeforeAllocMem(size);
    }
}

/// Wrapper around `SliceInput` explicitly exposing `MemTrackingInput` API.
pub struct MemTrackingInput {
    pub inner: *SliceInput,
    pub used_mem: usize,
    pub mem_limit: usize,

    pub static fn new(input: *SliceInput, limit: usize): MemTrackingInput {
        return MemTrackingInput {
            inner: input,
            used_mem: 0,
            mem_limit: limit,
        };
    }

    pub fn usedMem(): usize {
        return _.used_mem;
    }

    pub fn remainingLen(): usize {
        return _.inner.remainingLen();
    }

    pub fn readByte(*_): DecodeU8Result {
        return _.inner.readByte();
    }

    pub fn read(*_, into: []u8): ScaleError? {
        return _.inner.read(into);
    }

    pub fn descendRef(*_): ScaleError? {
        return _.inner.descendRef();
    }

    pub fn ascendRef(*_) {
        _.inner.ascendRef();
    }

    pub fn onBeforeAllocMem(*_, size: usize): ScaleError? {
        if (err := _.inner.onBeforeAllocMem(size)) return err;
        _.used_mem = _.used_mem +| size;
        if (_.used_mem >= _.mem_limit) {
            return ScaleError.fromStr(DECODE_OOM_MSG);
        }
        return null;
    }
}

/// Growable heap-backed `Output` buffer (mirrors `Output` impl for `Vec<u8>`).
pub struct VecOutput {
    pub allocator: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator): VecOutput {
        return VecOutput {
            allocator: allocator,
            buf: .empty,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): !VecOutput {
        let list = OwnedBytes.init(allocator);
        try list.reserve(cap);
        return VecOutput {
            allocator: allocator,
            buf: list,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Write a slice of bytes (`Output::write`).
    pub fn write(*_, bytes: []const u8): !void {
        try _.buf.appendSlice(_.allocator, bytes);
    }

    /// Append a single byte (`Output::push_byte`).
    pub fn pushByte(*_, byte: u8): !void {
        try _.buf.append(_.allocator, byte);
    }

    /// Current encoded byte slice.
    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    /// Current encoded byte count.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Clear written bytes while retaining capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Transfer ownership of the encoded bytes as a newly owned slice.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.allocator);
    }
}

/// Fixed-capacity stack `Output` buffer (mirrors `ArrayVecWrapper` in `compact.rs`).
pub struct FixedOutput {
    pub buf: [64]u8,
    pub len: usize,

    pub static fn init(): FixedOutput {
        return FixedOutput {
            buf: std.mem.zeroes([64]u8),
            len: 0,
        };
    }

    pub fn pushByte(*_, byte: u8): bool {
        if (_.len >= 64) return false;
        _.buf[_.len] = byte;
        _.len += 1;
        return true;
    }

    pub fn write(*_, bytes: []const u8): bool {
        if (_.len + bytes.len > 64) return false;
        @memcpy(_.buf[_.len .. _.len + bytes.len], bytes);
        _.len += bytes.len;
        return true;
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}
