// packages/wezterm-dynamic/src/value.cp
// Core Value, Array, Object, OrderedFloat, and BorrowedKey types

const std = @import("std");

/// Total-ordered f64 wrapper matching ordered_float::OrderedFloat<f64>.
pub struct OrderedFloat {
    val: f64,

    static fn init(v: f64): OrderedFloat {
        return OrderedFloat { val: v };
    }

    fn intoInner(): f64 {
        return _.val;
    }

    fn isNan(): bool {
        return std.math.isNan(_.val);
    }

    fn cmp(other: OrderedFloat): i32 {
        const a_nan = std.math.isNan(_.val);
        const b_nan = std.math.isNan(other.val);
        if (a_nan && b_nan) return 0;
        if (a_nan) return 1;
        if (b_nan) return -1;
        if (_.val < other.val) return -1;
        if (_.val > other.val) return 1;
        return 0;
    }

    fn eql(other: OrderedFloat): bool {
        return _.cmp(other) == 0;
    }
}

/// Key-value entry stored in sorted order inside Object / Map.
pub struct ObjectEntry {
    key: Value,
    value: Value,
}

/// Borrowed lookup key for Object queries without allocating.
pub enum BorrowedKey {
    Str: []const u8,
    Val: *const Value,
}

/// Dynamic array of Values.
pub struct Array {
    items_list: std.ArrayListUnmanaged(Value),

    static fn init(): Array {
        return Array { items_list: std.ArrayListUnmanaged(Value).empty };
    }

    fn len(): usize {
        return _.items_list.items.len;
    }

    fn isEmpty(): bool {
        return _.items_list.items.len == 0;
    }

    fn items(): []const Value {
        return _.items_list.items;
    }

    fn itemsMut(*_): []Value {
        return _.items_list.items;
    }

    fn get(index: usize): Value? {
        if (index >= _.items_list.items.len) return null;
        return _.items_list.items[index];
    }

    fn push(*_, alloc: std.mem.Allocator, val: Value): !void {
        try _.items_list.append(alloc, val);
    }

    fn pop(*_): Value? {
        if (_.items_list.items.len == 0) return null;
        return _.items_list.pop();
    }

    fn clone(alloc: std.mem.Allocator): !Array {
        let out = Array.init();
        errdefer out.deinit(alloc);
        try out.items_list.ensureTotalCapacity(alloc, _.items_list.items.len);
        for (item of _.items_list.items) {
            const c = try item.clone(alloc);
            out.items_list.appendAssumeCapacity(c);
        }
        return out;
    }

    fn cmp(other: Array): i32 {
        const min_len = @min(_.items_list.items.len, other.items_list.items.len);
        for (i of 0..min_len) {
            const c = _.items_list.items[i].cmp(other.items_list.items[i]);
            if (c != 0) return c;
        }
        if (_.items_list.items.len < other.items_list.items.len) return -1;
        if (_.items_list.items.len > other.items_list.items.len) return 1;
        return 0;
    }

    fn eql(other: Array): bool {
        return _.cmp(other) == 0;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items_list.items.len) {
            _.items_list.items[i].deinit(alloc);
        }
        _.items_list.deinit(alloc);
    }
}

/// Ordered key-value map matching BTreeMap<Value, Value>.
pub struct Object {
    entries_list: std.ArrayListUnmanaged(ObjectEntry),

    static fn init(): Object {
        return Object { entries_list: std.ArrayListUnmanaged(ObjectEntry).empty };
    }

    fn len(): usize {
        return _.entries_list.items.len;
    }

    fn isEmpty(): bool {
        return _.entries_list.items.len == 0;
    }

    fn entries(): []const ObjectEntry {
        return _.entries_list.items;
    }

    fn findIndex(key: *const Value): usize? {
        let lo: usize = 0;
        let hi: usize = _.entries_list.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const c = _.entries_list.items[mid].key.cmp(key.*);
            if (c == 0) return mid;
            if (c < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn lowerBound(key: *const Value): usize {
        let lo: usize = 0;
        let hi: usize = _.entries_list.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries_list.items[mid].key.cmp(key.*) < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    fn insert(*_, alloc: std.mem.Allocator, key: Value, val: Value): !Value? {
        const idx = _.lowerBound(&key);
        if (idx < _.entries_list.items.len && _.entries_list.items[idx].key.cmp(key) == 0) {
            const old = _.entries_list.items[idx].value;
            let k_drop = key;
            k_drop.deinit(alloc);
            _.entries_list.items[idx].value = val;
            return old;
        }
        try _.entries_list.insert(alloc, idx, ObjectEntry { key: key, value: val });
        return null;
    }

    fn insertStr(*_, alloc: std.mem.Allocator, key_str: []const u8, val: Value): !Value? {
        const k = try Value.fromStr(alloc, key_str);
        return _.insert(alloc, k, val);
    }

    fn get(key: *const Value): Value? {
        if (idx := _.findIndex(key)) {
            return _.entries_list.items[idx].value;
        }
        return null;
    }

    fn getByStr(key_str: []const u8): Value? {
        const probe = Value { String: key_str };
        return _.get(&probe);
    }

    fn containsKey(key: *const Value): bool {
        return _.findIndex(key) != null;
    }

    fn containsStr(key_str: []const u8): bool {
        return _.getByStr(key_str) != null;
    }

    fn remove(*_, alloc: std.mem.Allocator, key: *const Value): Value? {
        if (idx := _.findIndex(key)) {
            let entry = _.entries_list.orderedRemove(idx);
            entry.key.deinit(alloc);
            return entry.value;
        }
        return null;
    }

    fn removeByStr(*_, alloc: std.mem.Allocator, key_str: []const u8): Value? {
        const probe = Value { String: key_str };
        return _.remove(alloc, &probe);
    }

    fn clone(alloc: std.mem.Allocator): !Object {
        let out = Object.init();
        errdefer out.deinit(alloc);
        try out.entries_list.ensureTotalCapacity(alloc, _.entries_list.items.len);
        for (e of _.entries_list.items) {
            const kc = try e.key.clone(alloc);
            const vc = try e.value.clone(alloc);
            out.entries_list.appendAssumeCapacity(ObjectEntry { key: kc, value: vc });
        }
        return out;
    }

    fn cmp(other: Object): i32 {
        const min_len = @min(_.entries_list.items.len, other.entries_list.items.len);
        for (i of 0..min_len) {
            const kc = _.entries_list.items[i].key.cmp(other.entries_list.items[i].key);
            if (kc != 0) return kc;
            const vc = _.entries_list.items[i].value.cmp(other.entries_list.items[i].value);
            if (vc != 0) return vc;
        }
        if (_.entries_list.items.len < other.entries_list.items.len) return -1;
        if (_.entries_list.items.len > other.entries_list.items.len) return 1;
        return 0;
    }

    fn eql(other: Object): bool {
        return _.cmp(other) == 0;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries_list.items.len) {
            _.entries_list.items[i].key.deinit(alloc);
            _.entries_list.items[i].value.deinit(alloc);
        }
        _.entries_list.deinit(alloc);
    }
}

/// Dynamic value convertible to/from Lua, JSON, and TOML types.
pub enum Value {
    Null,
    Bool: bool,
    String: []const u8,
    Array: Array,
    Object: Object,
    U64: u64,
    I64: i64,
    F64: OrderedFloat,

    static fn defaultVal(): Value {
        return Value.Null;
    }

    static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !Value {
        const dup = try unsafe { alloc.dupe(u8, s) };
        return Value { String: dup };
    }

    static fn fromF64(f: f64): Value {
        return Value { F64: OrderedFloat.init(f) };
    }

    fn variantTag(): u8 {
        return switch (_) {
            Value.Null => 0,
            Value.Bool => 1,
            Value.String => 2,
            Value.Array => 3,
            Value.Object => 4,
            Value.U64 => 5,
            Value.I64 => 6,
            Value.F64 => 7,
        };
    }

    fn variantName(): string {
        return switch (_) {
            Value.Null => "Null",
            Value.Bool => "Bool",
            Value.String => "String",
            Value.Array => "Array",
            Value.Object => "Object",
            Value.U64 => "U64",
            Value.I64 => "I64",
            Value.F64 => "F64",
        };
    }

    fn coerceUnsigned(): u64? {
        return switch (_) {
            Value.U64 => |u| u,
            Value.I64 => |i| if (i >= 0) @as(u64, @intCast(i)) else null,
            Value.F64 => |flt| blk: {
                const f = flt.val;
                if (!std.math.isNan(f) && !std.math.isInf(f) && @trunc(f) == f && f >= 0.0 && f <= 18446744073709549568.0) {
                    break :blk @as(u64, @intFromFloat(f));
                }
                break :blk null;
            },
            else => null,
        };
    }

    fn coerceSigned(): i64? {
        return switch (_) {
            Value.I64 => |i| i,
            Value.U64 => |u| if (u <= @as(u64, std.math.maxInt(i64))) @as(i64, @intCast(u)) else null,
            Value.F64 => |flt| blk: {
                const f = flt.val;
                if (!std.math.isNan(f) && !std.math.isInf(f) && @trunc(f) == f && f >= -9223372036854775808.0 && f <= 9223372036854774784.0) {
                    break :blk @as(i64, @intFromFloat(f));
                }
                break :blk null;
            },
            else => null,
        };
    }

    fn coerceFloat(): f64? {
        return switch (_) {
            Value.I64 => |i| @as(f64, @floatFromInt(i)),
            Value.U64 => |u| @as(f64, @floatFromInt(u)),
            Value.F64 => |flt| flt.val,
            else => null,
        };
    }

    fn cmp(other: Value): i32 {
        const ta = _.variantTag();
        const tb = other.variantTag();
        if (ta < tb) return -1;
        if (ta > tb) return 1;
        return switch (_) {
            Value.Null => 0,
            Value.Bool => |a| blk: {
                const b = other.Bool;
                if (a == b) break :blk 0;
                break :blk if (!a && b) @as(i32, -1) else @as(i32, 1);
            },
            Value.String => |a| blk: {
                const b = other.String;
                const ord = std.mem.order(u8, a, b);
                break :blk switch (ord) {
                    .lt => -1,
                    .eq => 0,
                    .gt => 1,
                };
            },
            Value.Array => |a| a.cmp(other.Array),
            Value.Object => |a| a.cmp(other.Object),
            Value.U64 => |a| blk: {
                const b = other.U64;
                if (a < b) break :blk -1;
                if (a > b) break :blk 1;
                break :blk 0;
            },
            Value.I64 => |a| blk: {
                const b = other.I64;
                if (a < b) break :blk -1;
                if (a > b) break :blk 1;
                break :blk 0;
            },
            Value.F64 => |a| a.cmp(other.F64),
        };
    }

    fn eql(other: Value): bool {
        return _.cmp(other) == 0;
    }

    fn clone(alloc: std.mem.Allocator): !Value {
        return switch (_) {
            Value.Null => Value.Null,
            Value.Bool => |b| Value { Bool: b },
            Value.String => |s| Value.fromStr(alloc, s),
            Value.Array => |a| Value { Array: try a.clone(alloc) },
            Value.Object => |o| Value { Object: try o.clone(alloc) },
            Value.U64 => |u| Value { U64: u },
            Value.I64 => |i| Value { I64: i },
            Value.F64 => |f| Value { F64: f },
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            Value.String => |s| { unsafe { alloc.free(s); } },
            Value.Array => |*a| { a.deinit(alloc); },
            Value.Object => |*o| { o.deinit(alloc); },
            else => {},
        }
        _.* = Value.Null;
    }

    fn debugFormat(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(alloc);
        try _.writeDebug(alloc, &buf);
        return buf.toOwnedSlice(alloc);
    }

    fn writeDebug(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_) {
            Value.Null => try out.appendSlice(alloc, "nil"),
            Value.Bool => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
            Value.String => |s| {
                try out.append(alloc, '"');
                for (ch of s) {
                    if (ch == '"' || ch == '\\') {
                        try out.append(alloc, '\\');
                        try out.append(alloc, ch);
                    } else if (ch == '\n') {
                        try out.appendSlice(alloc, "\\n");
                    } else {
                        try out.append(alloc, ch);
                    }
                }
                try out.append(alloc, '"');
            },
            Value.U64 => |u| {
                let tmp: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{u}) catch "";
                try out.appendSlice(alloc, s);
            },
            Value.I64 => |i| {
                let tmp: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{i}) catch "";
                try out.appendSlice(alloc, s);
            },
            Value.F64 => |f| {
                let tmp: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{f.val}) catch "";
                try out.appendSlice(alloc, s);
            },
            Value.Array => |a| {
                try out.append(alloc, '[');
                for (i of 0..a.items_list.items.len) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try a.items_list.items[i].writeDebug(alloc, out);
                }
                try out.append(alloc, ']');
            },
            Value.Object => |o| {
                try out.append(alloc, '{');
                for (i of 0..o.entries_list.items.len) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try o.entries_list.items[i].key.writeDebug(alloc, out);
                    try out.appendSlice(alloc, ": ");
                    try o.entries_list.items[i].value.writeDebug(alloc, out);
                }
                try out.append(alloc, '}');
            },
        }
    }
}
