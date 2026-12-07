// Tests for has (npm/has@1.0.4)
import { test, expect } from "cap:test";
import { JsonValue, JsonField } from "cap:json";
import { has } from "has";

test("has: checks own properties on JsonValue objects", () => {
    let fields: [2]JsonField = .{
        JsonField { key: "alpha", value: JsonValue { tag: .Number, num_val: 1 } },
        JsonField { key: "hasOwnProperty", value: JsonValue { tag: .Bool, bool_val: true } },
    };
    const obj = JsonValue { tag: .Object, obj_val: &fields };

    expect(has(obj, "alpha")).toBe(true);
    expect(has(obj, "hasOwnProperty")).toBe(true);
    expect(has(obj, "missing")).toBe(false);
    expect(has(obj, "toString")).toBe(false);
});

test("has: safely returns false for non-object JsonValues", () => {
    expect(has(JsonValue { tag: .Null }, "a")).toBe(false);
    expect(has(JsonValue { tag: .Number, num_val: 42 }, "a")).toBe(false);
    expect(has(JsonValue { tag: .String, str_val: "abc" }, "length")).toBe(false);
    expect(has(JsonValue { tag: .Bool, bool_val: true }, "a")).toBe(false);
});
