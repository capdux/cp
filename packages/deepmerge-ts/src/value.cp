// deepmerge-ts/src/value.cp — Structured MergeValue DOM, ObjectType classification, key inspection & JSON interop
const std = @import("std");
import { JSON, JsonValue, JsonTag } from "cap:json";
import { bytesEq } from "cap:bin";

pub const DEFAULT_MAX_DEPTH: usize = 512;

pub const MergeError = error{
    MaxDepthExceeded,
    CycleDetected,
    InvalidJson,
    InvalidTarget,
    OutOfMemory,
};

pub enum ObjectType {
    Record,
    Array,
    Set,
    Map,
    Other,
    Not,
}

pub enum MergeAction {
    none,
    default_merge,
    skip,
}

pub enum ValueKind {
    Undefined,
    Null,
    Bool,
    Number,
    String,
    Array,
    Set,
    Map,
    Record,
    Opaque,
}

pub struct RecordEntry {
    key: []u8,
    value: *MergeValue,
}

pub struct MapEntry {
    key: *MergeValue,
    value: *MergeValue,
}

pub struct MergeValue {
    kind: ValueKind,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    str_val: []u8 = &.{},
    arr_val: std.ArrayList(*MergeValue) = .empty,
    record_val: std.ArrayList(RecordEntry) = .empty,
    map_val: std.ArrayList(MapEntry) = .empty,
    opaque_id: u64 = 0,
    action: MergeAction = .none,

    pub static fn makeUndefined(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Undefined };
        return v;
    }

    pub static fn makeNull(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Null };
        return v;
    }

    pub static fn makeBool(alloc: std.mem.Allocator, b: bool): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Bool, bool_val: b };
        return v;
    }

    pub static fn makeNumber(alloc: std.mem.Allocator, n: f64): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Number, num_val: n };
        return v;
    }

    pub static fn makeString(alloc: std.mem.Allocator, s: []const u8): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .String, str_val: try unsafe { alloc.dupe(u8, s) } };
        return v;
    }

    pub static fn makeArray(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Array };
        return v;
    }

    pub static fn makeSet(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Set };
        return v;
    }

    pub static fn makeMap(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Map };
        return v;
    }

    pub static fn makeRecord(alloc: std.mem.Allocator): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Record };
        return v;
    }

    pub static fn makeOpaque(alloc: std.mem.Allocator, id: u64): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Opaque, opaque_id: id };
        return v;
    }

    pub static fn makeAction(alloc: std.mem.Allocator, act: MergeAction): (*MergeValue)! {
        let v = try unsafe { alloc.create(MergeValue) };
        v.* = MergeValue { kind: .Undefined, action: act };
        return v;
    }

    pub fn setProp(*_, alloc: std.mem.Allocator, key: []const u8, val: *MergeValue): void! {
        for (i of 0.._.record_val.items.len) {
            if (bytesEq(_.record_val.items[i].key, key)) {
                _.record_val.items[i].value = val;
                return;
            }
        }
        try _.record_val.append(alloc, RecordEntry {
            key: try unsafe { alloc.dupe(u8, key) },
            value: val,
        });
    }

    pub fn getProp(key: []const u8): (*MergeValue)? {
        for (i of 0.._.record_val.items.len) {
            if (bytesEq(_.record_val.items[i].key, key)) return _.record_val.items[i].value;
        }
        return null;
    }

    pub fn pushElem(*_, alloc: std.mem.Allocator, val: *MergeValue): void! {
        try _.arr_val.append(alloc, val);
    }

    pub fn addSetElem(*_, alloc: std.mem.Allocator, val: *MergeValue): void! {
        for (i of 0.._.arr_val.items.len) {
            if (valuesEqual(_.arr_val.items[i], val)) return;
        }
        try _.arr_val.append(alloc, val);
    }

    pub fn putMapEntry(*_, alloc: std.mem.Allocator, key: *MergeValue, val: *MergeValue): void! {
        for (i of 0.._.map_val.items.len) {
            if (valuesEqual(_.map_val.items[i].key, key)) {
                _.map_val.items[i].value = val;
                return;
            }
        }
        try _.map_val.append(alloc, MapEntry { key: key, value: val });
    }

    pub fn getMapEntry(key: *const MergeValue): (*MergeValue)? {
        for (i of 0.._.map_val.items.len) {
            if (valuesEqual(_.map_val.items[i].key, key)) return _.map_val.items[i].value;
        }
        return null;
    }
}

pub fn getObjectType(val: *const MergeValue): ObjectType {
    switch (val.kind) {
        .Record => return .Record,
        .Array => return .Array,
        .Set => return .Set,
        .Map => return .Map,
        .Opaque => return .Other,
        else => return .Not,
    }
}

pub fn isRecord(val: *const MergeValue): bool {
    return val.kind == .Record;
}

pub fn objectHasProperty(obj: *const MergeValue, key: []const u8): bool {
    if (obj.kind != .Record) return false;
    for (i of 0..obj.record_val.items.len) {
        if (bytesEq(obj.record_val.items[i].key, key)) return true;
    }
    return false;
}

pub fn getKeysOfObject(alloc: std.mem.Allocator, obj: *const MergeValue): [][]const u8! {
    let keys: std.ArrayList([]const u8) = .empty;
    errdefer keys.deinit(alloc);
    if (obj.kind == .Record) {
        for (i of 0..obj.record_val.items.len) {
            try keys.append(alloc, obj.record_val.items[i].key);
        }
    }
    return try keys.toOwnedSlice(alloc);
}

pub fn getKeysOfObjects(alloc: std.mem.Allocator, objects: []const *MergeValue): [][]const u8! {
    let keys: std.ArrayList([]const u8) = .empty;
    errdefer keys.deinit(alloc);
    let seen = std.StringHashMap(void).init(alloc);
    defer seen.deinit();
    for (oi of 0..objects.len) {
        const obj = objects[oi];
        if (obj.kind != .Record) continue;
        for (ki of 0..obj.record_val.items.len) {
            const k = obj.record_val.items[ki].key;
            if (!seen.contains(k)) {
                try seen.put(k, {});
                try keys.append(alloc, k);
            }
        }
    }
    return try keys.toOwnedSlice(alloc);
}

pub fn getKeys(alloc: std.mem.Allocator, objects: []const *MergeValue): [][]const u8! {
    return getKeysOfObjects(alloc, objects);
}

pub fn emptyLike(alloc: std.mem.Allocator, val: *const MergeValue): (*MergeValue)! {
    switch (val.kind) {
        .Array => return MergeValue.makeArray(alloc),
        .Set => return MergeValue.makeSet(alloc),
        .Map => return MergeValue.makeMap(alloc),
        .Record => return MergeValue.makeRecord(alloc),
        else => return cloneValue(alloc, val),
    }
}

pub fn valuesEqual(a: *const MergeValue, b: *const MergeValue): bool {
    if (a == b) return true;
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .Undefined, .Null => return true,
        .Bool => return a.bool_val == b.bool_val,
        .Number => return a.num_val == b.num_val,
        .String => return bytesEq(a.str_val, b.str_val),
        .Opaque => return a.opaque_id == b.opaque_id,
        .Array, .Set => {
            if (a.arr_val.items.len != b.arr_val.items.len) return false;
            for (i of 0..a.arr_val.items.len) {
                if (!valuesEqual(a.arr_val.items[i], b.arr_val.items[i])) return false;
            }
            return true;
        },
        .Record => {
            if (a.record_val.items.len != b.record_val.items.len) return false;
            for (i of 0..a.record_val.items.len) {
                const bv = b.getProp(a.record_val.items[i].key) orelse return false;
                if (!valuesEqual(a.record_val.items[i].value, bv)) return false;
            }
            return true;
        },
        .Map => {
            if (a.map_val.items.len != b.map_val.items.len) return false;
            for (i of 0..a.map_val.items.len) {
                const bv = b.getMapEntry(a.map_val.items[i].key) orelse return false;
                if (!valuesEqual(a.map_val.items[i].value, bv)) return false;
            }
            return true;
        },
    }
}

fn cloneValueRec(alloc: std.mem.Allocator, val: *const MergeValue, seen: *std.AutoHashMap(usize, *MergeValue), depth: usize): (*MergeValue)! {
    if (depth > DEFAULT_MAX_DEPTH) return MergeError.MaxDepthExceeded;
    const ptr_id = unsafe { @intFromPtr(val) };
    if (existing := seen.get(ptr_id)) return existing;
    switch (val.kind) {
        .Undefined => return MergeValue.makeUndefined(alloc),
        .Null => return MergeValue.makeNull(alloc),
        .Bool => return MergeValue.makeBool(alloc, val.bool_val),
        .Number => return MergeValue.makeNumber(alloc, val.num_val),
        .String => return MergeValue.makeString(alloc, val.str_val),
        .Opaque => return MergeValue.makeOpaque(alloc, val.opaque_id),
        .Array => {
            let out = try MergeValue.makeArray(alloc);
            try seen.put(ptr_id, out);
            for (i of 0..val.arr_val.items.len) {
                try out.arr_val.append(alloc, try cloneValueRec(alloc, val.arr_val.items[i], seen, depth + 1));
            }
            return out;
        },
        .Set => {
            let out = try MergeValue.makeSet(alloc);
            try seen.put(ptr_id, out);
            for (i of 0..val.arr_val.items.len) {
                try out.arr_val.append(alloc, try cloneValueRec(alloc, val.arr_val.items[i], seen, depth + 1));
            }
            return out;
        },
        .Record => {
            let out = try MergeValue.makeRecord(alloc);
            try seen.put(ptr_id, out);
            for (i of 0..val.record_val.items.len) {
                const cloned_v = try cloneValueRec(alloc, val.record_val.items[i].value, seen, depth + 1);
                try out.record_val.append(alloc, RecordEntry {
                    key: try unsafe { alloc.dupe(u8, val.record_val.items[i].key) },
                    value: cloned_v,
                });
            }
            return out;
        },
        .Map => {
            let out = try MergeValue.makeMap(alloc);
            try seen.put(ptr_id, out);
            for (i of 0..val.map_val.items.len) {
                const ck = try cloneValueRec(alloc, val.map_val.items[i].key, seen, depth + 1);
                const cv = try cloneValueRec(alloc, val.map_val.items[i].value, seen, depth + 1);
                try out.map_val.append(alloc, MapEntry { key: ck, value: cv });
            }
            return out;
        },
    }
}

pub fn cloneValue(alloc: std.mem.Allocator, val: *const MergeValue): (*MergeValue)! {
    let seen = std.AutoHashMap(usize, *MergeValue).init(alloc);
    defer seen.deinit();
    return cloneValueRec(alloc, val, &seen, 0);
}

fn deinitValueRec(alloc: std.mem.Allocator, val: *MergeValue, freed: *std.AutoHashMap(usize, void)) {
    const ptr_id = unsafe { @intFromPtr(val) };
    if (freed.contains(ptr_id)) return;
    freed.put(ptr_id, {}) catch return;
    switch (val.kind) {
        .String => { if (val.str_val.len > 0) unsafe { alloc.free(val.str_val); } },
        .Array, .Set => {
            for (i of 0..val.arr_val.items.len) deinitValueRec(alloc, val.arr_val.items[i], freed);
            val.arr_val.deinit(alloc);
        },
        .Record => {
            for (i of 0..val.record_val.items.len) {
                unsafe { alloc.free(val.record_val.items[i].key); }
                deinitValueRec(alloc, val.record_val.items[i].value, freed);
            }
            val.record_val.deinit(alloc);
        },
        .Map => {
            for (i of 0..val.map_val.items.len) {
                deinitValueRec(alloc, val.map_val.items[i].key, freed);
                deinitValueRec(alloc, val.map_val.items[i].value, freed);
            }
            val.map_val.deinit(alloc);
        },
        else => {},
    }
    unsafe { alloc.destroy(val); }
}

pub fn deinitValue(alloc: std.mem.Allocator, val: *MergeValue) {
    let freed = std.AutoHashMap(usize, void).init(alloc);
    defer freed.deinit();
    deinitValueRec(alloc, val, &freed);
}

fn fromJsonValueRec(alloc: std.mem.Allocator, jv: JsonValue): (*MergeValue)! {
    switch (jv.tag) {
        JsonTag.Null => return MergeValue.makeNull(alloc),
        JsonTag.Bool => return MergeValue.makeBool(alloc, jv.bool_val),
        JsonTag.Number => return MergeValue.makeNumber(alloc, jv.num_val),
        JsonTag.String => return MergeValue.makeString(alloc, jv.str_val),
        JsonTag.Array => {
            let arr = try MergeValue.makeArray(alloc);
            for (i of 0..jv.arr_val.len) {
                try arr.arr_val.append(alloc, try fromJsonValueRec(alloc, jv.arr_val[i]));
            }
            return arr;
        },
        JsonTag.Object => {
            let rec = try MergeValue.makeRecord(alloc);
            for (i of 0..jv.obj_val.len) {
                const child = try fromJsonValueRec(alloc, jv.obj_val[i].value);
                try rec.record_val.append(alloc, RecordEntry {
                    key: try unsafe { alloc.dupe(u8, jv.obj_val[i].key) },
                    value: child,
                });
            }
            return rec;
        },
    }
}

pub fn fromJsonString(alloc: std.mem.Allocator, src: []const u8): (*MergeValue)! {
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const parsed = JSON.parse(arena.allocator(), src) catch return MergeError.InvalidJson;
    return fromJsonValueRec(alloc, parsed);
}

fn writeJsonStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void! {
    try out.append(alloc, '"');
    for (i of 0..s.len) {
        switch (s[i]) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, s[i]),
        }
    }
    try out.append(alloc, '"');
}

fn toJsonRec(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: *const MergeValue, depth: usize): void! {
    if (depth > DEFAULT_MAX_DEPTH) return MergeError.MaxDepthExceeded;
    let num_buf: [64]u8 = undefined;
    switch (val.kind) {
        .Undefined, .Null => try out.appendSlice(alloc, "null"),
        .Bool => try out.appendSlice(alloc, if (val.bool_val) "true" else "false"),
        .Number => {
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{val.num_val}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .String => try writeJsonStr(alloc, out, val.str_val),
        .Opaque => {
            const s = std.fmt.bufPrint(&num_buf, "\"<Opaque:{d}>\"", .{val.opaque_id}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .Array, .Set => {
            try out.append(alloc, '[');
            for (i of 0..val.arr_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try toJsonRec(alloc, out, val.arr_val.items[i], depth + 1);
            }
            try out.append(alloc, ']');
        },
        .Record => {
            try out.append(alloc, '{');
            for (i of 0..val.record_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try writeJsonStr(alloc, out, val.record_val.items[i].key);
                try out.append(alloc, ':');
                try toJsonRec(alloc, out, val.record_val.items[i].value, depth + 1);
            }
            try out.append(alloc, '}');
        },
        .Map => {
            try out.append(alloc, '[');
            for (i of 0..val.map_val.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try out.append(alloc, '[');
                try toJsonRec(alloc, out, val.map_val.items[i].key, depth + 1);
                try out.append(alloc, ',');
                try toJsonRec(alloc, out, val.map_val.items[i].value, depth + 1);
                try out.append(alloc, ']');
            }
            try out.append(alloc, ']');
        },
    }
}

pub fn toJsonString(alloc: std.mem.Allocator, val: *const MergeValue): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try toJsonRec(alloc, &out, val, 0);
    return try out.toOwnedSlice(alloc);
}
