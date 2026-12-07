// Tests for is-data-descriptor (npm/is-data-descriptor@2.1.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsType,
    PropEntry,
    NamedDescriptor,
    isObject,
    isDataDescriptor,
    isDataDescriptorVal,
    isDataDescriptorProp,
} from "is-data-descriptor";

test("is-data-descriptor: valid data descriptors", () => {
    const d1: [4]PropEntry = .{
        PropEntry { key: "value", value_type: .string_val },
        PropEntry { key: "writable", value_type: .boolean_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDataDescriptor(&d1)).toBe(true);

    const d2: [1]PropEntry = .{
        PropEntry { key: "value", value_type: .undefined_val },
    };
    expect(isDataDescriptor(&d2)).toBe(true);
    expect(isDataDescriptorVal(.object_val, &d2)).toBe(true);
});

test("is-data-descriptor: rejects non-objects, accessors, and invalid types", () => {
    expect(isObject(.null_val)).toBe(false);
    expect(isObject(.array_val)).toBe(false);

    const no_val: [1]PropEntry = .{
        PropEntry { key: "writable", value_type: .boolean_val },
    };
    expect(isDataDescriptor(&no_val)).toBe(false);

    const with_get: [2]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "get", value_type: .function_val },
    };
    expect(isDataDescriptor(&with_get)).toBe(false);

    const bad_writable: [2]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "writable", value_type: .string_val },
    };
    expect(isDataDescriptor(&bad_writable)).toBe(false);
    expect(isDataDescriptorVal(.null_val, &bad_writable)).toBe(false);
});

test("is-data-descriptor: property lookup", () => {
    const d: [2]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "writable", value_type: .boolean_val },
    };
    const own_props: [1]NamedDescriptor = .{
        NamedDescriptor { name: "x", entries: &d },
    };
    expect(isDataDescriptorProp(&own_props, "x")).toBe(true);
    expect(isDataDescriptorProp(&own_props, "y")).toBe(false);
});
