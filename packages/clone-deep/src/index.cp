// Source: npm/clone-deep@4.0.1 (https://github.com/jonschlinkert/clone-deep, MIT) | Upstream LOC: 49 -> CP LOC: 54 (110.2%)
const std = @import("std");
import { JsonField, JsonValue } from "cap:json";
import { shallowClone, cloneBuffer } from "../../shallow-clone/src/index.cp";

pub type InstanceCloneFn = *const fn (std.mem.Allocator, JsonValue): anyerror!JsonValue;

pub fn cloneDeep(alloc: std.mem.Allocator, val: JsonValue): !JsonValue {
    return try cloneDeepWith(alloc, val, null);
}

pub fn cloneDeepWith(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue {
    return switch (val.tag) {
        .Object => try cloneObjectDeep(alloc, val, instance_clone),
        .Array => try cloneArrayDeep(alloc, val, instance_clone),
        .String => JsonValue { tag: .String, str_val: try cloneBuffer(alloc, val.str_val) },
        else => try shallowClone(alloc, val),
    };
}

pub fn cloneObjectDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue {
    if (cb := instance_clone) return try cb(alloc, val);
    let out = try unsafe { alloc.alloc(JsonField, val.obj_val.len) };
    for (i of 0..val.obj_val.len) {
        out[i] = JsonField {
            key: try unsafe { alloc.dupe(u8, val.obj_val[i].key) },
            value: try cloneDeepWith(alloc, val.obj_val[i].value, instance_clone),
        };
    }
    return JsonValue { tag: .Object, obj_val: out };
}

pub fn cloneArrayDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue {
    let out = try unsafe { alloc.alloc(JsonValue, val.arr_val.len) };
    for (i of 0..val.arr_val.len) {
        out[i] = try cloneDeepWith(alloc, val.arr_val[i], instance_clone);
    }
    return JsonValue { tag: .Array, arr_val: out };
}

pub fn freeDeepClone(alloc: std.mem.Allocator, val: JsonValue) {
    switch (val.tag) {
        .String => unsafe { alloc.free(val.str_val) },
        .Array => {
            for (item of val.arr_val) freeDeepClone(alloc, item);
            unsafe { alloc.free(val.arr_val); }
        },
        .Object => {
            for (f of val.obj_val) { unsafe { alloc.free(f.key); } freeDeepClone(alloc, f.value); }
            unsafe { alloc.free(val.obj_val); }
        },
        else => {},
    }
}
