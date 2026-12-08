import { stringToPath } from "./string.cp";
const std = @import("std");

pub enum ValueTag {
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    arr_val,
    obj_val,
}

pub struct ObjectEntry {
    key: []const u8,
    value: RemedaValue,
}

pub struct RemedaValue {
    tag: ValueTag,
    bool_v: bool = false,
    int_v: i64 = 0,
    float_v: f64 = 0.0,
    str_v: []const u8 = "",
    arr_v: []const RemedaValue = &.{},
    obj_v: []const ObjectEntry = &.{},

    pub static fn nil(): RemedaValue {
        return RemedaValue{ tag: .null_val };
    }

    pub static fn fromBool(v: bool): RemedaValue {
        return RemedaValue{ tag: .bool_val, bool_v: v };
    }

    pub static fn fromInt(v: i64): RemedaValue {
        return RemedaValue{ tag: .int_val, int_v: v };
    }

    pub static fn fromFloat(v: f64): RemedaValue {
        return RemedaValue{ tag: .float_val, float_v: v };
    }

    pub static fn fromStr(v: []const u8): RemedaValue {
        return RemedaValue{ tag: .str_val, str_v: v };
    }

    pub static fn fromArr(v: []const RemedaValue): RemedaValue {
        return RemedaValue{ tag: .arr_val, arr_v: v };
    }

    pub static fn fromObj(v: []const ObjectEntry): RemedaValue {
        return RemedaValue{ tag: .obj_val, obj_v: v };
    }
}

pub fn keys(alloc: std.mem.Allocator, entries_slice: []const ObjectEntry): ![][]const u8 {
    let out = try alloc.alloc([]const u8, entries_slice.len);
    let i: usize = 0;
    while (i < entries_slice.len) : (i += 1) {
        out[i] = entries_slice[i].key;
    }
    return out;
}

pub fn values(alloc: std.mem.Allocator, entries_slice: []const ObjectEntry): ![]RemedaValue {
    let out = try alloc.alloc(RemedaValue, entries_slice.len);
    let i: usize = 0;
    while (i < entries_slice.len) : (i += 1) {
        out[i] = entries_slice[i].value;
    }
    return out;
}

pub fn entries(alloc: std.mem.Allocator, entries_slice: []const ObjectEntry): ![]ObjectEntry {
    return alloc.dupe(ObjectEntry, entries_slice);
}

pub fn fromEntries(alloc: std.mem.Allocator, pairs: []const ObjectEntry): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (p of pairs) {
        let updated = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, p.key)) {
                out.items[i].value = p.value;
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, p);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn fromKeys(alloc: std.mem.Allocator, key_list: []const []const u8, mapper: fn ([]const u8) RemedaValue): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (k of key_list) {
        let updated = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, k)) {
                out.items[i].value = mapper(k);
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, ObjectEntry{ key: k, value: mapper(k) });
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn prop(obj: []const ObjectEntry, key: []const u8): RemedaValue? {
    for (e of obj) {
        if (std.mem.eql(u8, e.key, key)) return e.value;
    }
    return null;
}

pub fn hasProp(obj: []const ObjectEntry, key: []const u8): bool {
    return prop(obj, key) != null;
}

pub fn objOf(alloc: std.mem.Allocator, key: []const u8, val: RemedaValue): ![]ObjectEntry {
    let out = try alloc.alloc(ObjectEntry, 1);
    out[0] = ObjectEntry{ key: key, value: val };
    return out;
}

pub fn addProp(alloc: std.mem.Allocator, obj: []const ObjectEntry, key: []const u8, val: RemedaValue): ![]ObjectEntry {
    return setProp(alloc, obj, key, val);
}

pub fn setProp(alloc: std.mem.Allocator, obj: []const ObjectEntry, key: []const u8, val: RemedaValue): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    let found = false;
    for (e of obj) {
        if (std.mem.eql(u8, e.key, key)) {
            try out.append(alloc, ObjectEntry{ key: key, value: val });
            found = true;
        } else {
            try out.append(alloc, e);
        }
    }
    if (!found) {
        try out.append(alloc, ObjectEntry{ key: key, value: val });
    }
    return out.toOwnedSlice(alloc);
}

fn sliceContainsStr(list: []const []const u8, target: []const u8): bool {
    for (s of list) {
        if (std.mem.eql(u8, s, target)) return true;
    }
    return false;
}

pub fn pick(alloc: std.mem.Allocator, obj: []const ObjectEntry, keep_keys: []const []const u8): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (e of obj) {
        if (sliceContainsStr(keep_keys, e.key)) {
            try out.append(alloc, e);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn pickBy(alloc: std.mem.Allocator, obj: []const ObjectEntry, pred: fn (RemedaValue, []const u8) bool): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (e of obj) {
        if (pred(e.value, e.key)) {
            try out.append(alloc, e);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn omit(alloc: std.mem.Allocator, obj: []const ObjectEntry, drop_keys: []const []const u8): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (e of obj) {
        if (!sliceContainsStr(drop_keys, e.key)) {
            try out.append(alloc, e);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn omitBy(alloc: std.mem.Allocator, obj: []const ObjectEntry, pred: fn (RemedaValue, []const u8) bool): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (e of obj) {
        if (!pred(e.value, e.key)) {
            try out.append(alloc, e);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn merge(alloc: std.mem.Allocator, dest: []const ObjectEntry, source: []const ObjectEntry): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    try out.appendSlice(alloc, dest);
    for (se of source) {
        let updated = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, se.key)) {
                out.items[i].value = se.value;
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, se);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn mergeAll(alloc: std.mem.Allocator, objects: []const []const ObjectEntry): ![]ObjectEntry {
    let acc = try alloc.alloc(ObjectEntry, 0);
    for (obj of objects) {
        acc = try merge(alloc, acc, obj);
    }
    return acc;
}

pub fn mergeDeep(alloc: std.mem.Allocator, dest: []const ObjectEntry, source: []const ObjectEntry): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    try out.appendSlice(alloc, dest);
    for (se of source) {
        let updated = false;
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            if (std.mem.eql(u8, out.items[i].key, se.key)) {
                if (out.items[i].value.tag == .obj_val && se.value.tag == .obj_val) {
                    const merged_sub = try mergeDeep(alloc, out.items[i].value.obj_v, se.value.obj_v);
                    out.items[i].value = RemedaValue.fromObj(merged_sub);
                } else {
                    out.items[i].value = se.value;
                }
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, se);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn invert(alloc: std.mem.Allocator, obj: []const ObjectEntry): ![]ObjectEntry {
    let out: std.ArrayList(ObjectEntry) = .empty;
    for (e of obj) {
        if (e.value.tag == .str_val) {
            try out.append(alloc, ObjectEntry{
                key: e.value.str_v,
                value: RemedaValue.fromStr(e.key),
            });
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn mapKeys(alloc: std.mem.Allocator, obj: []const ObjectEntry, key_fn: fn (std.mem.Allocator, []const u8) ![]u8): ![]ObjectEntry {
    let out = try alloc.alloc(ObjectEntry, obj.len);
    let i: usize = 0;
    while (i < obj.len) : (i += 1) {
        out[i] = ObjectEntry{
            key: try key_fn(alloc, obj[i].key),
            value: obj[i].value,
        };
    }
    return out;
}

pub fn mapValues(alloc: std.mem.Allocator, obj: []const ObjectEntry, val_fn: fn (RemedaValue, []const u8) RemedaValue): ![]ObjectEntry {
    let out = try alloc.alloc(ObjectEntry, obj.len);
    let i: usize = 0;
    while (i < obj.len) : (i += 1) {
        out[i] = ObjectEntry{
            key: obj[i].key,
            value: val_fn(obj[i].value, obj[i].key),
        };
    }
    return out;
}

pub fn swapProps(alloc: std.mem.Allocator, obj: []const ObjectEntry, k1: []const u8, k2: []const u8): ![]ObjectEntry {
    const v1 = prop(obj, k1);
    const v2 = prop(obj, k2);
    if (v1 == null || v2 == null) return alloc.dupe(ObjectEntry, obj);
    let out = try alloc.dupe(ObjectEntry, obj);
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (std.mem.eql(u8, out[i].key, k1)) {
            out[i].value = v2.?;
        } else if (std.mem.eql(u8, out[i].key, k2)) {
            out[i].value = v1.?;
        }
    }
    return out;
}

pub fn pathOr(alloc: std.mem.Allocator, root: RemedaValue, path: []const u8, default_val: RemedaValue): !RemedaValue {
    const segs = try stringToPath(alloc, path);
    defer alloc.free(segs);
    let cur = root;
    for (seg of segs) {
        if (cur.tag == .obj_val) {
            if (nxt := prop(cur.obj_v, seg)) {
                cur = nxt;
            } else {
                return default_val;
            }
        } else if (cur.tag == .arr_val) {
            const idx = std.fmt.parseInt(usize, seg, 10) catch return default_val;
            if (idx >= cur.arr_v.len) return default_val;
            cur = cur.arr_v[idx];
        } else {
            return default_val;
        }
    }
    return cur;
}

pub fn setPath(alloc: std.mem.Allocator, obj: []const ObjectEntry, segs: []const []const u8, new_val: RemedaValue): ![]ObjectEntry {
    if (segs.len == 0) return alloc.dupe(ObjectEntry, obj);
    if (segs.len == 1) return setProp(alloc, obj, segs[0], new_val);
    const head = segs[0];
    const existing = prop(obj, head);
    const sub_obj: []const ObjectEntry = if (ex := existing) (if (ex.tag == .obj_val) ex.obj_v else &.{}) else &.{};
    const updated_sub = try setPath(alloc, sub_obj, segs[1..], new_val);
    return setProp(alloc, obj, head, RemedaValue.fromObj(updated_sub));
}

pub fn cloneValue(alloc: std.mem.Allocator, v: RemedaValue): !RemedaValue {
    if (v.tag == .arr_val) {
        let arr = try alloc.alloc(RemedaValue, v.arr_v.len);
        let i: usize = 0;
        while (i < v.arr_v.len) : (i += 1) {
            arr[i] = try cloneValue(alloc, v.arr_v[i]);
        }
        return RemedaValue.fromArr(arr);
    }
    if (v.tag == .obj_val) {
        let obj = try alloc.alloc(ObjectEntry, v.obj_v.len);
        let i: usize = 0;
        while (i < v.obj_v.len) : (i += 1) {
            obj[i] = ObjectEntry{
                key: v.obj_v[i].key,
                value: try cloneValue(alloc, v.obj_v[i].value),
            };
        }
        return RemedaValue.fromObj(obj);
    }
    return v;
}

pub fn isStrictEqual(a: RemedaValue, b: RemedaValue): bool {
    if (a.tag != b.tag) return false;
    if (a.tag == .null_val) return true;
    if (a.tag == .bool_val) return a.bool_v == b.bool_v;
    if (a.tag == .int_val) return a.int_v == b.int_v;
    if (a.tag == .float_val) return a.float_v == b.float_v;
    if (a.tag == .str_val) return std.mem.eql(u8, a.str_v, b.str_v);
    if (a.tag == .arr_val) return a.arr_v.ptr == b.arr_v.ptr && a.arr_v.len == b.arr_v.len;
    return a.obj_v.ptr == b.obj_v.ptr && a.obj_v.len == b.obj_v.len;
}

pub fn isShallowEqual(a: RemedaValue, b: RemedaValue): bool {
    if (a.tag != b.tag) return false;
    if (a.tag == .arr_val) {
        if (a.arr_v.len != b.arr_v.len) return false;
        let i: usize = 0;
        while (i < a.arr_v.len) : (i += 1) {
            if (!isStrictEqual(a.arr_v[i], b.arr_v[i])) return false;
        }
        return true;
    }
    if (a.tag == .obj_val) {
        if (a.obj_v.len != b.obj_v.len) return false;
        for (e of a.obj_v) {
            const bv = prop(b.obj_v, e.key) ?? return false;
            if (!isStrictEqual(e.value, bv)) return false;
        }
        return true;
    }
    return isStrictEqual(a, b);
}

pub fn isDeepEqual(a: RemedaValue, b: RemedaValue): bool {
    if (a.tag != b.tag) return false;
    if (a.tag == .arr_val) {
        if (a.arr_v.len != b.arr_v.len) return false;
        let i: usize = 0;
        while (i < a.arr_v.len) : (i += 1) {
            if (!isDeepEqual(a.arr_v[i], b.arr_v[i])) return false;
        }
        return true;
    }
    if (a.tag == .obj_val) {
        if (a.obj_v.len != b.obj_v.len) return false;
        for (e of a.obj_v) {
            const bv = prop(b.obj_v, e.key) ?? return false;
            if (!isDeepEqual(e.value, bv)) return false;
        }
        return true;
    }
    return isStrictEqual(a, b);
}

pub fn hasSubObject(obj: []const ObjectEntry, sub: []const ObjectEntry): bool {
    for (se of sub) {
        const ov = prop(obj, se.key) ?? return false;
        if (!isDeepEqual(ov, se.value)) return false;
    }
    return true;
}

pub fn forEachObj(obj: []const ObjectEntry, f: fn (RemedaValue, []const u8) void) {
    for (e of obj) {
        f(e.value, e.key);
    }
}
