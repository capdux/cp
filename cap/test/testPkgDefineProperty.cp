// Tests for define-property (npm/define-property@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsType,
    PropEntry,
    PropertyDescriptor,
    TargetObject,
    DefineError,
    defineProperty,
} from "define-property";

test("define-property: defines non-enumerable configurable writable value by default", () => {
    let obj = TargetObject.init(.object_val);
    try defineProperty(&obj, "foo", .string_val, "bar", null, null);
    const d = obj.get("foo").?;
    expect(std.mem.eql(u8, d.value_str, "bar")).toBe(true);
    expect(d.value_type == .string_val).toBe(true);
    expect(d.configurable).toBe(true);
    expect(d.enumerable).toBe(false);
    expect(d.writable).toBe(true);
});

test("define-property: accepts custom descriptor when isDescriptor matches", () => {
    let obj = TargetObject.init(.object_val);
    const entries: [4]PropEntry = [
        PropEntry { key: "configurable", value_type: .boolean_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "writable", value_type: .boolean_val },
        PropEntry { key: "value", value_type: .number_val },
    ];
    const custom = PropertyDescriptor {
        value_type: .number_val,
        value_str: "42",
        configurable: false,
        enumerable: true,
        writable: false,
    };
    try defineProperty(&obj, "answer", .object_val, "", &entries, custom);
    const d = obj.get("answer").?;
    expect(std.mem.eql(u8, d.value_str, "42")).toBe(true);
    expect(d.configurable).toBe(false);
    expect(d.enumerable).toBe(true);
    expect(d.writable).toBe(false);
});

test("define-property: works on functions and arrays, rejects primitives and null key", () => {
    let fn_obj = TargetObject.init(.function_val);
    try defineProperty(&fn_obj, "tag", .string_val, "fn", null, null);
    expect(fn_obj.get("tag") != null).toBe(true);

    let arr_obj = TargetObject.init(.array_val);
    try defineProperty(&arr_obj, "meta", .boolean_val, "true", null, null);
    expect(arr_obj.get("meta") != null).toBe(true);

    let prim = TargetObject.init(.number_val);
    const r1 = defineProperty(&prim, "a", .string_val, "1", null, null);
    expect(std.meta.isError(r1)).toBe(true);

    const r2 = defineProperty(&fn_obj, null, .string_val, "1", null, null);
    expect(std.meta.isError(r2)).toBe(true);

    // Overwrite existing key
    try defineProperty(&fn_obj, "tag", .string_val, "updated", null, null);
    expect(std.mem.eql(u8, fn_obj.get("tag").?.value_str, "updated")).toBe(true);
    expect(fn_obj.len == 1).toBe(true);
});
