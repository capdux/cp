// Tests for clone-deep (npm/clone-deep@4.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue, JsonField } from "cap:json";
import {
    cloneDeep,
    cloneDeepWith,
    freeDeepClone,
} from "clone-deep";

fn customObjCloner(alloc: std.mem.Allocator, _: JsonValue): anyerror!JsonValue {
    return JsonValue { tag: .String, str_val: try alloc.dupe(u8, "custom") };
}

test("clone-deep: deeply clones nested objects, arrays, and strings", () => {
    const alloc = std.testing.allocator;
    let inner_arr: [2]JsonValue = [
        JsonValue { tag: .Number, num_val: 1 },
        JsonValue { tag: .String, str_val: "deep" },
    ];
    let inner_fields: [1]JsonField = [
        JsonField { key: "nums", value: JsonValue { tag: .Array, arr_val: &inner_arr } },
    ];
    let root_fields: [2]JsonField = [
        JsonField { key: "child", value: JsonValue { tag: .Object, obj_val: &inner_fields } },
        JsonField { key: "flag", value: JsonValue { tag: .Bool, bool_val: true } },
    ];
    const root = JsonValue { tag: .Object, obj_val: &root_fields };

    const cloned = try cloneDeep(alloc, root);
    defer freeDeepClone(alloc, cloned);

    expect(cloned.obj_val.ptr != root.obj_val.ptr).toBe(true);
    const child = cloned.get("child").?;
    expect(child.obj_val.ptr != inner_fields[0..].ptr).toBe(true);
    const nums = child.get("nums").?;
    expect(nums.arr_val.ptr != inner_arr[0..].ptr).toBe(true);
    expect(nums.arr_val[0].num_val).toBe(1.0);
    expect(std.mem.eql(u8, nums.arr_val[1].str_val, "deep")).toBe(true);
    expect(nums.arr_val[1].str_val.ptr != inner_arr[1].str_val.ptr).toBe(true);
    expect(cloned.get("flag").?.bool_val).toBe(true);
});

test("clone-deep: custom instanceClone callback overrides object cloning", () => {
    const alloc = std.testing.allocator;
    let fields: [1]JsonField = [
        JsonField { key: "a", value: JsonValue { tag: .Number, num_val: 7 } },
    ];
    let arr: [1]JsonValue = [JsonValue { tag: .Object, obj_val: &fields }];
    const root = JsonValue { tag: .Array, arr_val: &arr };

    const cloned = try cloneDeepWith(alloc, root, customObjCloner);
    defer freeDeepClone(alloc, cloned);

    expect(cloned.arr_val.len).toBe(1);
    expect(std.mem.eql(u8, cloned.arr_val[0].str_val, "custom")).toBe(true);
});
