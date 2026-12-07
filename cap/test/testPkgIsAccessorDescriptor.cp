// Tests for is-accessor-descriptor (npm/is-accessor-descriptor@3.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsType,
    PropEntry,
    NamedDescriptor,
    isObject,
    isAccessorDescriptor,
    isAccessorDescriptorVal,
    isAccessorDescriptorProp,
} from "is-accessor-descriptor";

test("is-accessor-descriptor: valid accessor descriptors", () => {
    const d1: [4]PropEntry = .{
        PropEntry { key: "get", value_type: .function_val },
        PropEntry { key: "set", value_type: .function_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isAccessorDescriptor(&d1)).toBe(true);

    const d2: [2]PropEntry = .{
        PropEntry { key: "get", value_type: .undefined_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isAccessorDescriptor(&d2)).toBe(true);
});

test("is-accessor-descriptor: rejects invalid or data descriptors", () => {
    expect(isObject(.null_val)).toBe(false);
    expect(isObject(.array_val)).toBe(false);
    expect(isObject(.object_val)).toBe(true);

    const missing_flags: [1]PropEntry = .{
        PropEntry { key: "get", value_type: .function_val },
    };
    expect(isAccessorDescriptor(&missing_flags)).toBe(false);

    const bad_get: [2]PropEntry = .{
        PropEntry { key: "get", value_type: .string_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
    };
    expect(isAccessorDescriptor(&bad_get)).toBe(false);

    const extra_key: [3]PropEntry = .{
        PropEntry { key: "get", value_type: .function_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "value", value_type: .number_val },
    };
    expect(isAccessorDescriptor(&extra_key)).toBe(false);

    expect(isAccessorDescriptorVal(.array_val, &missing_flags)).toBe(false);
});

test("is-accessor-descriptor: own and prototype property lookup", () => {
    const acc: [2]PropEntry = .{
        PropEntry { key: "get", value_type: .function_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    const own_props: [1]NamedDescriptor = .{
        NamedDescriptor { name: "ownProp", entries: &acc },
    };
    const proto_props: [1]NamedDescriptor = .{
        NamedDescriptor { name: "protoProp", entries: &acc },
    };
    expect(isAccessorDescriptorProp(&own_props, &proto_props, "ownProp", true)).toBe(true);
    expect(isAccessorDescriptorProp(&own_props, &proto_props, "protoProp", true)).toBe(true);
    expect(isAccessorDescriptorProp(&own_props, &proto_props, "protoProp", false)).toBe(false);
    expect(isAccessorDescriptorProp(&own_props, &proto_props, "missing", true)).toBe(false);
});
