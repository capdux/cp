// packages/wezterm-dynamic/src/array.cp
// Array helpers and iterator utilities

import { Value, Array } from "./value.cp";
const std = @import("std");

pub struct ArrayIter {
    slice: []const Value,
    idx: usize,

    static fn init(arr: *const Array): ArrayIter {
        return ArrayIter { slice: arr.items(), idx: 0 };
    }

    fn next(*_): Value? {
        if (_.idx >= _.slice.len) return null;
        const v = _.slice[_.idx];
        _.idx += 1;
        return v;
    }

    fn remaining(): usize {
        if (_.idx >= _.slice.len) return 0;
        return _.slice.len - _.idx;
    }
}

pub fn arrayFromSlice(alloc: std.mem.Allocator, vals: []const Value): !Array {
    let arr = Array.init();
    errdefer arr.deinit(alloc);
    for (v of vals) {
        const cloned = try v.clone(alloc);
        try arr.push(alloc, cloned);
    }
    return arr;
}

pub fn arrayTake(arr: *Array): std.ArrayListUnmanaged(Value) {
    const taken = arr.items_list;
    arr.items_list = std.ArrayListUnmanaged(Value).empty;
    return taken;
}
