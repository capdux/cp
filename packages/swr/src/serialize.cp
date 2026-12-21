const std = @import("std");

pub const ObjectField = struct {
    pub key: []const u8,
    pub value: HashValue,
};

pub const HashValue = union(enum) {
    null_val: void,
    undefined_val: void,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    string_val: []const u8,
    date_ms: i64,
    array_val: []const HashValue,
    object_val: []const ObjectField,

    pub static fn nullVal(): HashValue {
        return .null_val;
    }

    pub static fn str(s: []const u8): HashValue {
        return HashValue{ string_val: s };
    }

    pub static fn int(v: i64): HashValue {
        return HashValue{ int_val: v };
    }

    pub static fn flt(v: f64): HashValue {
        return HashValue{ float_val: v };
    }

    pub static fn boolean(b: bool): HashValue {
        return HashValue{ bool_val: b };
    }

    pub static fn arr(items: []const HashValue): HashValue {
        return HashValue{ array_val: items };
    }

    pub static fn obj(fields: []const ObjectField): HashValue {
        return HashValue{ object_val: fields };
    }
};

fn appendJsonQuoted(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, c),
        }
    }
    try out.append(alloc, '"');
}

fn stableHashInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: HashValue): !void {
    switch (val) {
        .null_val => try out.appendSlice(alloc, "null"),
        .undefined_val => try out.appendSlice(alloc, "undefined"),
        .bool_val => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .int_val => |n| {
            let numBuf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&numBuf, "{d}", .{n}) catch "0";
            try out.appendSlice(alloc, s);
        },
        .float_val => |f| {
            let numBuf: [64]u8 = undefined;
            const s = std.fmt.bufPrint(&numBuf, "{d}", .{f}) catch "0";
            try out.appendSlice(alloc, s);
        },
        .string_val => |s| try appendJsonQuoted(alloc, out, s),
        .date_ms => |ms| {
            let numBuf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&numBuf, "date:{d}", .{ms}) catch "date:0";
            try out.appendSlice(alloc, s);
        },
        .array_val => |items| {
            try out.append(alloc, '@');
            for (item of items) {
                try stableHashInto(alloc, out, item);
                try out.append(alloc, ',');
            }
        },
        .object_val => |fields| {
            try out.append(alloc, '#');
            let sorted = try unsafe { alloc.alloc(usize, fields.len) };
            defer { unsafe { alloc.free(sorted); } }
            let idx: usize = 0;
            while (idx < fields.len) : (idx += 1) {
                sorted[idx] = idx;
            }
            // Sort keys ascending, then iterate in reverse (matching JS keys.sort() + while (keys.pop()))
            let i: usize = 1;
            while (i < sorted.len) : (i += 1) {
                const cur = sorted[i];
                let j = i;
                while (j > 0 && std.mem.order(u8, fields[sorted[j - 1]].key, fields[cur].key) == .gt) : (j -= 1) {
                    sorted[j] = sorted[j - 1];
                }
                sorted[j] = cur;
            }
            let rev = sorted.len;
            while (rev > 0) {
                rev -= 1;
                const f = fields[sorted[rev]];
                const isUndef = switch (f.value) {
                    .undefined_val => true,
                    else => false,
                };
                if (!isUndef) {
                    try out.appendSlice(alloc, f.key);
                    try out.append(alloc, ':');
                    try stableHashInto(alloc, out, f.value);
                    try out.append(alloc, ',');
                }
            }
        },
    }
}

pub fn stableHash(alloc: std.mem.Allocator, val: HashValue): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try stableHashInto(alloc, &out, val);
    return try out.toOwnedSlice(alloc);
}

pub const SerializedKey = struct {
    pub key: []u8,
    pub isEmpty: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
    }
};

pub fn serializeKey(alloc: std.mem.Allocator, val: HashValue): !SerializedKey {
    switch (val) {
        .null_val, .undefined_val => {
            return SerializedKey{ key: try unsafe { alloc.dupe(u8, "") }, isEmpty: true };
        },
        .bool_val => |b| {
            if (!b) return SerializedKey{ key: try unsafe { alloc.dupe(u8, "") }, isEmpty: true };
            return SerializedKey{ key: try unsafe { alloc.dupe(u8, "true") }, isEmpty: false };
        },
        .string_val => |s| {
            return SerializedKey{ key: try unsafe { alloc.dupe(u8, s) }, isEmpty: s.len == 0 };
        },
        .array_val => |items| {
            if (items.len == 0) {
                return SerializedKey{ key: try unsafe { alloc.dupe(u8, "") }, isEmpty: true };
            }
            const h = try stableHash(alloc, val);
            return SerializedKey{ key: h, isEmpty: h.len == 0 };
        },
        else => {
            const h = try stableHash(alloc, val);
            return SerializedKey{ key: h, isEmpty: h.len == 0 };
        },
    }
}

pub fn serializeStringPair(alloc: std.mem.Allocator, url: []const u8, token: []const u8): !SerializedKey {
    const items: [2]HashValue = [HashValue.str(url), HashValue.str(token)];
    return serializeKey(alloc, HashValue.arr(&items));
}
