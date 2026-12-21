// pprof-format StringTable with O(1) deduplication (dist/esm/string-table.js 1:1 port)
const std = @import("std");
import {
    K_TYPE_LENGTH_DELIM,
    measureTag,
    encodeTag,
    varintLengthU64,
    encodeVarintU64,
    measureStringField,
    encodeStringField,
} from "./protobuf.cp";

pub const PPROF_STRING_TABLE_FIELD: u32 = 6;

/// Deduplicated string table shared by Google pprof (`field = 6`) and OTel `ProfilesDictionary` (`field = 5`).
/// By default index 0 is `""` (empty string), matching both pprof and OTel specifications.
pub struct StringTable {
    pub alloc: std.mem.Allocator,
    pub strings: std.ArrayListUnmanaged([]u8),
    pub index_map: std.StringHashMapUnmanaged(i64),

    /// Create a `StringTable` pre-seeded with `""` at index 0.
    pub static fn init(alloc: std.mem.Allocator): !StringTable {
        let st = StringTable.initEmpty(alloc);
        errdefer st.deinit();
        let * = try st.dedup("");
        return st;
    }

    /// Create an empty `StringTable` without the initial `""` entry (for decoding wire payloads).
    pub static fn initEmpty(alloc: std.mem.Allocator): StringTable {
        return StringTable {
            alloc: alloc,
            strings: std.ArrayListUnmanaged([]u8).empty,
            index_map: .{},
        };
    }

    pub fn deinit(*_) {
        for (s of _.strings.items) {
            unsafe { _.alloc.free(s); }
        }
        _.strings.deinit(_.alloc);
        _.index_map.deinit(_.alloc);
    }

    /// Deduplicate `value` and return its table index (`dedup`).
    pub fn dedup(*_, value: []const u8): !i64 {
        if (existing := _.index_map.get(value)) {
            return existing;
        }
        const idx: i64 = @intCast(_.strings.items.len);
        const dup = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(dup); } }
        try _.strings.append(_.alloc, dup);
        try _.index_map.put(_.alloc, dup, idx);
        return idx;
    }

    /// Append a decoded wire string without deduplicating (preserves exact wire indices during decode).
    pub fn appendRaw(*_, value: []const u8): !void {
        const idx: i64 = @intCast(_.strings.items.len);
        const dup = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(dup); } }
        try _.strings.append(_.alloc, dup);
        if (!_.index_map.contains(dup)) {
            try _.index_map.put(_.alloc, dup, idx);
        }
    }

    /// Retrieve string by index.
    pub fn get(idx: i64): ([]const u8)? {
        if (idx < 0) return null;
        const u: usize = @intCast(idx);
        if (u >= _.strings.items.len) return null;
        return _.strings.items[u];
    }

    pub fn len(): usize {
        return _.strings.items.len;
    }

    /// Measure total encoded byte length of all entries as repeated string field `field`.
    pub fn measure(field: u32): usize {
        let total: usize = 0;
        const tag_len = measureTag(field);
        for (s of _.strings.items) {
            total += tag_len + varintLengthU64(@intCast(s.len)) + s.len;
        }
        return total;
    }

    /// Encoded length as pprof's `string_table` (field 6).
    pub fn encodedLength(): usize {
        return _.measure(PPROF_STRING_TABLE_FIELD);
    }

    /// Encode all entries as repeated string field `field` into `buf[offset..]`.
    pub fn encodeToBuffer(buf: []u8, offset: usize, field: u32): usize {
        let pos = offset;
        for (s of _.strings.items) {
            pos = encodeStringField(buf, pos, field, s, true);
        }
        return pos;
    }

    /// Allocate and encode the table as pprof's `string_table` (field 6).
    pub fn encode(alloc: std.mem.Allocator): ![]u8 {
        const total = _.encodedLength();
        let buf = try unsafe { alloc.alloc(u8, total) };
        let * = _.encodeToBuffer(buf, 0, PPROF_STRING_TABLE_FIELD);
        return buf;
    }

    /// Encode a single pprof `string_table` entry (field 6 tag + length + UTF-8 bytes).
    pub static fn encodeSingleEntry(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
        const total = measureStringField(PPROF_STRING_TABLE_FIELD, s, true);
        let buf = try unsafe { alloc.alloc(u8, total) };
        let * = encodeStringField(buf, 0, PPROF_STRING_TABLE_FIELD, s, true);
        return buf;
    }
}
