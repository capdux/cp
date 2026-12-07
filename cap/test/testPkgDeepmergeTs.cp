// Tests for deepmerge-ts (npm/deepmerge-ts@8.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ObjectType,
    MergeValue,
    MergeOptions,
    MetaData,
    getObjectType,
    objectHasProperty,
    getKeysOfObjects,
    fromJsonString,
    toJsonString,
    deinitValue,
    deepmerge,
    deepmergeCustom,
    deepmergeFastUnsafe,
    deepmergeInto,
    deepmergeIntoFastUnsafe,
} from "deepmerge-ts";

fn uniqueArrayMerger(alloc: std.mem.Allocator, values: []const *MergeValue, _: *const MergeOptions, _: (*const MetaData)?): anyerror!*MergeValue {
    let out = try MergeValue.makeArray(alloc);
    for (i of 0..values.len) {
        const arr = values[i];
        for (j of 0..arr.arr_val.items.len) {
            const elem = arr.arr_val.items[j];
            let dup = false;
            for (k of 0..out.arr_val.items.len) {
                if (out.arr_val.items[k].kind == .Number and elem.kind == .Number and out.arr_val.items[k].num_val == elem.num_val) {
                    dup = true;
                    break;
                }
            }
            if (!dup) try out.pushElem(alloc, try MergeValue.makeNumber(alloc, elem.num_val));
        }
    }
    return out;
}

test("deepmerge-ts: recursive record & array merge via JSON", () => {
    const alloc = std.testing.allocator;

    const merger = deepmergeCustom(MergeOptions {});
    const merged_json = try merger.mergeJson(
        alloc,
        "{\"a\":1,\"nested\":{\"x\":10,\"list\":[1,2]}}",
        "{\"b\":2,\"nested\":{\"y\":20,\"list\":[3,4]}}",
    );
    defer alloc.free(merged_json);

    expect(std.mem.indexOf(u8, merged_json, "\"a\":1") != null).toBe(true);
    expect(std.mem.indexOf(u8, merged_json, "\"b\":2") != null).toBe(true);
    expect(std.mem.indexOf(u8, merged_json, "\"x\":10") != null).toBe(true);
    expect(std.mem.indexOf(u8, merged_json, "\"y\":20") != null).toBe(true);
    expect(std.mem.indexOf(u8, merged_json, "\"list\":[1,2,3,4]") != null).toBe(true);
});

test("deepmerge-ts: custom merge strategy, disable_merge, Set & Map", () => {
    const alloc = std.testing.allocator;

    const custom = deepmergeCustom(MergeOptions {
        merge_arrays: .custom,
        custom_merge_arrays: &uniqueArrayMerger,
    });
    const dedup_json = try custom.mergeJson(alloc, "{\"nums\":[1,2,3]}", "{\"nums\":[2,3,4]}");
    defer alloc.free(dedup_json);
    expect(std.mem.eql(u8, dedup_json, "{\"nums\":[1,2,3,4]}")).toBe(true);

    const replace_arr = deepmergeCustom(MergeOptions { merge_arrays: .disable_merge });
    const rep_json = try replace_arr.mergeJson(alloc, "{\"nums\":[1,2]}", "{\"nums\":[9]}");
    defer alloc.free(rep_json);
    expect(std.mem.eql(u8, rep_json, "{\"nums\":[9]}")).toBe(true);

    let s1 = try MergeValue.makeSet(alloc);
    defer deinitValue(alloc, s1);
    try s1.addSetElem(alloc, try MergeValue.makeNumber(alloc, 1.0));
    try s1.addSetElem(alloc, try MergeValue.makeNumber(alloc, 2.0));

    let s2 = try MergeValue.makeSet(alloc);
    defer deinitValue(alloc, s2);
    try s2.addSetElem(alloc, try MergeValue.makeNumber(alloc, 2.0));
    try s2.addSetElem(alloc, try MergeValue.makeNumber(alloc, 3.0));

    const spair: [2]*MergeValue = [ s1, s2 ];
    const smerged = try deepmerge(alloc, &spair);
    defer deinitValue(alloc, smerged);
    expect(getObjectType(smerged) == .Set).toBe(true);
    expect(smerged.arr_val.items.len).toBe(3);
});

test("deepmerge-ts: deepmergeInto, fastUnsafe, getKeys & objectHasProperty", () => {
    const alloc = std.testing.allocator;

    const t = try fromJsonString(alloc, "{\"k\":{\"a\":1},\"arr\":[1]}");
    defer deinitValue(alloc, t);
    const s = try fromJsonString(alloc, "{\"k\":{\"b\":2},\"arr\":[2]}");
    defer deinitValue(alloc, s);

    expect(objectHasProperty(t, "k")).toBe(true);
    expect(objectHasProperty(t, "missing")).toBe(false);

    const pair: [2]*MergeValue = [ t, s ];
    const keys = try getKeysOfObjects(alloc, &pair);
    defer alloc.free(keys);
    expect(keys.len).toBe(2);

    const fast_res = try deepmergeFastUnsafe(alloc, &pair);
    defer deinitValue(alloc, fast_res);
    expect(fast_res.getProp("k").?.getProp("b").?.num_val).toBe(2.0);

    const srcs: [1]*MergeValue = [ s ];
    try deepmergeInto(alloc, t, &srcs);
    expect(t.getProp("k").?.getProp("a").?.num_val).toBe(1.0);
    expect(t.getProp("k").?.getProp("b").?.num_val).toBe(2.0);
    expect(t.getProp("arr").?.arr_val.items.len).toBe(2);

    const s2 = try fromJsonString(alloc, "{\"extra\":true}");
    defer deinitValue(alloc, s2);
    const srcs2: [1]*MergeValue = [ s2 ];
    try deepmergeIntoFastUnsafe(alloc, t, &srcs2);
    expect(t.getProp("extra").?.bool_val).toBe(true);
});
