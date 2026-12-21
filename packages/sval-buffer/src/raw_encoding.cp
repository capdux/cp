// Compact binary skip-list encoding for buffered `sval` values (`value/raw/*`).

const std = @import("std");
import { readU32LE, writeU32LE, readU64LE, writeU64LE } from "cap:bin";
import {
    Tag,
    Label,
    Index,
    SvalResult,
    SvalError,
    svalOk,
    svalErr,
    DynStream,
} from "sval";
import { BufferError } from "./error.cp";

/// Bit 7: payload owns inline/heap data (cloned/dropped on copy/free).
pub const TAG_OWNED_BIT: u8 = 0x80;
/// Bit 6: payload references borrowed external slice (`Text` / `Binary`).
pub const TAG_BORROWED_BIT: u8 = 0x40;
/// Bits 4..0: discriminant of `PartKind`.
pub const TAG_KIND_MASK: u8 = 0x1F;

/// Discriminant for every part stored in a raw encoded `ValueBuf`.
pub enum PartKind {
    Null,
    Bool,
    U8,
    U16,
    U32,
    U64,
    U128,
    I8,
    I16,
    I32,
    I64,
    I128,
    F32,
    F64,
    Text,
    Binary,
    Map,
    Seq,
    MapKey,
    MapValue,
    SeqValue,
    TagPart,
    TagHint,
    Enum,
    Tagged,
    Record,
    Tuple,
    RecordTuple,
    RecordValue,
    TupleValue,
    RecordTupleValue,

    pub fn toU8(): u8 {
        return switch (_) {
            PartKind.Null => 0,
            PartKind.Bool => 1,
            PartKind.U8 => 2,
            PartKind.U16 => 3,
            PartKind.U32 => 4,
            PartKind.U64 => 5,
            PartKind.U128 => 6,
            PartKind.I8 => 7,
            PartKind.I16 => 8,
            PartKind.I32 => 9,
            PartKind.I64 => 10,
            PartKind.I128 => 11,
            PartKind.F32 => 12,
            PartKind.F64 => 13,
            PartKind.Text => 14,
            PartKind.Binary => 15,
            PartKind.Map => 16,
            PartKind.Seq => 17,
            PartKind.MapKey => 18,
            PartKind.MapValue => 19,
            PartKind.SeqValue => 20,
            PartKind.TagPart => 21,
            PartKind.TagHint => 22,
            PartKind.Enum => 23,
            PartKind.Tagged => 24,
            PartKind.Record => 25,
            PartKind.Tuple => 26,
            PartKind.RecordTuple => 27,
            PartKind.RecordValue => 28,
            PartKind.TupleValue => 29,
            PartKind.RecordTupleValue => 30,
        };
    }

    pub static fn fromU8(raw: u8): PartKind? {
        return switch (raw & TAG_KIND_MASK) {
            0 => PartKind.Null,
            1 => PartKind.Bool,
            2 => PartKind.U8,
            3 => PartKind.U16,
            4 => PartKind.U32,
            5 => PartKind.U64,
            6 => PartKind.U128,
            7 => PartKind.I8,
            8 => PartKind.I16,
            9 => PartKind.I32,
            10 => PartKind.I64,
            11 => PartKind.I128,
            12 => PartKind.F32,
            13 => PartKind.F64,
            14 => PartKind.Text,
            15 => PartKind.Binary,
            16 => PartKind.Map,
            17 => PartKind.Seq,
            18 => PartKind.MapKey,
            19 => PartKind.MapValue,
            20 => PartKind.SeqValue,
            21 => PartKind.TagPart,
            22 => PartKind.TagHint,
            23 => PartKind.Enum,
            24 => PartKind.Tagged,
            25 => PartKind.Record,
            26 => PartKind.Tuple,
            27 => PartKind.RecordTuple,
            28 => PartKind.RecordValue,
            29 => PartKind.TupleValue,
            30 => PartKind.RecordTupleValue,
            else => null,
        };
    }
}

/// Encoded single-byte tag header (`OWNED | BORROWED | KIND`).
pub struct TagByte {
    pub raw: u8,

    pub static fn init(k: PartKind, owned: bool, borrowed: bool): TagByte {
        let b = k.toU8();
        if (owned) b |= TAG_OWNED_BIT;
        if (borrowed) b |= TAG_BORROWED_BIT;
        return TagByte { raw: b };
    }

    pub static fn fromRaw(b: u8): TagByte {
        return TagByte { raw: b };
    }

    pub fn isOwned(): bool {
        return (_.raw & TAG_OWNED_BIT) != 0;
    }

    pub fn isBorrowed(): bool {
        return (_.raw & TAG_BORROWED_BIT) != 0;
    }

    pub fn kind(): PartKind? {
        return PartKind.fromU8(_.raw);
    }
}

/// Side-table entry storing optional `Tag`, `Label`, `Index` metadata for container/tag parts.
pub struct MetaEntry {
    pub tag: Tag?,
    pub label: Label?,
    pub index: Index?,
    pub owned_label_bytes: ([]u8)?,

    pub static fn init(tag: Tag?, label: Label?, index: Index?): MetaEntry {
        return MetaEntry {
            tag: tag,
            label: label,
            index: index,
            owned_label_bytes: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_label_bytes) {
            unsafe { alloc.free(buf); }
            _.owned_label_bytes = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !MetaEntry {
        let out = MetaEntry {
            tag: _.tag,
            label: _.label,
            index: _.index,
            owned_label_bytes: null,
        };
        if (lbl := _.label) {
            if (lbl.asStaticStr() == null) {
                const dup = try unsafe { alloc.dupe(u8, lbl.asStr()) };
                out.owned_label_bytes = dup;
                out.label = Label.init(dup);
            }
        }
        return out;
    }
}

/// Raw encoded parts buffer combining a flat byte stream (skip-list) with metadata
/// and borrowed-slice side tables.
pub struct RawParts {
    /// Flat binary encoding: `[tag_byte][payload...]`.
    pub bytes: std.ArrayList(u8),
    /// Metadata side table indexed by `u32` meta_id in container/tag headers.
    pub metas: std.ArrayList(MetaEntry),
    /// Borrowed slice side table indexed by `u32` borrow_id when `TAG_BORROWED_BIT` is set.
    pub borrowed_slices: std.ArrayList([]const u8),

    pub static fn init(): RawParts {
        return RawParts {
            bytes: std.ArrayList(u8).empty,
            metas: std.ArrayList(MetaEntry).empty,
            borrowed_slices: std.ArrayList([]const u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bytes.deinit(alloc);
        for (i of 0.._.metas.items.len) {
            _.metas.items[i].deinit(alloc);
        }
        _.metas.deinit(alloc);
        _.borrowed_slices.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        _.bytes.clearRetainingCapacity();
        for (i of 0.._.metas.items.len) {
            _.metas.items[i].deinit(alloc);
        }
        _.metas.clearRetainingCapacity();
        _.borrowed_slices.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.bytes.items.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.items.len == 0;
    }

    pub fn clone(alloc: std.mem.Allocator): !RawParts {
        let out = RawParts.init();
        errdefer out.deinit(alloc);
        try out.bytes.appendSlice(alloc, _.bytes.items);
        for (m of _.metas.items) {
            try out.metas.append(alloc, try m.clone(alloc));
        }
        try out.borrowed_slices.appendSlice(alloc, _.borrowed_slices.items);
        return out;
    }

    pub fn addMeta(*_, alloc: std.mem.Allocator, tag: Tag?, label: Label?, index: Index?): !u32 {
        const id = @as(u32, @intCast(_.metas.items.len));
        let entry = MetaEntry.init(tag, label, index);
        if (lbl := label) {
            if (lbl.asStaticStr() == null) {
                const dup = try unsafe { alloc.dupe(u8, lbl.asStr()) };
                entry.owned_label_bytes = dup;
                entry.label = Label.init(dup);
            }
        }
        try _.metas.append(alloc, entry);
        return id;
    }

    pub fn addBorrowed(*_, alloc: std.mem.Allocator, slice: []const u8): !u32 {
        const id = @as(u32, @intCast(_.borrowed_slices.items.len));
        try _.borrowed_slices.append(alloc, slice);
        return id;
    }

    pub fn pushU8(*_, alloc: std.mem.Allocator, v: u8): !void {
        try _.bytes.append(alloc, v);
    }

    pub fn pushU16(*_, alloc: std.mem.Allocator, v: u16): !void {
        let buf: [2]u8 = undefined;
        std.mem.writeInt(u16, &buf, v, .little);
        try _.bytes.appendSlice(alloc, &buf);
    }

    pub fn pushU32(*_, alloc: std.mem.Allocator, v: u32): !void {
        let buf: [4]u8 = undefined;
        * = writeU32LE(&buf, 0, v);
        try _.bytes.appendSlice(alloc, &buf);
    }

    pub fn pushU64(*_, alloc: std.mem.Allocator, v: u64): !void {
        let buf: [8]u8 = undefined;
        * = writeU64LE(&buf, 0, v);
        try _.bytes.appendSlice(alloc, &buf);
    }

    pub fn pushU128(*_, alloc: std.mem.Allocator, v: u128): !void {
        let buf: [16]u8 = undefined;
        std.mem.writeInt(u128, &buf, v, .little);
        try _.bytes.appendSlice(alloc, &buf);
    }

    pub fn patchU32(*_, offset: usize, v: u32) {
        * = writeU32LE(_.bytes.items, offset, v);
    }

    pub fn writeNull(*_, alloc: std.mem.Allocator): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.Null, false, false).raw);
    }

    pub fn writeBool(*_, alloc: std.mem.Allocator, v: bool): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.Bool, false, false).raw);
        try _.pushU8(alloc, if (v) 1 else 0);
    }

    pub fn writeU8Part(*_, alloc: std.mem.Allocator, v: u8): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.U8, false, false).raw);
        try _.pushU8(alloc, v);
    }

    pub fn writeU16Part(*_, alloc: std.mem.Allocator, v: u16): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.U16, false, false).raw);
        try _.pushU16(alloc, v);
    }

    pub fn writeU32Part(*_, alloc: std.mem.Allocator, v: u32): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.U32, false, false).raw);
        try _.pushU32(alloc, v);
    }

    pub fn writeU64Part(*_, alloc: std.mem.Allocator, v: u64): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.U64, false, false).raw);
        try _.pushU64(alloc, v);
    }

    pub fn writeU128Part(*_, alloc: std.mem.Allocator, v: u128): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.U128, false, false).raw);
        try _.pushU128(alloc, v);
    }

    pub fn writeI8Part(*_, alloc: std.mem.Allocator, v: i8): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.I8, false, false).raw);
        try _.pushU8(alloc, @bitCast(v));
    }

    pub fn writeI16Part(*_, alloc: std.mem.Allocator, v: i16): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.I16, false, false).raw);
        try _.pushU16(alloc, @bitCast(v));
    }

    pub fn writeI32Part(*_, alloc: std.mem.Allocator, v: i32): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.I32, false, false).raw);
        try _.pushU32(alloc, @bitCast(v));
    }

    pub fn writeI64Part(*_, alloc: std.mem.Allocator, v: i64): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.I64, false, false).raw);
        try _.pushU64(alloc, @bitCast(v));
    }

    pub fn writeI128Part(*_, alloc: std.mem.Allocator, v: i128): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.I128, false, false).raw);
        try _.pushU128(alloc, @bitCast(v));
    }

    pub fn writeF32Part(*_, alloc: std.mem.Allocator, v: f32): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.F32, false, false).raw);
        try _.pushU32(alloc, @bitCast(v));
    }

    pub fn writeF64Part(*_, alloc: std.mem.Allocator, v: f64): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.F64, false, false).raw);
        try _.pushU64(alloc, @bitCast(v));
    }

    pub fn writeBorrowedText(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        const bid = try _.addBorrowed(alloc, s);
        try _.pushU8(alloc, TagByte.init(PartKind.Text, false, true).raw);
        try _.pushU32(alloc, bid);
    }

    pub fn writeInlineText(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.Text, true, false).raw);
        try _.pushU32(alloc, @as(u32, @intCast(s.len)));
        try _.bytes.appendSlice(alloc, s);
    }

    pub fn writeBorrowedBinary(*_, alloc: std.mem.Allocator, b: []const u8): !void {
        const bid = try _.addBorrowed(alloc, b);
        try _.pushU8(alloc, TagByte.init(PartKind.Binary, false, true).raw);
        try _.pushU32(alloc, bid);
    }

    pub fn writeInlineBinary(*_, alloc: std.mem.Allocator, b: []const u8): !void {
        try _.pushU8(alloc, TagByte.init(PartKind.Binary, true, false).raw);
        try _.pushU32(alloc, @as(u32, @intCast(b.len)));
        try _.bytes.appendSlice(alloc, b);
    }

    pub fn writeTagPart(*_, alloc: std.mem.Allocator, tag: Tag?, label: Label?, index: Index?): !void {
        const mid = try _.addMeta(alloc, tag, label, index);
        try _.pushU8(alloc, TagByte.init(PartKind.TagPart, false, false).raw);
        try _.pushU32(alloc, mid);
    }

    pub fn writeTagHintPart(*_, alloc: std.mem.Allocator, tag: Tag): !void {
        const mid = try _.addMeta(alloc, tag, null, null);
        try _.pushU8(alloc, TagByte.init(PartKind.TagHint, false, false).raw);
        try _.pushU32(alloc, mid);
    }

    /// Writes a container header `[tag_byte][body_len: u32][optional num_entries: u32][optional meta_id: u32]`
    /// and returns the byte offset of `body_len` for patching on `end`.
    pub fn beginContainer(
        *_,
        alloc: std.mem.Allocator,
        k: PartKind,
        has_num_entries: bool,
        num_entries_hint: usize?,
        has_meta: bool,
        tag: Tag?,
        label: Label?,
        index: Index?,
    ): !usize {
        try _.pushU8(alloc, TagByte.init(k, false, false).raw);
        const len_offset = _.bytes.items.len;
        try _.pushU32(alloc, 0);
        if (has_num_entries) {
            const raw_n: u32 = if (ne := num_entries_hint) @as(u32, @intCast(ne)) else std.math.maxInt(u32);
            try _.pushU32(alloc, raw_n);
        }
        if (has_meta) {
            const mid = try _.addMeta(alloc, tag, label, index);
            try _.pushU32(alloc, mid);
        }
        return len_offset;
    }
}

/// Converts a `RawParts` buffer so that all borrowed text/binary references are materialized
/// inline as owned bytes, returning a self-contained `RawParts` with `borrowed_slices.len == 0`.
pub fn makeRawPartsOwned(alloc: std.mem.Allocator, src: *const RawParts): !RawParts {
    let out = RawParts.init();
    errdefer out.deinit(alloc);
    for (m of src.metas.items) {
        try out.metas.append(alloc, try m.clone(alloc));
    }
    try rewriteSliceOwned(alloc, src, src.bytes.items, &out);
    return out;
}

fn rewriteSliceOwned(
    alloc: std.mem.Allocator,
    src: *const RawParts,
    slice: []const u8,
    out: *RawParts,
): !void {
    let pos: usize = 0;
    while (pos < slice.len) {
        const tb = TagByte.fromRaw(slice[pos]);
        pos += 1;
        const kind = tb.kind() orelse return error.InvalidEncodedBuffer;
        switch (kind) {
            PartKind.Null => try out.writeNull(alloc),
            PartKind.Bool, PartKind.U8, PartKind.I8 => {
                try out.pushU8(alloc, tb.raw);
                try out.pushU8(alloc, slice[pos]);
                pos += 1;
            },
            PartKind.U16, PartKind.I16 => {
                try out.pushU8(alloc, tb.raw);
                try out.bytes.appendSlice(alloc, slice[pos .. pos + 2]);
                pos += 2;
            },
            PartKind.U32, PartKind.I32, PartKind.F32, PartKind.TagPart, PartKind.TagHint => {
                try out.pushU8(alloc, tb.raw);
                try out.bytes.appendSlice(alloc, slice[pos .. pos + 4]);
                pos += 4;
            },
            PartKind.U64, PartKind.I64, PartKind.F64 => {
                try out.pushU8(alloc, tb.raw);
                try out.bytes.appendSlice(alloc, slice[pos .. pos + 8]);
                pos += 8;
            },
            PartKind.U128, PartKind.I128 => {
                try out.pushU8(alloc, tb.raw);
                try out.bytes.appendSlice(alloc, slice[pos .. pos + 16]);
                pos += 16;
            },
            PartKind.Text => {
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    try out.writeInlineText(alloc, src.borrowed_slices.items[bid]);
                } else {
                    const slen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    try out.writeInlineText(alloc, slice[pos .. pos + slen]);
                    pos += slen;
                }
            },
            PartKind.Binary => {
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    try out.writeInlineBinary(alloc, src.borrowed_slices.items[bid]);
                } else {
                    const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    try out.writeInlineBinary(alloc, slice[pos .. pos + blen]);
                    pos += blen;
                }
            },
            PartKind.Map, PartKind.Seq => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const num_entries = readU32LE(slice, pos + 4).?;
                pos += 8;
                try out.pushU8(alloc, tb.raw);
                const len_off = out.bytes.items.len;
                try out.pushU32(alloc, 0);
                try out.pushU32(alloc, num_entries);
                const body_start = out.bytes.items.len;
                try rewriteSliceOwned(alloc, src, slice[pos .. pos + body_len], out);
                out.patchU32(len_off, @as(u32, @intCast(out.bytes.items.len - body_start)));
                pos += body_len;
            },
            PartKind.MapKey, PartKind.MapValue, PartKind.SeqValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                try out.pushU8(alloc, tb.raw);
                const len_off = out.bytes.items.len;
                try out.pushU32(alloc, 0);
                const body_start = out.bytes.items.len;
                try rewriteSliceOwned(alloc, src, slice[pos .. pos + body_len], out);
                out.patchU32(len_off, @as(u32, @intCast(out.bytes.items.len - body_start)));
                pos += body_len;
            },
            PartKind.Enum, PartKind.Tagged, PartKind.RecordValue, PartKind.TupleValue, PartKind.RecordTupleValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                try out.pushU8(alloc, tb.raw);
                const len_off = out.bytes.items.len;
                try out.pushU32(alloc, 0);
                try out.pushU32(alloc, mid);
                const body_start = out.bytes.items.len;
                try rewriteSliceOwned(alloc, src, slice[pos .. pos + body_len], out);
                out.patchU32(len_off, @as(u32, @intCast(out.bytes.items.len - body_start)));
                pos += body_len;
            },
            PartKind.Record, PartKind.Tuple, PartKind.RecordTuple => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const num_entries = readU32LE(slice, pos + 4).?;
                const mid = readU32LE(slice, pos + 8).?;
                pos += 12;
                try out.pushU8(alloc, tb.raw);
                const len_off = out.bytes.items.len;
                try out.pushU32(alloc, 0);
                try out.pushU32(alloc, num_entries);
                try out.pushU32(alloc, mid);
                const body_start = out.bytes.items.len;
                try rewriteSliceOwned(alloc, src, slice[pos .. pos + body_len], out);
                out.patchU32(len_off, @as(u32, @intCast(out.bytes.items.len - body_start)));
                pos += body_len;
            },
        }
    }
}

/// Streams a raw encoded slice from `parts` into a `sval.DynStream`.
pub fn streamRawParts(parts: *const RawParts, slice: []const u8, dst: *DynStream): SvalResult {
    let pos: usize = 0;
    while (pos < slice.len) {
        const tb = TagByte.fromRaw(slice[pos]);
        pos += 1;
        const kind = tb.kind() orelse return svalErr();
        switch (kind) {
            PartKind.Null => {
                const r = dst.emitNull();
                if (!r.isOk()) return r;
            },
            PartKind.Bool => {
                const r = dst.emitBool(slice[pos] != 0);
                pos += 1;
                if (!r.isOk()) return r;
            },
            PartKind.U8 => {
                const r = dst.emitU8(slice[pos]);
                pos += 1;
                if (!r.isOk()) return r;
            },
            PartKind.U16 => {
                const v = std.mem.readInt(u16, slice[pos .. pos + 2][0..2], .little);
                pos += 2;
                const r = dst.emitU16(v);
                if (!r.isOk()) return r;
            },
            PartKind.U32 => {
                const v = readU32LE(slice, pos).?;
                pos += 4;
                const r = dst.emitU32(v);
                if (!r.isOk()) return r;
            },
            PartKind.U64 => {
                const v = readU64LE(slice, pos).?;
                pos += 8;
                const r = dst.emitU64(v);
                if (!r.isOk()) return r;
            },
            PartKind.U128 => {
                const v = std.mem.readInt(u128, slice[pos .. pos + 16][0..16], .little);
                pos += 16;
                const r = dst.emitU128(v);
                if (!r.isOk()) return r;
            },
            PartKind.I8 => {
                const v: i8 = @bitCast(slice[pos]);
                pos += 1;
                const r = dst.emitI8(v);
                if (!r.isOk()) return r;
            },
            PartKind.I16 => {
                const v = std.mem.readInt(i16, slice[pos .. pos + 2][0..2], .little);
                pos += 2;
                const r = dst.emitI16(v);
                if (!r.isOk()) return r;
            },
            PartKind.I32 => {
                const v: i32 = @bitCast(readU32LE(slice, pos).?);
                pos += 4;
                const r = dst.emitI32(v);
                if (!r.isOk()) return r;
            },
            PartKind.I64 => {
                const v: i64 = @bitCast(readU64LE(slice, pos).?);
                pos += 8;
                const r = dst.emitI64(v);
                if (!r.isOk()) return r;
            },
            PartKind.I128 => {
                const v = std.mem.readInt(i128, slice[pos .. pos + 16][0..16], .little);
                pos += 16;
                const r = dst.emitI128(v);
                if (!r.isOk()) return r;
            },
            PartKind.F32 => {
                const v: f32 = @bitCast(readU32LE(slice, pos).?);
                pos += 4;
                const r = dst.emitF32(v);
                if (!r.isOk()) return r;
            },
            PartKind.F64 => {
                const v: f64 = @bitCast(readU64LE(slice, pos).?);
                pos += 8;
                const r = dst.emitF64(v);
                if (!r.isOk()) return r;
            },
            PartKind.Text => {
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    const txt = parts.borrowed_slices.items[bid];
                    const r1 = dst.textBegin(txt.len);
                    if (!r1.isOk()) return r1;
                    const r2 = dst.textFragment(txt);
                    if (!r2.isOk()) return r2;
                    const r3 = dst.textEnd();
                    if (!r3.isOk()) return r3;
                } else {
                    const slen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    const txt = slice[pos .. pos + slen];
                    pos += slen;
                    const r1 = dst.textBegin(txt.len);
                    if (!r1.isOk()) return r1;
                    const r2 = dst.textFragmentComputed(txt);
                    if (!r2.isOk()) return r2;
                    const r3 = dst.textEnd();
                    if (!r3.isOk()) return r3;
                }
            },
            PartKind.Binary => {
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    const bin = parts.borrowed_slices.items[bid];
                    const r1 = dst.binaryBegin(bin.len);
                    if (!r1.isOk()) return r1;
                    const r2 = dst.binaryFragment(bin);
                    if (!r2.isOk()) return r2;
                    const r3 = dst.binaryEnd();
                    if (!r3.isOk()) return r3;
                } else {
                    const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    const bin = slice[pos .. pos + blen];
                    pos += blen;
                    const r1 = dst.binaryBegin(bin.len);
                    if (!r1.isOk()) return r1;
                    const r2 = dst.binaryFragmentComputed(bin);
                    if (!r2.isOk()) return r2;
                    const r3 = dst.binaryEnd();
                    if (!r3.isOk()) return r3;
                }
            },
            PartKind.TagPart => {
                const mid = readU32LE(slice, pos).?;
                pos += 4;
                const meta = parts.metas.items[mid];
                const r = dst.emitTag(meta.tag, meta.label, meta.index);
                if (!r.isOk()) return r;
            },
            PartKind.TagHint => {
                const mid = readU32LE(slice, pos).?;
                pos += 4;
                const meta = parts.metas.items[mid];
                const r = dst.tagHint(meta.tag.?);
                if (!r.isOk()) return r;
            },
            PartKind.Map => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const raw_ne = readU32LE(slice, pos + 4).?;
                pos += 8;
                const ne: usize? = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                const r1 = dst.mapBegin(ne);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.mapEnd();
                if (!r3.isOk()) return r3;
            },
            PartKind.MapKey => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                const r1 = dst.mapKeyBegin();
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.mapKeyEnd();
                if (!r3.isOk()) return r3;
            },
            PartKind.MapValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                const r1 = dst.mapValueBegin();
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.mapValueEnd();
                if (!r3.isOk()) return r3;
            },
            PartKind.Seq => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const raw_ne = readU32LE(slice, pos + 4).?;
                pos += 8;
                const ne: usize? = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                const r1 = dst.seqBegin(ne);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.seqEnd();
                if (!r3.isOk()) return r3;
            },
            PartKind.SeqValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                const r1 = dst.seqValueBegin();
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.seqValueEnd();
                if (!r3.isOk()) return r3;
            },
            PartKind.Enum => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                const meta = parts.metas.items[mid];
                const r1 = dst.enumBegin(meta.tag, meta.label, meta.index);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.enumEnd(meta.tag, meta.label, meta.index);
                if (!r3.isOk()) return r3;
            },
            PartKind.Tagged => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                const meta = parts.metas.items[mid];
                const r1 = dst.taggedBegin(meta.tag, meta.label, meta.index);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.taggedEnd(meta.tag, meta.label, meta.index);
                if (!r3.isOk()) return r3;
            },
            PartKind.Record => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const raw_ne = readU32LE(slice, pos + 4).?;
                const mid = readU32LE(slice, pos + 8).?;
                pos += 12;
                const ne: usize? = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                const meta = parts.metas.items[mid];
                const r1 = dst.recordBegin(meta.tag, meta.label, meta.index, ne);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.recordEnd(meta.tag, meta.label, meta.index);
                if (!r3.isOk()) return r3;
            },
            PartKind.RecordValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                const meta = parts.metas.items[mid];
                const r1 = dst.recordValueBegin(meta.tag, meta.label.?);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.recordValueEnd(meta.tag, meta.label.?);
                if (!r3.isOk()) return r3;
            },
            PartKind.Tuple => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const raw_ne = readU32LE(slice, pos + 4).?;
                const mid = readU32LE(slice, pos + 8).?;
                pos += 12;
                const ne: usize? = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                const meta = parts.metas.items[mid];
                const r1 = dst.tupleBegin(meta.tag, meta.label, meta.index, ne);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.tupleEnd(meta.tag, meta.label, meta.index);
                if (!r3.isOk()) return r3;
            },
            PartKind.TupleValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                const meta = parts.metas.items[mid];
                const r1 = dst.tupleValueBegin(meta.tag, meta.index.?);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.tupleValueEnd(meta.tag, meta.index.?);
                if (!r3.isOk()) return r3;
            },
            PartKind.RecordTuple => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const raw_ne = readU32LE(slice, pos + 4).?;
                const mid = readU32LE(slice, pos + 8).?;
                pos += 12;
                const ne: usize? = if (raw_ne == std.math.maxInt(u32)) null else @as(usize, @intCast(raw_ne));
                const meta = parts.metas.items[mid];
                const r1 = dst.recordTupleBegin(meta.tag, meta.label, meta.index, ne);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.recordTupleEnd(meta.tag, meta.label, meta.index);
                if (!r3.isOk()) return r3;
            },
            PartKind.RecordTupleValue => {
                const body_len = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                const meta = parts.metas.items[mid];
                const r1 = dst.recordTupleValueBegin(meta.tag, meta.label.?, meta.index.?);
                if (!r1.isOk()) return r1;
                const r2 = streamRawParts(parts, slice[pos .. pos + body_len], dst);
                if (!r2.isOk()) return r2;
                pos += body_len;
                const r3 = dst.recordTupleValueEnd(meta.tag, meta.label.?, meta.index.?);
                if (!r3.isOk()) return r3;
            },
        }
    }
    return svalOk();
}
