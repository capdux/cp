// Skip-list inspector, convenience collectors, and fixed-capacity no-alloc `ArrayVec`.

const std = @import("std");
import { readU32LE, readU64LE } from "cap:bin";
import {
    SvalResult,
    svalOk,
    TokenBuf,
    StreamCaps,
    DynStream,
    tokenBufStream,
    SvalValue,
    stream,
} from "sval";
import { BufferError } from "./error.cp";
import { TextBuf, BinaryBuf, TextCollector, BinaryCollector } from "./fragments.cp";
import { PartKind, TagByte, RawParts } from "./raw_encoding.cp";
import { ValueBuf, BufferedValue } from "./value_buf.cp";

/// Collects a `sval.SvalValue` into a `ValueBuf`.
pub fn collectValue(alloc: std.mem.Allocator, val: SvalValue): !ValueBuf {
    let buf = ValueBuf.init(alloc);
    errdefer buf.deinit();
    let ds = buf.asDynStream();
    const r = stream(&ds, val);
    if (!r.isOk()) {
        return error.SvalBufferCollectFailed;
    }
    return buf;
}

/// Collects a `sval.TokenBuf` into a `ValueBuf`.
pub fn collectTokenBuf(alloc: std.mem.Allocator, src: *const TokenBuf): !ValueBuf {
    let buf = ValueBuf.init(alloc);
    errdefer buf.deinit();
    for (tok of src.items.items) {
        const r = buf.emitToken(tok);
        if (!r.isOk()) {
            return error.SvalBufferCollectFailed;
        }
    }
    return buf;
}

/// Replays a `BufferedValue` into a newly allocated `sval.TokenBuf`.
pub fn replayToTokenBuf(alloc: std.mem.Allocator, val: *BufferedValue): !TokenBuf {
    let tb = TokenBuf.init(alloc);
    errdefer tb.deinit();
    let ds = tokenBufStream(&tb, StreamCaps.full());
    const r = val.streamTo(&ds);
    if (!r.isOk()) {
        return error.SvalBufferReplayFailed;
    }
    return tb;
}

/// Collects a `sval.SvalValue` directly into a contiguous `TextBuf`.
pub fn collectText(alloc: std.mem.Allocator, val: SvalValue): !TextBuf {
    let tc = TextCollector.init(alloc);
    errdefer tc.deinit();
    let ds = tc.asDynStream();
    const r = stream(&ds, val);
    if (!r.isOk()) {
        return error.SvalTextCollectFailed;
    }
    const out = tc.buf;
    tc.buf = TextBuf.init();
    return out;
}

/// Collects a `sval.SvalValue` directly into a contiguous `BinaryBuf`.
pub fn collectBinary(alloc: std.mem.Allocator, val: SvalValue): !BinaryBuf {
    let bc = BinaryCollector.init(alloc);
    errdefer bc.deinit();
    let ds = bc.asDynStream();
    const r = stream(&ds, val);
    if (!r.isOk()) {
        return error.SvalBinaryCollectFailed;
    }
    const out = bc.buf;
    bc.buf = BinaryBuf.init();
    return out;
}

/// A single decoded view of a top-level part in `RawParts` (skip-list cursor item).
pub struct PartSpan {
    pub kind: PartKind,
    pub is_owned: bool,
    pub is_borrowed: bool,
    pub start_offset: usize,
    pub end_offset: usize,
    pub body_start: usize,
    pub body_end: usize,
    pub num_entries: usize?,
}

/// O(1) skip-list cursor over a `RawParts` slice.
pub struct PartsCursor {
    pub parts: *const RawParts,
    pub slice: []const u8,
    pub pos: usize,

    pub static fn init(parts: *const RawParts): PartsCursor {
        return PartsCursor {
            parts: parts,
            slice: parts.bytes.items,
            pos: 0,
        };
    }

    pub static fn initSlice(parts: *const RawParts, slice: []const u8): PartsCursor {
        return PartsCursor {
            parts: parts,
            slice: slice,
            pos: 0,
        };
    }

    pub fn hasNext(): bool {
        return _.pos < _.slice.len;
    }

    /// Advances over the next part in O(1) (skipping container bodies via their length header).
    pub fn nextSpan(*_): PartSpan? {
        if (_.pos >= _.slice.len) return null;
        const start = _.pos;
        const tb = TagByte.fromRaw(_.slice[_.pos]);
        _.pos += 1;
        const kind = tb.kind() orelse return null;

        let body_start = _.pos;
        let body_end = _.pos;
        let num_entries: usize? = null;

        switch (kind) {
            PartKind.Null => {},
            PartKind.Bool, PartKind.U8, PartKind.I8 => {
                body_end = _.pos + 1;
                _.pos += 1;
            },
            PartKind.U16, PartKind.I16 => {
                body_end = _.pos + 2;
                _.pos += 2;
            },
            PartKind.U32, PartKind.I32, PartKind.F32, PartKind.TagPart, PartKind.TagHint => {
                body_end = _.pos + 4;
                _.pos += 4;
            },
            PartKind.U64, PartKind.I64, PartKind.F64 => {
                body_end = _.pos + 8;
                _.pos += 8;
            },
            PartKind.U128, PartKind.I128 => {
                body_end = _.pos + 16;
                _.pos += 16;
            },
            PartKind.Text, PartKind.Binary => {
                if (tb.isBorrowed()) {
                    body_end = _.pos + 4;
                    _.pos += 4;
                } else {
                    const slen = @as(usize, @intCast(readU32LE(_.slice, _.pos).?));
                    _.pos += 4;
                    body_start = _.pos;
                    body_end = _.pos + slen;
                    _.pos += slen;
                }
            },
            PartKind.Map, PartKind.Seq => {
                const blen = @as(usize, @intCast(readU32LE(_.slice, _.pos).?));
                const raw_ne = readU32LE(_.slice, _.pos + 4).?;
                _.pos += 8;
                num_entries = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                body_start = _.pos;
                body_end = _.pos + blen;
                _.pos += blen;
            },
            PartKind.MapKey, PartKind.MapValue, PartKind.SeqValue => {
                const blen = @as(usize, @intCast(readU32LE(_.slice, _.pos).?));
                _.pos += 4;
                body_start = _.pos;
                body_end = _.pos + blen;
                _.pos += blen;
            },
            PartKind.Enum, PartKind.Tagged, PartKind.RecordValue, PartKind.TupleValue, PartKind.RecordTupleValue => {
                const blen = @as(usize, @intCast(readU32LE(_.slice, _.pos).?));
                _.pos += 8;
                body_start = _.pos;
                body_end = _.pos + blen;
                _.pos += blen;
            },
            PartKind.Record, PartKind.Tuple, PartKind.RecordTuple => {
                const blen = @as(usize, @intCast(readU32LE(_.slice, _.pos).?));
                const raw_ne = readU32LE(_.slice, _.pos + 4).?;
                _.pos += 12;
                num_entries = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                body_start = _.pos;
                body_end = _.pos + blen;
                _.pos += blen;
            },
        }

        return PartSpan {
            kind: kind,
            is_owned: tb.isOwned(),
            is_borrowed: tb.isBorrowed(),
            start_offset: start,
            end_offset: _.pos,
            body_start: body_start,
            body_end: body_end,
            num_entries: num_entries,
        };
    }

    /// Counts top-level parts in the current slice using O(1) container jumps.
    pub fn countTopLevel(*_): usize {
        let count: usize = 0;
        while (_.nextSpan() != null) {
            count += 1;
        }
        return count;
    }
}

/// Scalar extraction helpers on a `BufferedValue` (zero-allocation inspection).
pub fn inspectIsNull(val: *const BufferedValue): bool {
    if (val.parts.isEmpty()) return false;
    const tb = TagByte.fromRaw(val.parts.bytes.items[0]);
    return tb.kind() == PartKind.Null;
}

pub fn inspectAsBool(val: *const BufferedValue): bool? {
    if (val.parts.len() < 2) return null;
    const tb = TagByte.fromRaw(val.parts.bytes.items[0]);
    if (tb.kind() != PartKind.Bool) return null;
    return val.parts.bytes.items[1] != 0;
}

pub fn inspectAsI64(val: *const BufferedValue): i64? {
    if (val.parts.isEmpty()) return null;
    const bytes = val.parts.bytes.items;
    const tb = TagByte.fromRaw(bytes[0]);
    const k = tb.kind() orelse return null;
    return switch (k) {
        PartKind.I8 => @as(i64, @as(i8, @bitCast(bytes[1]))),
        PartKind.I16 => @as(i64, std.mem.readInt(i16, bytes[1..3][0..2], .little)),
        PartKind.I32 => @as(i64, @as(i32, @bitCast(readU32LE(bytes, 1).?))),
        PartKind.I64 => @as(i64, @bitCast(readU64LE(bytes, 1).?)),
        PartKind.U8 => @as(i64, bytes[1]),
        PartKind.U16 => @as(i64, std.mem.readInt(u16, bytes[1..3][0..2], .little)),
        PartKind.U32 => @as(i64, readU32LE(bytes, 1).?),
        else => null,
    };
}

pub fn inspectAsF64(val: *const BufferedValue): f64? {
    if (val.parts.isEmpty()) return null;
    const bytes = val.parts.bytes.items;
    const tb = TagByte.fromRaw(bytes[0]);
    const k = tb.kind() orelse return null;
    return switch (k) {
        PartKind.F32 => @as(f64, @as(f32, @bitCast(readU32LE(bytes, 1).?))),
        PartKind.F64 => @as(f64, @bitCast(readU64LE(bytes, 1).?)),
        else => null,
    };
}

pub fn inspectAsStr(val: *const BufferedValue): ([]const u8)? {
    if (val.parts.len() < 5) return null;
    const bytes = val.parts.bytes.items;
    const tb = TagByte.fromRaw(bytes[0]);
    if (tb.kind() != PartKind.Text) return null;
    if (tb.isBorrowed()) {
        const bid = readU32LE(bytes, 1).?;
        return val.parts.borrowed_slices.items[bid];
    }
    const slen = @as(usize, @intCast(readU32LE(bytes, 1).?));
    return bytes[5 .. 5 + slen];
}

pub fn inspectAsBinary(val: *const BufferedValue): ([]const u8)? {
    if (val.parts.len() < 5) return null;
    const bytes = val.parts.bytes.items;
    const tb = TagByte.fromRaw(bytes[0]);
    if (tb.kind() != PartKind.Binary) return null;
    if (tb.isBorrowed()) {
        const bid = readU32LE(bytes, 1).?;
        return val.parts.borrowed_slices.items[bid];
    }
    const blen = @as(usize, @intCast(readU32LE(bytes, 1).?));
    return bytes[5 .. 5 + blen];
}

/// Fixed-capacity stack byte buffer mirroring `sval_buffer::value::raw::ArrayVec` for no-alloc paths.
pub struct FixedByteBuf {
    pub data: [256]u8,
    pub len: usize,

    pub static fn init(): FixedByteBuf {
        let out = FixedByteBuf {
            data: undefined,
            len: 0,
        };
        @memset(&out.data, 0);
        return out;
    }

    pub fn capacity(): usize {
        return 256;
    }

    pub fn remaining(): usize {
        return 256 - _.len;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data[0.._.len];
    }

    pub fn push(*_, b: u8): bool {
        if (_.len >= 256) return false;
        _.data[_.len] = b;
        _.len += 1;
        return true;
    }

    pub fn extendFromSlice(*_, src: []const u8): bool {
        if (src.len > _.remaining()) return false;
        @memcpy(_.data[_.len .. _.len + src.len], src);
        _.len += src.len;
        return true;
    }

    pub fn pop(*_): u8? {
        if (_.len == 0) return null;
        _.len -= 1;
        return _.data[_.len];
    }
}
