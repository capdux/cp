// packages/referencing/src/path.cp
// JSON Pointer path nodes (`Location`, `LocationSegment`) and RFC 6901 escaping utilities.

const std = @import("std");

/// Kind of JSON Pointer path segment.
pub enum LocationSegmentKind {
    Key,
    Index,
}

/// A single segment in a JSON Pointer path (object key or array index).
pub struct LocationSegment {
    kind: LocationSegmentKind = .Key,
    key: []const u8 = "",
    index: usize = 0,
    owned_key: bool = false,

    pub static fn fromKey(k: []const u8): LocationSegment {
        return LocationSegment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: false,
        };
    }

    pub static fn fromOwnedKey(k: []const u8): LocationSegment {
        return LocationSegment{
            kind: .Key,
            key: k,
            index: 0,
            owned_key: true,
        };
    }

    pub static fn fromIndex(idx: usize): LocationSegment {
        return LocationSegment{
            kind: .Index,
            key: "",
            index: idx,
            owned_key: false,
        };
    }

    pub fn isKey(): bool {
        return _.kind == .Key;
    }

    pub fn isIndex(): bool {
        return _.kind == .Index;
    }

    pub fn asKey(): ([]const u8)? {
        if (_.kind == .Key) return _.key;
        return null;
    }

    pub fn asIndex(): usize? {
        if (_.kind == .Index) return _.index;
        return null;
    }

    pub fn equals(other: LocationSegment): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Key => std.mem.eql(u8, _.key, other.key),
            .Index => _.index == other.index,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_key && _.key.len > 0) {
            allocator.free(_.key);
            _.key = "";
            _.owned_key = false;
        }
    }
}

/// Alias matching upstream `JsonPointerSegment`.
pub type JsonPointerSegment = LocationSegment;

/// Owned JSON Pointer path representing a sequence of `LocationSegment`s from document root.
pub struct Location {
    allocator: std.mem.Allocator,
    segments: std.ArrayList(LocationSegment),

    pub static fn init(allocator: std.mem.Allocator): Location {
        return Location{
            allocator: allocator,
            segments: std.ArrayList(LocationSegment).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.segments.items.len) {
            _.segments.items[i].deinit(_.allocator);
        }
        _.segments.deinit(_.allocator);
    }

    pub fn push(*_, seg: LocationSegment): void! {
        try _.segments.append(_.allocator, seg);
    }

    pub fn pushKey(*_, key: []const u8): void! {
        const dup = try _.allocator.dupe(u8, key);
        try _.segments.append(_.allocator, LocationSegment.fromOwnedKey(dup));
    }

    pub fn pushKeyBorrowed(*_, key: []const u8): void! {
        try _.segments.append(_.allocator, LocationSegment.fromKey(key));
    }

    pub fn pushIndex(*_, idx: usize): void! {
        try _.segments.append(_.allocator, LocationSegment.fromIndex(idx));
    }

    pub fn pop(*_) {
        if (_.segments.items.len == 0) return;
        let popped = _.segments.pop() ?? return;
        popped.deinit(_.allocator);
    }

    pub fn clear(*_) {
        for (i of 0.._.segments.items.len) {
            _.segments.items[i].deinit(_.allocator);
        }
        _.segments.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.segments.items.len;
    }

    pub fn isEmpty(): bool {
        return _.segments.items.len == 0;
    }

    pub fn get(idx: usize): LocationSegment? {
        if (idx >= _.segments.items.len) return null;
        return _.segments.items[idx];
    }

    pub fn last(): LocationSegment? {
        if (_.segments.items.len == 0) return null;
        return _.segments.items[_.segments.items.len - 1];
    }

    pub fn asSlice(): []const LocationSegment {
        return _.segments.items;
    }

    /// Format this location as an RFC 6901 JSON Pointer string (e.g. `""` or `"/a/0/b~1c"`).
    pub fn toPointerString(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        for (seg of _.segments.items) {
            try buf.append(allocator, '/');
            if (seg.isKey()) {
                try writeEscapedStr(allocator, *buf, seg.key);
            } else {
                try writeIndex(allocator, *buf, seg.index);
            }
        }
        return buf.toOwnedSlice(allocator);
    }

    /// Format this location as a fragment JSON Pointer string (e.g. `"#"` or `"#/a/0/b~1c"`).
    pub fn toFragmentString(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(allocator);
        try buf.append(allocator, '#');
        for (seg of _.segments.items) {
            try buf.append(allocator, '/');
            if (seg.isKey()) {
                try writeEscapedStr(allocator, *buf, seg.key);
            } else {
                try writeIndex(allocator, *buf, seg.index);
            }
        }
        return buf.toOwnedSlice(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): Location! {
        let out = Location.init(allocator);
        errdefer out.deinit();
        for (seg of _.segments.items) {
            if (seg.isKey()) {
                try out.pushKey(seg.key);
            } else {
                try out.pushIndex(seg.index);
            }
        }
        return out;
    }

    pub fn equals(other: Location): bool {
        if (_.segments.items.len != other.segments.items.len) return false;
        for (i of 0.._.segments.items.len) {
            if (!_.segments.items[i].equals(other.segments.items[i])) return false;
        }
        return true;
    }
}

/// Alias matching upstream `JsonPointerNode`.
pub type JsonPointerNode = Location;

const SWAR_ONES: u64 = 0x0101_0101_0101_0101;
const SWAR_HIGHS: u64 = 0x8080_8080_8080_8080;

/// High bit set in each byte of `word` that is `~` or `/`; exact for the lowest such byte.
fn escapeMask(word: u64): u64 {
    const tilde = word ^ (SWAR_ONES * ('~' as u64));
    const slash = word ^ (SWAR_ONES * ('/' as u64));
    return (((tilde -% SWAR_ONES) & ~tilde) | ((slash -% SWAR_ONES) & ~slash)) & SWAR_HIGHS;
}

/// Position of the first `~` or `/`, eight bytes per step (SWAR).
pub fn firstEscape(bytes: []const u8): usize? {
    let offset: usize = 0;
    while (offset + 8 <= bytes.len) {
        const word = std.mem.readInt(u64, bytes[offset..offset + 8][0..8], .little);
        const mask = escapeMask(word);
        if (mask != 0) {
            const tz = @ctz(mask) as usize;
            return offset + (tz / 8);
        }
        offset += 8;
    }
    while (offset < bytes.len) {
        const b = bytes[offset];
        if (b == '~' || b == '/') return offset;
        offset += 1;
    }
    return null;
}

/// Escape a key into a JSON Pointer segment: `~` -> `~0`, `/` -> `~1`.
/// Appends the escaped form of `value` directly to `buffer`.
pub fn writeEscapedStr(
    allocator: std.mem.Allocator,
    buffer: *std.ArrayList(u8),
    value: []const u8,
): void! {
    let remaining = value;
    while (idx := firstEscape(remaining)) {
        if (idx > 0) {
            try buffer.appendSlice(allocator, remaining[0..idx]);
        }
        if (remaining[idx] == '~') {
            try buffer.appendSlice(allocator, "~0");
        } else {
            try buffer.appendSlice(allocator, "~1");
        }
        remaining = remaining[idx + 1..];
    }
    if (remaining.len > 0) {
        try buffer.appendSlice(allocator, remaining);
    }
}

/// Format an array index directly into `buffer`.
pub fn writeIndex(
    allocator: std.mem.Allocator,
    buffer: *std.ArrayList(u8),
    idx: usize,
): void! {
    let tmp: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(&tmp, "{d}", .{idx}) catch return;
    try buffer.appendSlice(allocator, formatted);
}

/// Allocate and return the RFC 6901 escaped version of a single JSON Pointer segment.
pub fn escapePathSegment(allocator: std.mem.Allocator, value: []const u8): ([]u8)! {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(allocator);
    try writeEscapedStr(allocator, *buf, value);
    return buf.toOwnedSlice(allocator);
}
