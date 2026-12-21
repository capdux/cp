// metro-source-map/src/b64Builder.cp — Base64 VLQ encoding/decoding (reusing cap:sourcemap) and B64Builder
const std = @import("std");
import { BASE64_CHARS, decodeBase64Sextet } from "cap:sourcemap";
import { SourceMapError } from "./types.cp";

pub const COMMA: u8 = 0x2c;
pub const SEMICOLON: u8 = 0x3b;
pub const VLQ_BASE_SHIFT: u5 = 5;
pub const VLQ_BASE_MASK: u32 = (1 << 5) - 1;
pub const VLQ_CONTINUATION_BIT: u32 = 1 << 5;
pub const MAX_SEGMENT_LENGTH: usize = 7;

/// Encode a signed 32-bit integer as Base64 VLQ into `out` starting at `pos`, returning new `pos`.
pub fn encodeVlqInto(value: i32, out: []u8, start_pos: usize): usize {
    let vlq: u32 = if (value < 0)
        (@as(u32, @intCast(-@as(i64, value))) << 1) | 1
    else
        @as(u32, @intCast(value)) << 1;

    let pos = start_pos;
    while (true) {
        let digit = vlq & VLQ_BASE_MASK;
        vlq = vlq >> VLQ_BASE_SHIFT;
        if (vlq > 0) {
            digit = digit | VLQ_CONTINUATION_BIT;
        }
        out[pos] = BASE64_CHARS[digit];
        pos += 1;
        if (vlq == 0) { break; }
    }
    return pos;
}

pub struct VlqDecodeResult {
    pub value: i32,
    pub next_index: usize,
}

/// Decode a single Base64 VLQ signed integer from `mappings` starting at `index`.
pub fn decodeVlqAt(mappings: []const u8, index: usize): !VlqDecodeResult {
    let i = index;
    let shift: u5 = 0;
    let accum: u32 = 0;
    while (true) {
        if (i >= mappings.len) {
            return SourceMapError.InvalidVlq;
        }
        const sextet = decodeBase64Sextet(mappings[i]) ?? return SourceMapError.InvalidVlq;
        i += 1;
        const cont = (sextet & 32) != 0;
        const part: u32 = @as(u32, sextet & 31);
        accum = accum | (part << shift);
        if (!cont) { break; }
        if (shift >= 25) { return SourceMapError.InvalidVlq; }
        shift += 5;
    }
    const neg = (accum & 1) != 0;
    const mag: i64 = @intCast(accum >> 1);
    const signed_val: i32 = if (neg) @intCast(-mag) else @intCast(mag);
    return VlqDecodeResult{ value: signed_val, next_index: i };
}

/// High-speed growing Base64 VLQ mapping string builder (Metro `B64Builder`).
pub struct B64Builder {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    has_segment: bool,

    pub static fn init(allocator: std.mem.Allocator): B64Builder {
        return B64Builder{
            allocator: allocator,
            buf: std.ArrayList(u8).empty,
            has_segment: false,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn markLines(*_, n: usize): !void {
        if (n == 0) { return; }
        _.has_segment = false;
        let i: usize = 0;
        while (i < n) {
            try _.buf.append(_.allocator, SEMICOLON);
            i += 1;
        }
    }

    pub fn startSegment(*_, column: i32): !void {
        if (_.has_segment) {
            try _.buf.append(_.allocator, COMMA);
        } else {
            _.has_segment = true;
        }
        try _.append(column);
    }

    pub fn append(*_, value: i32): !void {
        let tmp: [MAX_SEGMENT_LENGTH]u8 = undefined;
        const written = encodeVlqInto(value, &tmp, 0);
        try _.buf.appendSlice(_.allocator, tmp[0..written]);
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return try unsafe { allocator.dupe(u8, _.buf.items) };
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
        _.has_segment = false;
    }
}

/// Insertion-ordered string deduplication table (Metro `IndexedSet`).
pub struct IndexedSet {
    allocator: std.mem.Allocator,
    map: std.StringHashMap(usize),
    list: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator): IndexedSet {
        return IndexedSet{
            allocator: allocator,
            map: std.StringHashMap(usize).init(allocator),
            list: std.ArrayList([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit();
        _.list.deinit(_.allocator);
    }

    pub fn indexFor(*_, item: []const u8): !usize {
        if (existing := _.map.get(item)) {
            return existing;
        }
        const idx = _.list.items.len;
        try _.list.append(_.allocator, item);
        try _.map.put(item, idx);
        return idx;
    }

    pub fn items(): []const []const u8 {
        return _.list.items;
    }

    pub fn count(): usize {
        return _.list.items.len;
    }
}
