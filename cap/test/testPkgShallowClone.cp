// Tests for shallow-clone (npm/shallow-clone@3.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { JsonValue, JsonField } from "cap:json";
import {
    DateValue,
    RegExpValue,
    TypedArraySlice,
    kindOf,
    shallowClone,
    freeShallowClone,
    cloneDate,
    cloneRegExp,
    cloneBuffer,
    cloneArrayBuffer,
    cloneTypedArray,
} from "shallow-clone";

test("shallow-clone: primitives and kindOf", () => {
    const alloc = std.testing.allocator;
    const n = JsonValue { tag: .Number, num_val: 42.5 };
    const s = JsonValue { tag: .String, str_val: "hello" };
    const b = JsonValue { tag: .Bool, bool_val: true };
    const z = JsonValue { tag: .Null };

    expect(std.mem.eql(u8, kindOf(n), "number")).toBe(true);
    expect(std.mem.eql(u8, kindOf(s), "string")).toBe(true);
    expect(std.mem.eql(u8, kindOf(b), "boolean")).toBe(true);
    expect(std.mem.eql(u8, kindOf(z), "null")).toBe(true);

    const cn = try shallowClone(alloc, n);
    const cs = try shallowClone(alloc, s);
    expect(cn.num_val).toBe(42.5);
    expect(std.mem.eql(u8, cs.str_val, "hello")).toBe(true);
});

test("shallow-clone: array and object shallow copy", () => {
    const alloc = std.testing.allocator;
    let inner_arr: [2]JsonValue = [
        JsonValue { tag: .Number, num_val: 1 },
        JsonValue { tag: .Number, num_val: 2 },
    ];
    let items: [2]JsonValue = [
        JsonValue { tag: .String, str_val: "a" },
        JsonValue { tag: .Array, arr_val: &inner_arr },
    ];
    const orig_arr = JsonValue { tag: .Array, arr_val: &items };
    let cloned_arr = try shallowClone(alloc, orig_arr);
    defer freeShallowClone(alloc, cloned_arr);

    expect(cloned_arr.arr_val.len).toBe(2);
    expect(cloned_arr.arr_val.ptr != orig_arr.arr_val.ptr).toBe(true);
    // Shallow: nested array still points to same backing slice
    expect(cloned_arr.arr_val[1].arr_val.ptr == inner_arr[0..].ptr).toBe(true);

    let fields: [2]JsonField = [
        JsonField { key: "x", value: JsonValue { tag: .Number, num_val: 10 } },
        JsonField { key: "nested", value: JsonValue { tag: .Array, arr_val: &inner_arr } },
    ];
    const orig_obj = JsonValue { tag: .Object, obj_val: &fields };
    const cloned_obj = try shallowClone(alloc, orig_obj);
    defer freeShallowClone(alloc, cloned_obj);

    expect(cloned_obj.obj_val.len).toBe(2);
    expect(cloned_obj.obj_val.ptr != orig_obj.obj_val.ptr).toBe(true);
    expect(cloned_obj.get("x").?.num_val).toBe(10.0);
    expect(cloned_obj.get("nested").?.arr_val.ptr == inner_arr[0..].ptr).toBe(true);
});

test("shallow-clone: Date, RegExp, Buffer, ArrayBuffer, TypedArray", () => {
    const alloc = std.testing.allocator;
    const d = cloneDate(DateValue { timestamp_ms: 1700000000000 });
    expect(d.timestamp_ms).toBe(1700000000000);

    const r = cloneRegExp(RegExpValue { source: "^abc$", flags: "gi", last_index: 3 });
    expect(std.mem.eql(u8, r.source, "^abc$")).toBe(true);
    expect(std.mem.eql(u8, r.flags, "gi")).toBe(true);
    expect(r.last_index).toBe(3);

    const b = try cloneBuffer(alloc, "hello");
    defer alloc.free(b);
    expect(std.mem.eql(u8, b, "hello")).toBe(true);

    const ab = try cloneArrayBuffer(alloc, "world");
    defer alloc.free(ab);
    expect(std.mem.eql(u8, ab, "world")).toBe(true);

    const ta = cloneTypedArray(TypedArraySlice { data: "abcd", byte_offset: 0, length: 4, elem_size: 1 });
    expect(ta.length).toBe(4);
});
