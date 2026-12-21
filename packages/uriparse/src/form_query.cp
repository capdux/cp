// application/x-www-form-urlencoded MultiMap query parser, editor, sorter, and serializer.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isUnreserved, getPercentEncodedValue, HEX_UPPER } from "./utility.cp";
import { Query } from "./query.cp";

/// Decodes an `application/x-www-form-urlencoded` component (`+` -> space, `%XX` -> byte).
pub fn formUrlDecode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.reserve(input.len);

    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b == '+') {
            try out.appendByte(' ');
            i += 1;
        } else if (b == '%' && i + 2 < input.len) {
            if (p := getPercentEncodedValue(input[i + 1], input[i + 2])) {
                try out.appendByte(p.value);
                i += 3;
            } else {
                try out.appendByte(b);
                i += 1;
            }
        } else {
            try out.appendByte(b);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

/// Encodes a byte slice in `application/x-www-form-urlencoded` form (` ` -> `+`, unreserved kept).
pub fn formUrlEncode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (i of 0..input.len) {
        const b = input[i];
        if (b == ' ') {
            try out.appendByte('+');
        } else if (isUnreserved(b) || b == '*') {
            try out.appendByte(b);
        } else {
            try out.appendByte('%');
            try out.appendByte(HEX_UPPER[@as(usize, b >> 4)]);
            try out.appendByte(HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
    return try out.toOwnedSlice();
}

/// An owned decoded `(key, value)` entry inside `FormQuery`.
pub struct FormEntry {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Mutable ordered multi-map of decoded query parameters (`URLSearchParams` / `form_urlencoded` semantics).
pub struct FormQuery {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(FormEntry),

    pub static fn init(alloc: std.mem.Allocator): FormQuery {
        return FormQuery { alloc: alloc, entries: .empty };
    }

    /// Parses a raw query string (with or without leading `?`) into decoded `FormEntry` pairs.
    pub static fn parse(alloc: std.mem.Allocator, raw_in: []const u8): !FormQuery {
        let fq = FormQuery.init(alloc);
        errdefer fq.deinit();

        const raw = if (raw_in.len > 0 && raw_in[0] == '?') raw_in[1..] else raw_in;
        if (raw.len == 0) return fq;

        let it = std.mem.splitScalar(u8, raw, '&');
        while (chunk := it.next()) {
            if (chunk.len == 0) continue;
            if (eq := std.mem.indexOfScalar(u8, chunk, '=')) {
                const k = try formUrlDecode(alloc, chunk[0..eq]);
                errdefer { unsafe { alloc.free(k); } }
                const v = try formUrlDecode(alloc, chunk[eq + 1 ..]);
                errdefer { unsafe { alloc.free(v); } }
                try fq.entries.append(alloc, FormEntry { key: k, value: v });
            } else {
                const k = try formUrlDecode(alloc, chunk);
                errdefer { unsafe { alloc.free(k); } }
                const v = try unsafe { alloc.dupe(u8, "") };
                errdefer { unsafe { alloc.free(v); } }
                try fq.entries.append(alloc, FormEntry { key: k, value: v });
            }
        }
        return fq;
    }

    pub static fn fromQuery(alloc: std.mem.Allocator, q: Query): !FormQuery {
        return FormQuery.parse(alloc, q.asStr());
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Returns the first value associated with `key`, or `null` if absent.
    pub fn get(key: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    /// Returns true if at least one entry has `key`.
    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Counts how many entries have `key`.
    pub fn countKey(key: []const u8): usize {
        let n: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) n += 1;
        }
        return n;
    }

    /// Collects all values associated with `key` (borrowed slices) into `out`.
    pub fn getAll(key: []const u8, out: *std.ArrayListUnmanaged([]const u8), alloc: std.mem.Allocator): !usize {
        let n: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                try out.append(alloc, _.entries.items[i].value);
                n += 1;
            }
        }
        return n;
    }

    /// Appends a new `(key, value)` pair without removing existing entries for `key`.
    pub fn append(*_, key: []const u8, value: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v); } }
        try _.entries.append(_.alloc, FormEntry { key: k, value: v });
    }

    /// Sets `key` to `value`, replacing the first existing occurrence and removing duplicates.
    pub fn set(*_, key: []const u8, value: []const u8): !void {
        let found_first = false;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                if (!found_first) {
                    const nv = try unsafe { _.alloc.dupe(u8, value) };
                    unsafe { _.alloc.free(_.entries.items[i].value); }
                    _.entries.items[i].value = nv;
                    found_first = true;
                    i += 1;
                } else {
                    _.entries.items[i].deinit(_.alloc);
                    * = _.entries.orderedRemove(i);
                }
            } else {
                i += 1;
            }
        }
        if (!found_first) {
            try _.append(key, value);
        }
    }

    /// Removes all entries with `key`, returning the number of removed entries.
    pub fn remove(*_, key: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].deinit(_.alloc);
                * = _.entries.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Sorts all entries stably by ascending key order (for canonical cache keys).
    pub fn sortByKey(*_) {
        const n = _.entries.items.len;
        if (n < 2) return;
        let i: usize = 1;
        while (i < n) {
            const cur = _.entries.items[i];
            let j = i;
            while (j > 0 && std.mem.order(u8, _.entries.items[j - 1].key, cur.key) == .gt) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = cur;
            i += 1;
        }
    }

    /// Serializes all entries into an `application/x-www-form-urlencoded` string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (i of 0.._.entries.items.len) {
            if (i > 0) try out.appendByte('&');
            const ek = try formUrlEncode(alloc, _.entries.items[i].key);
            defer { unsafe { alloc.free(ek); } }
            const ev = try formUrlEncode(alloc, _.entries.items[i].value);
            defer { unsafe { alloc.free(ev); } }
            try out.appendSlice(ek);
            try out.appendByte('=');
            try out.appendSlice(ev);
        }
        return try out.toOwnedSlice();
    }

    /// Converts this `FormQuery` into a validated RFC 3986 `Query`.
    pub fn toQuery(alloc: std.mem.Allocator): !Query {
        const s = try _.toString(alloc);
        return Query {
            raw: s,
            owned: s,
            alloc: alloc,
            normalized: true,
        };
    }
}
