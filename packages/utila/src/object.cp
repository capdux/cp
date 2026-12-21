// Object utility helpers ported from utila/lib/object.js
const std = @import("std");
import { JsonValue, JsonField } from "cap:json";
import { isBareObject, isInstance, typeOf, clone } from "./common";

pub const KeyPredicate = *const fn ([]const u8) bool;

pub enum GroupMatcherKind {
    Exact,
    Prefix,
    Predicate,
}

pub struct GroupMatcher {
    kind: GroupMatcherKind = .Exact,
    pattern: []const u8 = "",
    predicate: KeyPredicate? = null,

    pub fn matches(key: []const u8): bool {
        if (_.kind == .Exact) return std.mem.eql(u8, key, _.pattern);
        if (_.kind == .Prefix) return std.mem.startsWith(u8, key, _.pattern);
        if (pred := _.predicate) {
            return pred(key);
        }
        return false;
    }
}

pub struct GroupRule {
    name: []const u8 = "",
    matchers: []const GroupMatcher = [],
}

pub fn emptyObject(alloc: std.mem.Allocator): !JsonValue {
    const empty_fields = try unsafe { alloc.alloc(JsonField, 0) };
    return JsonValue { tag: .Object, obj_val: empty_fields };
}

pub fn empty(obj: *JsonValue) {
    if (obj.tag != .Object) return;
    obj.obj_val = [];
}

pub fn fastEmpty(obj: *JsonValue) {
    empty(obj);
}

pub fn overrideOnto(alloc: std.mem.Allocator, base: *JsonValue, new_values: JsonValue): anyerror!void {
    if (!isBareObject(base.*) || !isBareObject(new_values)) return;
    for (i of 0..base.obj_val.len) {
        const key = base.obj_val[i].key;
        const nv = new_values.get(key) ?? continue;
        if (nv.tag != .Object || isInstance(nv)) {
            base.obj_val[i].value = try clone(alloc, nv);
        } else {
            if (base.obj_val[i].value.tag != .Object || isInstance(base.obj_val[i].value)) {
                base.obj_val[i].value = try clone(alloc, nv);
            } else {
                try overrideOnto(alloc, &base.obj_val[i].value, nv);
            }
        }
    }
}

pub fn override(alloc: std.mem.Allocator, base: JsonValue, new_values: JsonValue): anyerror!JsonValue {
    let cloned = try clone(alloc, base);
    try overrideOnto(alloc, &cloned, new_values);
    return cloned;
}

pub fn appendOnto(alloc: std.mem.Allocator, base: *JsonValue, to_append: JsonValue): anyerror!void {
    if (!isBareObject(base.*) || !isBareObject(to_append)) return;
    let out: std.ArrayList(JsonField) = .empty;
    try out.appendSlice(alloc, base.obj_val);
    for (field of to_append.obj_val) {
        let found_idx: usize? = null;
        for (i of 0..out.items.len) {
            if (std.mem.eql(u8, out.items[i].key, field.key)) {
                found_idx = i;
                break;
            }
        }
        if (idx := found_idx) {
            if (field.value.tag != .Object || isInstance(field.value)) {
                out.items[idx].value = try clone(alloc, field.value);
            } else if (out.items[idx].value.tag != .Object || isInstance(out.items[idx].value)) {
                out.items[idx].value = try clone(alloc, field.value);
            } else {
                try appendOnto(alloc, &out.items[idx].value, field.value);
            }
        } else {
            try out.append(alloc, JsonField {
                key: try unsafe { alloc.dupe(u8, field.key) },
                value: try clone(alloc, field.value),
            });
        }
    }
    base.obj_val = try out.toOwnedSlice(alloc);
}

pub fn append(alloc: std.mem.Allocator, base: JsonValue, to_append: JsonValue): anyerror!JsonValue {
    let cloned = try clone(alloc, base);
    try appendOnto(alloc, &cloned, to_append);
    return cloned;
}

pub fn groupProps(alloc: std.mem.Allocator, obj: JsonValue, rules: []const GroupRule): !JsonValue {
    let buckets = try unsafe { alloc.alloc(std.ArrayList(JsonField), rules.len) };
    for (i of 0..rules.len) {
        buckets[i] = .empty;
    }
    let rest: std.ArrayList(JsonField) = .empty;
    if (fields := obj.asObject()) {
        for (field of fields) {
            let matched = false;
            for (r_idx of 0..rules.len) {
                for (m of rules[r_idx].matchers) {
                    if (m.matches(field.key)) {
                        try buckets[r_idx].append(alloc, field);
                        matched = true;
                        break;
                    }
                }
                if (matched) break;
            }
            if (!matched) {
                try rest.append(alloc, field);
            }
        }
    }
    let out_fields = try unsafe { alloc.alloc(JsonField, rules.len + 1) };
    for (i of 0..rules.len) {
        out_fields[i] = JsonField {
            key: rules[i].name,
            value: JsonValue { tag: .Object, obj_val: try buckets[i].toOwnedSlice(alloc) },
        };
    }
    out_fields[rules.len] = JsonField {
        key: "rest",
        value: JsonValue { tag: .Object, obj_val: try rest.toOwnedSlice(alloc) },
    };
    return JsonValue { tag: .Object, obj_val: out_fields };
}
