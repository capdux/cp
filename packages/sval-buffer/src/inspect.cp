// Structural validation, semantic equality, stats, and human-readable formatting for `RawParts` / `BufferedValue`.

const std = @import("std");
import { readU32LE, readU64LE } from "cap:bin";
import { optTagEql, optLabelEql, optIndexEql } from "sval";
import { PartKind, TagByte, RawParts } from "./raw_encoding.cp";
import { BufferedValue } from "./value_buf.cp";

/// Diagnostic counters computed over a `RawParts` buffer.
pub struct RawStats {
    pub total_parts: usize,
    pub primitive_parts: usize,
    pub container_parts: usize,
    pub borrowed_parts: usize,
    pub owned_parts: usize,
    pub max_depth: usize,
    pub byte_len: usize,

    pub static fn zero(): RawStats {
        return RawStats {
            total_parts: 0,
            primitive_parts: 0,
            container_parts: 0,
            borrowed_parts: 0,
            owned_parts: 0,
            max_depth: 0,
            byte_len: 0,
        };
    }
}

/// Validates a `RawParts` buffer for structural soundness and computes `RawStats`.
pub fn validateRawParts(parts: *const RawParts): !RawStats {
    let stats = RawStats.zero();
    stats.byte_len = parts.bytes.items.len;
    try validateSlice(parts, parts.bytes.items, 1, &stats);
    return stats;
}

fn validateSlice(parts: *const RawParts, slice: []const u8, depth: usize, stats: *RawStats): !void {
    if (slice.len > 0 && depth > stats.max_depth) {
        stats.max_depth = depth;
    }
    let pos: usize = 0;
    while (pos < slice.len) {
        const tb = TagByte.fromRaw(slice[pos]);
        pos += 1;
        const kind = tb.kind() orelse return error.InvalidPartTag;
        stats.total_parts += 1;
        if (tb.isBorrowed()) stats.borrowed_parts += 1;
        if (tb.isOwned()) stats.owned_parts += 1;

        switch (kind) {
            PartKind.Null => stats.primitive_parts += 1,
            PartKind.Bool, PartKind.U8, PartKind.I8 => {
                if (pos + 1 > slice.len) return error.TruncatedRawPart;
                pos += 1;
                stats.primitive_parts += 1;
            },
            PartKind.U16, PartKind.I16 => {
                if (pos + 2 > slice.len) return error.TruncatedRawPart;
                pos += 2;
                stats.primitive_parts += 1;
            },
            PartKind.U32, PartKind.I32, PartKind.F32 => {
                if (pos + 4 > slice.len) return error.TruncatedRawPart;
                pos += 4;
                stats.primitive_parts += 1;
            },
            PartKind.U64, PartKind.I64, PartKind.F64 => {
                if (pos + 8 > slice.len) return error.TruncatedRawPart;
                pos += 8;
                stats.primitive_parts += 1;
            },
            PartKind.U128, PartKind.I128 => {
                if (pos + 16 > slice.len) return error.TruncatedRawPart;
                pos += 16;
                stats.primitive_parts += 1;
            },
            PartKind.TagPart, PartKind.TagHint => {
                if (pos + 4 > slice.len) return error.TruncatedRawPart;
                const mid = readU32LE(slice, pos).?;
                if (mid >= parts.metas.items.len) return error.InvalidMetaIndex;
                pos += 4;
                stats.primitive_parts += 1;
            },
            PartKind.Text, PartKind.Binary => {
                if (pos + 4 > slice.len) return error.TruncatedRawPart;
                const val = readU32LE(slice, pos).?;
                pos += 4;
                if (tb.isBorrowed()) {
                    if (val >= parts.borrowed_slices.items.len) return error.InvalidBorrowedIndex;
                } else {
                    const slen = @as(usize, @intCast(val));
                    if (pos + slen > slice.len) return error.TruncatedRawPart;
                    pos += slen;
                }
                stats.primitive_parts += 1;
            },
            PartKind.Map, PartKind.Seq => {
                if (pos + 8 > slice.len) return error.TruncatedRawPart;
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 8;
                if (pos + blen > slice.len) return error.TruncatedRawPart;
                stats.container_parts += 1;
                try validateSlice(parts, slice[pos .. pos + blen], depth + 1, stats);
                pos += blen;
            },
            PartKind.MapKey, PartKind.MapValue, PartKind.SeqValue => {
                if (pos + 4 > slice.len) return error.TruncatedRawPart;
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                if (pos + blen > slice.len) return error.TruncatedRawPart;
                stats.container_parts += 1;
                try validateSlice(parts, slice[pos .. pos + blen], depth + 1, stats);
                pos += blen;
            },
            PartKind.Enum, PartKind.Tagged, PartKind.RecordValue, PartKind.TupleValue, PartKind.RecordTupleValue => {
                if (pos + 8 > slice.len) return error.TruncatedRawPart;
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                if (mid >= parts.metas.items.len) return error.InvalidMetaIndex;
                pos += 8;
                if (pos + blen > slice.len) return error.TruncatedRawPart;
                stats.container_parts += 1;
                try validateSlice(parts, slice[pos .. pos + blen], depth + 1, stats);
                pos += blen;
            },
            PartKind.Record, PartKind.Tuple, PartKind.RecordTuple => {
                if (pos + 12 > slice.len) return error.TruncatedRawPart;
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 8).?;
                if (mid >= parts.metas.items.len) return error.InvalidMetaIndex;
                pos += 12;
                if (pos + blen > slice.len) return error.TruncatedRawPart;
                stats.container_parts += 1;
                try validateSlice(parts, slice[pos .. pos + blen], depth + 1, stats);
                pos += blen;
            },
        }
    }
}

/// Checks semantic equality of two `BufferedValue`s regardless of borrowed vs owned encoding.
pub fn bufferedValueEql(a: *const BufferedValue, b: *const BufferedValue): bool {
    return rawSlicesEql(&a.parts, a.parts.bytes.items, &b.parts, b.parts.bytes.items);
}

fn metaIndexEql(a: *const RawParts, ma: u32, b: *const RawParts, mb: u32): bool {
    if (ma >= a.metas.items.len || mb >= b.metas.items.len) return false;
    const ea = a.metas.items[ma];
    const eb = b.metas.items[mb];
    return optTagEql(ea.tag, eb.tag) &&
        optLabelEql(ea.label, eb.label) &&
        optIndexEql(ea.index, eb.index);
}

fn rawSlicesEql(a: *const RawParts, sa: []const u8, b: *const RawParts, sb: []const u8): bool {
    let pa: usize = 0;
    let pb: usize = 0;
    while (pa < sa.len && pb < sb.len) {
        const ta = TagByte.fromRaw(sa[pa]);
        const tb = TagByte.fromRaw(sb[pb]);
        pa += 1;
        pb += 1;
        const ka = ta.kind() orelse return false;
        const kb = tb.kind() orelse return false;
        if (ka != kb) return false;

        switch (ka) {
            PartKind.Null => {},
            PartKind.Bool, PartKind.U8, PartKind.I8 => {
                if (sa[pa] != sb[pb]) return false;
                pa += 1;
                pb += 1;
            },
            PartKind.U16, PartKind.I16 => {
                if (!std.mem.eql(u8, sa[pa .. pa + 2], sb[pb .. pb + 2])) return false;
                pa += 2;
                pb += 2;
            },
            PartKind.U32, PartKind.I32, PartKind.F32 => {
                if (!std.mem.eql(u8, sa[pa .. pa + 4], sb[pb .. pb + 4])) return false;
                pa += 4;
                pb += 4;
            },
            PartKind.U64, PartKind.I64, PartKind.F64 => {
                if (!std.mem.eql(u8, sa[pa .. pa + 8], sb[pb .. pb + 8])) return false;
                pa += 8;
                pb += 8;
            },
            PartKind.U128, PartKind.I128 => {
                if (!std.mem.eql(u8, sa[pa .. pa + 16], sb[pb .. pb + 16])) return false;
                pa += 16;
                pb += 16;
            },
            PartKind.TagPart, PartKind.TagHint => {
                const ma = readU32LE(sa, pa).?;
                const mb = readU32LE(sb, pb).?;
                pa += 4;
                pb += 4;
                if (!metaIndexEql(a, ma, b, mb)) return false;
            },
            PartKind.Text, PartKind.Binary => {
                let slice_a: []const u8 = "";
                if (ta.isBorrowed()) {
                    const bid = readU32LE(sa, pa).?;
                    pa += 4;
                    slice_a = a.borrowed_slices.items[bid];
                } else {
                    const slen = @as(usize, @intCast(readU32LE(sa, pa).?));
                    pa += 4;
                    slice_a = sa[pa .. pa + slen];
                    pa += slen;
                }
                let slice_b: []const u8 = "";
                if (tb.isBorrowed()) {
                    const bid = readU32LE(sb, pb).?;
                    pb += 4;
                    slice_b = b.borrowed_slices.items[bid];
                } else {
                    const slen = @as(usize, @intCast(readU32LE(sb, pb).?));
                    pb += 4;
                    slice_b = sb[pb .. pb + slen];
                    pb += slen;
                }
                if (!std.mem.eql(u8, slice_a, slice_b)) return false;
            },
            PartKind.Map, PartKind.Seq => {
                const la = @as(usize, @intCast(readU32LE(sa, pa).?));
                const lb = @as(usize, @intCast(readU32LE(sb, pb).?));
                pa += 8;
                pb += 8;
                if (!rawSlicesEql(a, sa[pa .. pa + la], b, sb[pb .. pb + lb])) return false;
                pa += la;
                pb += lb;
            },
            PartKind.MapKey, PartKind.MapValue, PartKind.SeqValue => {
                const la = @as(usize, @intCast(readU32LE(sa, pa).?));
                const lb = @as(usize, @intCast(readU32LE(sb, pb).?));
                pa += 4;
                pb += 4;
                if (!rawSlicesEql(a, sa[pa .. pa + la], b, sb[pb .. pb + lb])) return false;
                pa += la;
                pb += lb;
            },
            PartKind.Enum, PartKind.Tagged, PartKind.RecordValue, PartKind.TupleValue, PartKind.RecordTupleValue => {
                const la = @as(usize, @intCast(readU32LE(sa, pa).?));
                const ma = readU32LE(sa, pa + 4).?;
                const lb = @as(usize, @intCast(readU32LE(sb, pb).?));
                const mb = readU32LE(sb, pb + 4).?;
                pa += 8;
                pb += 8;
                if (!metaIndexEql(a, ma, b, mb)) return false;
                if (!rawSlicesEql(a, sa[pa .. pa + la], b, sb[pb .. pb + lb])) return false;
                pa += la;
                pb += lb;
            },
            PartKind.Record, PartKind.Tuple, PartKind.RecordTuple => {
                const la = @as(usize, @intCast(readU32LE(sa, pa).?));
                const ma = readU32LE(sa, pa + 8).?;
                const lb = @as(usize, @intCast(readU32LE(sb, pb).?));
                const mb = readU32LE(sb, pb + 8).?;
                pa += 12;
                pb += 12;
                if (!metaIndexEql(a, ma, b, mb)) return false;
                if (!rawSlicesEql(a, sa[pa .. pa + la], b, sb[pb .. pb + lb])) return false;
                pa += la;
                pb += lb;
            },
        }
    }
    return pa == sa.len && pb == sb.len;
}

/// Formats a `BufferedValue` into a compact human-readable representation for debugging.
pub fn formatBufferedValue(alloc: std.mem.Allocator, val: *const BufferedValue): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try formatRawSlice(alloc, &val.parts, val.parts.bytes.items, &out);
    return out.toOwnedSlice(alloc);
}

fn formatRawSlice(
    alloc: std.mem.Allocator,
    parts: *const RawParts,
    slice: []const u8,
    out: *std.ArrayList(u8),
): !void {
    let pos: usize = 0;
    let first = true;
    while (pos < slice.len) {
        if (!first) try out.appendSlice(alloc, ", ");
        first = false;
        const tb = TagByte.fromRaw(slice[pos]);
        pos += 1;
        const kind = tb.kind() orelse return error.InvalidPartTag;
        let tmp: [64]u8 = undefined;

        switch (kind) {
            PartKind.Null => try out.appendSlice(alloc, "null"),
            PartKind.Bool => {
                try out.appendSlice(alloc, if (slice[pos] != 0) "true" else "false");
                pos += 1;
            },
            PartKind.U8 => {
                const s = std.fmt.bufPrint(&tmp, "{d}", .{slice[pos]}) catch "";
                try out.appendSlice(alloc, s);
                pos += 1;
            },
            PartKind.U16 => {
                const v = std.mem.readInt(u16, slice[pos .. pos + 2][0..2], .little);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 2;
            },
            PartKind.U32 => {
                const v = readU32LE(slice, pos).?;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 4;
            },
            PartKind.U64 => {
                const v = readU64LE(slice, pos).?;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 8;
            },
            PartKind.U128 => {
                const v = std.mem.readInt(u128, slice[pos .. pos + 16][0..16], .little);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 16;
            },
            PartKind.I8 => {
                const v: i8 = @bitCast(slice[pos]);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 1;
            },
            PartKind.I16 => {
                const v = std.mem.readInt(i16, slice[pos .. pos + 2][0..2], .little);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 2;
            },
            PartKind.I32 => {
                const v: i32 = @bitCast(readU32LE(slice, pos).?);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 4;
            },
            PartKind.I64 => {
                const v: i64 = @bitCast(readU64LE(slice, pos).?);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 8;
            },
            PartKind.I128 => {
                const v = std.mem.readInt(i128, slice[pos .. pos + 16][0..16], .little);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 16;
            },
            PartKind.F32 => {
                const v: f32 = @bitCast(readU32LE(slice, pos).?);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 4;
            },
            PartKind.F64 => {
                const v: f64 = @bitCast(readU64LE(slice, pos).?);
                const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch "";
                try out.appendSlice(alloc, s);
                pos += 8;
            },
            PartKind.Text => {
                let txt: []const u8 = "";
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    txt = parts.borrowed_slices.items[bid];
                } else {
                    const slen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    txt = slice[pos .. pos + slen];
                    pos += slen;
                }
                try out.append(alloc, '"');
                try out.appendSlice(alloc, txt);
                try out.append(alloc, '"');
            },
            PartKind.Binary => {
                let bin: []const u8 = "";
                if (tb.isBorrowed()) {
                    const bid = readU32LE(slice, pos).?;
                    pos += 4;
                    bin = parts.borrowed_slices.items[bid];
                } else {
                    const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                    pos += 4;
                    bin = slice[pos .. pos + blen];
                    pos += blen;
                }
                const s = std.fmt.bufPrint(&tmp, "b[{d}]", .{bin.len}) catch "";
                try out.appendSlice(alloc, s);
            },
            PartKind.TagPart => {
                const mid = readU32LE(slice, pos).?;
                pos += 4;
                if (lbl := parts.metas.items[mid].label) {
                    try out.appendSlice(alloc, lbl.asStr());
                } else {
                    try out.appendSlice(alloc, "tag");
                }
            },
            PartKind.TagHint => {
                pos += 4;
                try out.appendSlice(alloc, "@hint");
            },
            PartKind.Seq => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 8;
                try out.append(alloc, '[');
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                try out.append(alloc, ']');
                pos += blen;
            },
            PartKind.Map => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 8;
                try out.append(alloc, '{');
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                try out.append(alloc, '}');
                pos += blen;
            },
            PartKind.MapKey, PartKind.MapValue, PartKind.SeqValue => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 4;
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                pos += blen;
            },
            PartKind.Record, PartKind.Tuple, PartKind.RecordTuple => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 8).?;
                pos += 12;
                if (lbl := parts.metas.items[mid].label) {
                    try out.appendSlice(alloc, lbl.asStr());
                }
                try out.append(alloc, '{');
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                try out.append(alloc, '}');
                pos += blen;
            },
            PartKind.Enum, PartKind.Tagged => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 8;
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                pos += blen;
            },
            PartKind.RecordValue, PartKind.RecordTupleValue => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                const mid = readU32LE(slice, pos + 4).?;
                pos += 8;
                if (lbl := parts.metas.items[mid].label) {
                    try out.appendSlice(alloc, lbl.asStr());
                    try out.appendSlice(alloc, ": ");
                }
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                pos += blen;
            },
            PartKind.TupleValue => {
                const blen = @as(usize, @intCast(readU32LE(slice, pos).?));
                pos += 8;
                try formatRawSlice(alloc, parts, slice[pos .. pos + blen], out);
                pos += blen;
            },
        }
    }
}
