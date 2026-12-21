// packages/wezterm-dynamic/src/object.cp
// Object helpers, key lookup, and iterator utilities

import { Value, Object, ObjectEntry, BorrowedKey } from "./value.cp";
const std = @import("std");

pub struct ObjectIter {
    slice: []const ObjectEntry,
    idx: usize,

    static fn init(obj: *const Object): ObjectIter {
        return ObjectIter { slice: obj.entries(), idx: 0 };
    }

    fn next(*_): ObjectEntry? {
        if (_.idx >= _.slice.len) return null;
        const e = _.slice[_.idx];
        _.idx += 1;
        return e;
    }

    fn remaining(): usize {
        if (_.idx >= _.slice.len) return 0;
        return _.slice.len - _.idx;
    }
}

pub fn objectGetByBorrowedKey(obj: *const Object, key: BorrowedKey): Value? {
    return switch (key) {
        BorrowedKey.Str => |s| obj.getByStr(s),
        BorrowedKey.Val => |v| obj.get(v),
    };
}

pub fn objectKeys(alloc: std.mem.Allocator, obj: *const Object): ![]Value {
    let out = try unsafe { alloc.alloc(Value, obj.len()) };
    for (i of 0..obj.entries().len) {
        out[i] = obj.entries()[i].key;
    }
    return out;
}

pub fn objectValues(alloc: std.mem.Allocator, obj: *const Object): ![]Value {
    let out = try unsafe { alloc.alloc(Value, obj.len()) };
    for (i of 0..obj.entries().len) {
        out[i] = obj.entries()[i].value;
    }
    return out;
}

pub fn objectTake(obj: *Object): std.ArrayListUnmanaged(ObjectEntry) {
    const taken = obj.entries_list;
    obj.entries_list = std.ArrayListUnmanaged(ObjectEntry).empty;
    return taken;
}
