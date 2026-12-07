// Spec-compliant MaxMind DB v2 binary writer (`MmdbBuilder`), supporting
// 24/28/32-bit record sizes, IPv4 & IPv6 trees, all MMDB data types, pointer
// compression, 16-byte separator, and metadata encoding.

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { Ipv4Addr, Ipv6Addr, IpNet } from "./ip.cp";
import { DataType, MapEntry, Value } from "./value.cp";
import { METADATA_START_MARKER, DATA_SECTION_SEPARATOR_SIZE } from "./metadata.cp";

const EMPTY_BRANCH: i64 = -1;

struct TreeNode {
    /// >= 0: child node index; -1: empty; <= -2: leaf data offset `-(val + 2)`.
    left: i64,
    right: i64,
}

/// Builder for constructing valid MaxMind DB v2 `.mmdb` binary buffers in memory.
pub struct MmdbBuilder {
    alloc: std.mem.Allocator,
    ip_version: u16,
    record_size: u16,
    database_type: []const u8,
    build_epoch: u64,
    nodes: std.ArrayList(TreeNode),
    data_section: std.ArrayList(u8),
    str_cache: std.StringHashMapUnmanaged(usize),

    pub static fn init(
        alloc: std.mem.Allocator,
        ip_version: u16,
        record_size: u16,
        database_type: []const u8,
    ): MaxMindDbError!MmdbBuilder {
        if (ip_version != 4 and ip_version != 6) {
            return MaxMindDbError.InvalidInput;
        }
        if (record_size != 24 and record_size != 28 and record_size != 32) {
            return MaxMindDbError.UnsupportedFormat;
        }
        let b = MmdbBuilder {
            alloc: alloc,
            ip_version: ip_version,
            record_size: record_size,
            database_type: database_type,
            build_epoch: 1700000000,
            nodes: .empty,
            data_section: .empty,
            str_cache: .empty,
        };
        try b.nodes.append(alloc, TreeNode { left: EMPTY_BRANCH, right: EMPTY_BRANCH });
        return b;
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
        _.data_section.deinit(_.alloc);
        _.str_cache.deinit(_.alloc);
    }

    pub fn setBuildEpoch(*_, epoch: u64) {
        _.build_epoch = epoch;
    }

    /// Encode `val` into the data section and insert it at the given CIDR prefix.
    pub fn insert(*_, cidr: IpNet, val: *const Value): MaxMindDbError!void {
        const data_offset = _.data_section.items.len;
        try _.encodeValue(&_.data_section, val, true);
        const leaf_tag: i64 = -(@as(i64, @intCast(data_offset)) + 2);

        switch (cidr) {
            .v4 => |net4| {
                if (_.ip_version == 6) {
                    const v6 = net4.addr.toIpv6Compatible();
                    try _.insertBits(v6.toU128(), 128, 96 + net4.prefix_len, leaf_tag);
                } else {
                    try _.insertBits(@as(u128, net4.addr.toU32()), 32, net4.prefix_len, leaf_tag);
                }
            },
            .v6 => |net6| {
                if (_.ip_version != 6) {
                    return MaxMindDbError.InvalidInput;
                }
                try _.insertBits(net6.addr.toU128(), 128, net6.prefix_len, leaf_tag);
            },
        }
    }

    fn insertBits(*_, ip_bits: u128, total_bits: u8, prefix_len: u8, leaf_tag: i64): MaxMindDbError!void {
        if (prefix_len == 0) {
            _.nodes.items[0].left = leaf_tag;
            _.nodes.items[0].right = leaf_tag;
            return;
        }
        let cur: usize = 0;
        let depth: u8 = 0;
        while (depth < prefix_len) {
            const shift: u7 = @intCast(total_bits - 1 - depth);
            const bit: u1 = @intCast((ip_bits >> shift) & 1);
            const is_last = (depth + 1) == prefix_len;

            if (is_last) {
                if (bit == 0) {
                    _.nodes.items[cur].left = leaf_tag;
                } else {
                    _.nodes.items[cur].right = leaf_tag;
                }
                return;
            }

            const existing = if (bit == 0) _.nodes.items[cur].left else _.nodes.items[cur].right;
            if (existing >= 0) {
                cur = @intCast(existing);
            } else {
                const new_idx = _.nodes.items.len;
                // Preserve any covering leaf on the sibling path when splitting.
                try _.nodes.append(_.alloc, TreeNode { left: existing, right: existing });
                if (bit == 0) {
                    _.nodes.items[cur].left = @intCast(new_idx);
                } else {
                    _.nodes.items[cur].right = @intCast(new_idx);
                }
                cur = new_idx;
            }
            depth += 1;
        }
    }

    /// Serialize the complete `.mmdb` file (search tree + 16-byte separator +
    /// data section + marker + metadata map) into an owned byte slice.
    pub fn build(*_, alloc: std.mem.Allocator): MaxMindDbError![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        const node_count: u32 = @intCast(_.nodes.items.len);
        for (i of 0.._.nodes.items.len) {
            const n = _.nodes.items[i];
            const left_val = encodeBranch(n.left, node_count);
            const right_val = encodeBranch(n.right, node_count);
            try writeNodeRecord(alloc, &out, _.record_size, left_val, right_val);
        }

        // 16-byte zero separator
        try out.appendNTimes(alloc, 0, DATA_SECTION_SEPARATOR_SIZE);

        // Data section
        try out.appendSlice(alloc, _.data_section.items);

        // Metadata marker
        try out.appendSlice(alloc, &METADATA_START_MARKER);

        // Metadata map
        let desc_entries: [1]MapEntry = [
            MapEntry { key: "en", value: Value { .utf8_string = _.database_type } },
        ];
        let lang_items: [1]Value = [
            Value { .utf8_string = "en" },
        ];
        let meta_entries: [9]MapEntry = [
            MapEntry { key: "binary_format_major_version", value: Value { .uint16 = 2 } },
            MapEntry { key: "binary_format_minor_version", value: Value { .uint16 = 0 } },
            MapEntry { key: "build_epoch", value: Value { .uint64 = _.build_epoch } },
            MapEntry { key: "database_type", value: Value { .utf8_string = _.database_type } },
            MapEntry { key: "description", value: Value { .map = &desc_entries } },
            MapEntry { key: "ip_version", value: Value { .uint16 = _.ip_version } },
            MapEntry { key: "languages", value: Value { .array = &lang_items } },
            MapEntry { key: "node_count", value: Value { .uint32 = node_count } },
            MapEntry { key: "record_size", value: Value { .uint16 = _.record_size } },
        ];
        const meta_val = Value { .map = &meta_entries };
        try _.encodeValueTo(alloc, &out, &meta_val, false);

        return try out.toOwnedSlice(alloc);
    }

    fn encodeValue(*_, out: *std.ArrayList(u8), val: *const Value, allow_pointers: bool): MaxMindDbError!void {
        try _.encodeValueTo(_.alloc, out, val, allow_pointers);
    }

    fn encodeValueTo(
        *_,
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        val: *const Value,
        allow_pointers: bool,
    ): MaxMindDbError!void {
        switch (val.*) {
            .utf8_string => |s| {
                if (allow_pointers and s.len >= 3) {
                    if (cached_off := _.str_cache.get(s)) {
                        try writePointer(alloc, out, cached_off);
                        return;
                    }
                    try _.str_cache.put(_.alloc, s, out.items.len);
                }
                try writeHeader(alloc, out, .utf8_string, s.len);
                try out.appendSlice(alloc, s);
            },
            .bytes => |b| {
                try writeHeader(alloc, out, .bytes, b.len);
                try out.appendSlice(alloc, b);
            },
            .boolean => |b| {
                try writeHeader(alloc, out, .boolean, if (b) 1 else 0);
            },
            .double => |d| {
                try writeHeader(alloc, out, .double, 8);
                const bits: u64 = @bitCast(d);
                try writeBeFixed(alloc, out, bits, 8);
            },
            .float => |f| {
                try writeHeader(alloc, out, .float, 4);
                const bits: u32 = @bitCast(f);
                try writeBeFixed(alloc, out, @as(u64, bits), 4);
            },
            .uint16 => |v| {
                let buf: [2]u8 = undefined;
                const slice = encodeBeUint(&buf, @as(u64, v));
                try writeHeader(alloc, out, .uint16, slice.len);
                try out.appendSlice(alloc, slice);
            },
            .uint32 => |v| {
                let buf: [4]u8 = undefined;
                const slice = encodeBeUint(&buf, @as(u64, v));
                try writeHeader(alloc, out, .uint32, slice.len);
                try out.appendSlice(alloc, slice);
            },
            .int32 => |v| {
                const raw: u32 = @bitCast(v);
                let buf: [4]u8 = undefined;
                const slice = encodeBeUint(&buf, @as(u64, raw));
                try writeHeader(alloc, out, .int32, slice.len);
                try out.appendSlice(alloc, slice);
            },
            .uint64 => |v| {
                let buf: [8]u8 = undefined;
                const slice = encodeBeUint(&buf, v);
                try writeHeader(alloc, out, .uint64, slice.len);
                try out.appendSlice(alloc, slice);
            },
            .uint128 => |v| {
                let buf: [16]u8 = undefined;
                const slice = encodeBeU128(&buf, v);
                try writeHeader(alloc, out, .uint128, slice.len);
                try out.appendSlice(alloc, slice);
            },
            .array => |items| {
                try writeHeader(alloc, out, .array, items.len);
                for (i of 0..items.len) {
                    try _.encodeValueTo(alloc, out, &items[i], allow_pointers);
                }
            },
            .map => |entries| {
                try writeHeader(alloc, out, .map, entries.len);
                for (i of 0..entries.len) {
                    const key_val = Value { .utf8_string = entries[i].key };
                    try _.encodeValueTo(alloc, out, &key_val, allow_pointers);
                    try _.encodeValueTo(alloc, out, &entries[i].value, allow_pointers);
                }
            },
        }
    }
}

fn encodeBranch(branch: i64, node_count: u32): u32 {
    if (branch == EMPTY_BRANCH) {
        return node_count;
    }
    if (branch >= 0) {
        return @intCast(branch);
    }
    const data_offset: u64 = @intCast(-(branch + 2));
    return @intCast(@as(u64, node_count) + DATA_SECTION_SEPARATOR_SIZE + data_offset);
}

fn writeNodeRecord(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    record_size: u16,
    left: u32,
    right: u32,
): MaxMindDbError!void {
    if (record_size == 24) {
        const bytes: [6]u8 = [
            @intCast((left >> 16) & 0xff),
            @intCast((left >> 8) & 0xff),
            @intCast(left & 0xff),
            @intCast((right >> 16) & 0xff),
            @intCast((right >> 8) & 0xff),
            @intCast(right & 0xff),
        ];
        try out.appendSlice(alloc, &bytes);
    } else if (record_size == 28) {
        const mid: u8 = @intCast((((left >> 24) & 0x0f) << 4) | ((right >> 24) & 0x0f));
        const bytes: [7]u8 = [
            @intCast((left >> 16) & 0xff),
            @intCast((left >> 8) & 0xff),
            @intCast(left & 0xff),
            mid,
            @intCast((right >> 16) & 0xff),
            @intCast((right >> 8) & 0xff),
            @intCast(right & 0xff),
        ];
        try out.appendSlice(alloc, &bytes);
    } else {
        const bytes: [8]u8 = [
            @intCast((left >> 24) & 0xff),
            @intCast((left >> 16) & 0xff),
            @intCast((left >> 8) & 0xff),
            @intCast(left & 0xff),
            @intCast((right >> 24) & 0xff),
            @intCast((right >> 16) & 0xff),
            @intCast((right >> 8) & 0xff),
            @intCast(right & 0xff),
        ];
        try out.appendSlice(alloc, &bytes);
    }
}

fn writeHeader(alloc: std.mem.Allocator, out: *std.ArrayList(u8), dtype: DataType, size: usize): MaxMindDbError!void {
    const raw_type = dtype.toByte();
    const is_ext = raw_type >= 8;
    const ctrl_type: u8 = if (is_ext) 0 else raw_type;

    let size_bits: u8 = 0;
    if (size < 29) {
        size_bits = @intCast(size);
    } else if (size < 285) {
        size_bits = 29;
    } else if (size < 65821) {
        size_bits = 30;
    } else {
        size_bits = 31;
    }

    try out.append(alloc, (ctrl_type << 5) | size_bits);
    if (is_ext) {
        try out.append(alloc, raw_type - 7);
    }

    if (size >= 29 and size < 285) {
        try out.append(alloc, @intCast(size - 29));
    } else if (size >= 285 and size < 65821) {
        const rem = size - 285;
        try out.append(alloc, @intCast((rem >> 8) & 0xff));
        try out.append(alloc, @intCast(rem & 0xff));
    } else if (size >= 65821) {
        const rem = size - 65821;
        try out.append(alloc, @intCast((rem >> 16) & 0xff));
        try out.append(alloc, @intCast((rem >> 8) & 0xff));
        try out.append(alloc, @intCast(rem & 0xff));
    }
}

fn writePointer(alloc: std.mem.Allocator, out: *std.ArrayList(u8), target: usize): MaxMindDbError!void {
    if (target < 2048) {
        const b0: u8 = (1 << 5) | @as(u8, @intCast((target >> 8) & 0x07));
        const b1: u8 = @intCast(target & 0xff);
        try out.append(alloc, b0);
        try out.append(alloc, b1);
    } else if (target < 526336) {
        const adj = target - 2048;
        const b0: u8 = (1 << 5) | (1 << 3) | @as(u8, @intCast((adj >> 16) & 0x07));
        try out.append(alloc, b0);
        try out.append(alloc, @intCast((adj >> 8) & 0xff));
        try out.append(alloc, @intCast(adj & 0xff));
    } else if (target < 134744064) {
        const adj = target - 526336;
        const b0: u8 = (1 << 5) | (2 << 3) | @as(u8, @intCast((adj >> 24) & 0x07));
        try out.append(alloc, b0);
        try out.append(alloc, @intCast((adj >> 16) & 0xff));
        try out.append(alloc, @intCast((adj >> 8) & 0xff));
        try out.append(alloc, @intCast(adj & 0xff));
    } else {
        const b0: u8 = (1 << 5) | (3 << 3);
        try out.append(alloc, b0);
        try writeBeFixed(alloc, out, @as(u64, target), 4);
    }
}

fn writeBeFixed(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: u64, nbytes: usize): MaxMindDbError!void {
    let i: usize = nbytes;
    while (i > 0) {
        i -= 1;
        const shift: u6 = @intCast(i * 8);
        try out.append(alloc, @intCast((val >> shift) & 0xff));
    }
}

fn encodeBeUint(buf: []u8, val: u64): []const u8 {
    if (val == 0) {
        return buf[0..0];
    }
    let tmp = val;
    let idx: usize = buf.len;
    while (tmp > 0 and idx > 0) {
        idx -= 1;
        buf[idx] = @intCast(tmp & 0xff);
        tmp >>= 8;
    }
    return buf[idx..];
}

fn encodeBeU128(buf: *[16]u8, val: u128): []const u8 {
    if (val == 0) {
        return buf[0..0];
    }
    let tmp = val;
    let idx: usize = 16;
    while (tmp > 0 and idx > 0) {
        idx -= 1;
        buf[idx] = @intCast(tmp & 0xff);
        tmp >>= 8;
    }
    return buf[idx..16];
}
