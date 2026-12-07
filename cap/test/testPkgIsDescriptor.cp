// Tests for is-descriptor (npm/is-descriptor@3.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    JsType,
    PropEntry,
    NamedDescriptor,
    isObject,
    isDescriptor,
    isDescriptorVal,
    isDescriptorProp,
    isDescriptorFallback,
} from "is-descriptor";

test("is-descriptor: valid data and accessor descriptors", () => {
    const data_desc: [4]PropEntry = .{
        PropEntry { key: "value", value_type: .string_val },
        PropEntry { key: "writable", value_type: .boolean_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDescriptor(&data_desc)).toBe(true);
    expect(isDescriptorVal(.object_val, &data_desc, false)).toBe(true);

    const acc_desc: [4]PropEntry = .{
        PropEntry { key: "get", value_type: .function_val },
        PropEntry { key: "set", value_type: .undefined_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDescriptor(&acc_desc)).toBe(true);
    expect(isDescriptorVal(.object_val, &acc_desc, false)).toBe(true);
});

test("is-descriptor: rejects non-objects, missing flags, throwing getters, mixed descriptors", () => {
    expect(isObject(.null_val)).toBe(false);
    expect(isObject(.object_val)).toBe(true);

    const missing_enum: [2]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDescriptor(&missing_enum)).toBe(false);

    const mixed: [4]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "get", value_type: .function_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDescriptor(&mixed)).toBe(false);

    const valid: [3]PropEntry = .{
        PropEntry { key: "value", value_type: .number_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    expect(isDescriptorVal(.null_val, &valid, false)).toBe(false);
    expect(isDescriptorVal(.object_val, &valid, true)).toBe(false);
});

test("is-descriptor: property and prototype lookup", () => {
    const valid: [3]PropEntry = .{
        PropEntry { key: "value", value_type: .string_val },
        PropEntry { key: "enumerable", value_type: .boolean_val },
        PropEntry { key: "configurable", value_type: .boolean_val },
    };
    const own_props: [1]NamedDescriptor = .{
        NamedDescriptor { name: "own", entries: &valid },
    };
    const proto_props: [1]NamedDescriptor = .{
        NamedDescriptor { name: "inherited", entries: &valid },
    };

    expect(isDescriptorProp(&own_props, &proto_props, "own", true, false)).toBe(true);
    expect(isDescriptorProp(&own_props, &proto_props, "inherited", true, false)).toBe(true);
    expect(isDescriptorProp(&own_props, &proto_props, "inherited", false, false)).toBe(false);
    expect(isDescriptorProp(&own_props, &proto_props, "inherited", true, true)).toBe(false);
    expect(isDescriptorFallback(&own_props, &proto_props, "inherited", true, false)).toBe(true);
    expect(isDescriptorFallback(&own_props, &proto_props, "missing", true, false)).toBe(false);
});
