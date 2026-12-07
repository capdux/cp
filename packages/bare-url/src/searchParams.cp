// WHATWG URLSearchParams implementation for bare-url (npm/bare-url@2.7.0)
const std = @import("std");
import { hexCharUpper, hexVal, isAlnum } from "cap:ascii";
import { URLSearchParams as CapSearchParams } from "cap:url";

pub struct SearchParamEntry {
    pub name: []u8,
    pub value: []u8,
}

pub struct SearchParamInput {
    pub name: []const u8,
    pub value: []const u8,
}

fn isFormSafeByte(c: u8): bool {
    if (isAlnum(c)) return true;
    return c == '*' || c == '-' || c == '.' || c == '_';
}

pub fn encodeFormComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        if (c == ' ') {
            try out.append(allocator, '+');
        } else if (isFormSafeByte(c)) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hexCharUpper((c >> 4) & 0x0F));
            try out.append(allocator, hexCharUpper(c & 0x0F));
        }
    }
    return out.toOwnedSlice(allocator);
}

pub fn decodeFormComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '+') {
            try out.append(allocator, ' ');
            i += 1;
        } else if (c == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try out.append(allocator, (hi.? << 4) | lo.?);
                i += 3;
            } else {
                try out.append(allocator, c);
                i += 1;
            }
        } else {
            try out.append(allocator, c);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

pub struct BareURLSearchParams {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(SearchParamEntry) = .empty,

    pub static fn init(allocator: std.mem.Allocator): BareURLSearchParams {
        return BareURLSearchParams {
            allocator: allocator,
            entries: .empty,
        };
    }

    pub static fn parse(allocator: std.mem.Allocator, query_str: []const u8): !BareURLSearchParams {
        let params = BareURLSearchParams.init(allocator);
        errdefer params.deinit();
        try params.parseInto(query_str);
        return params;
    }

    pub static fn fromPairs(allocator: std.mem.Allocator, pairs: []const SearchParamInput): !BareURLSearchParams {
        let params = BareURLSearchParams.init(allocator);
        errdefer params.deinit();
        for (p of pairs) {
            try params.append(p.name, p.value);
        }
        return params;
    }

    pub fn parseInto(*_, query_str: []const u8): !void {
        _.clear();
        if (query_str.len == 0) return;
        const trimmed = if (query_str[0] == '?') query_str[1..] else query_str;
        if (trimmed.len == 0) return;

        let cap_sp = CapSearchParams.parse(trimmed, _.allocator);
        defer cap_sp.deinit();

        for (i of 0..cap_sp.count()) {
            const raw = cap_sp.getEntry(i);
            const dec_k = try decodeFormComponent(_.allocator, raw.key);
            errdefer _.allocator.free(dec_k);
            const dec_v = try decodeFormComponent(_.allocator, raw.value);
            errdefer _.allocator.free(dec_v);
            try _.entries.append(_.allocator, SearchParamEntry {
                name: dec_k,
                value: dec_v,
            });
        }
    }

    pub fn size(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        const k = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(k);
        const v = try _.allocator.dupe(u8, value);
        errdefer _.allocator.free(v);
        try _.entries.append(_.allocator, SearchParamEntry { name: k, value: v });
    }

    pub fn delete(*_, name: []const u8) {
        let write_idx: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.allocator.free(_.entries.items[i].name);
                _.allocator.free(_.entries.items[i].value);
            } else {
                _.entries.items[write_idx] = _.entries.items[i];
                write_idx += 1;
            }
        }
        _.entries.items.len = write_idx;
    }

    pub fn deleteValue(*_, name: []const u8, value: []const u8) {
        let write_idx: usize = 0;
        for (i of 0.._.entries.items.len) {
            const match_k = std.mem.eql(u8, _.entries.items[i].name, name);
            const match_v = std.mem.eql(u8, _.entries.items[i].value, value);
            if (match_k && match_v) {
                _.allocator.free(_.entries.items[i].name);
                _.allocator.free(_.entries.items[i].value);
            } else {
                _.entries.items[write_idx] = _.entries.items[i];
                write_idx += 1;
            }
        }
        _.entries.items.len = write_idx;
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) return e.value;
        }
        return null;
    }

    pub fn getAll(allocator: std.mem.Allocator, name: []const u8): ![][]const u8 {
        let res: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer res.deinit(allocator);
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) {
                try res.append(allocator, e.value);
            }
        }
        return res.toOwnedSlice(allocator);
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn hasValue(name: []const u8, value: []const u8): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name) && std.mem.eql(u8, e.value, value)) {
                return true;
            }
        }
        return false;
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        let found = false;
        let write_idx: usize = 0;
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                if (!found) {
                    const new_val = try _.allocator.dupe(u8, value);
                    _.allocator.free(_.entries.items[i].value);
                    _.entries.items[i].value = new_val;
                    _.entries.items[write_idx] = _.entries.items[i];
                    write_idx += 1;
                    found = true;
                } else {
                    _.allocator.free(_.entries.items[i].name);
                    _.allocator.free(_.entries.items[i].value);
                }
            } else {
                _.entries.items[write_idx] = _.entries.items[i];
                write_idx += 1;
            }
        }
        _.entries.items.len = write_idx;
        if (!found) {
            try _.append(name, value);
        }
    }

    pub fn sort(*_) {
        // Stable insertion sort by UTF-8 / code-unit lexicographical order of entry name
        let items = _.entries.items;
        if (items.len < 2) return;
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key_item = items[i];
            let j: usize = i;
            while (j > 0 && std.mem.order(u8, items[j - 1].name, key_item.name) == .gt) {
                items[j] = items[j - 1];
                j -= 1;
            }
            items[j] = key_item;
        }
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        for (i of 0.._.entries.items.len) {
            if (i > 0) try out.append(allocator, '&');
            const ek = try encodeFormComponent(allocator, _.entries.items[i].name);
            defer allocator.free(ek);
            const ev = try encodeFormComponent(allocator, _.entries.items[i].value);
            defer allocator.free(ev);
            try out.appendSlice(allocator, ek);
            try out.append(allocator, '=');
            try out.appendSlice(allocator, ev);
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn clear(*_) {
        for (e of _.entries.items) {
            _.allocator.free(e.name);
            _.allocator.free(e.value);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit(_.allocator);
    }
}
