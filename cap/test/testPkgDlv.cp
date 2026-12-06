// Tests for dlv (npm dlv@1.1.3 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Value,
    ValueKind,
    Entry,
    dlv,
    dlvPath,
    dlvString,
    dlvInt,
    dlvFloat,
    dlvBool,
} from "../../packages/dlv/src/index.cp";

test("1. dlv — nested dot-path access and missing path fallback", () => {
    const inner_entries: [3]Entry = [
        Entry { key: "c", value: Value.fromInt(42) },
        Entry { key: "name", value: Value.fromStr("cp-lang") },
        Entry { key: "flag", value: Value.fromBool(true) },
    ];
    const b_entries: [2]Entry = [
        Entry { key: "b", value: Value.fromObject(&inner_entries) },
        Entry { key: "nul", value: Value.fromNull() },
    ];
    const root_entries: [2]Entry = [
        Entry { key: "a", value: Value.fromObject(&b_entries) },
        Entry { key: "pi", value: Value.fromFloat(3.14) },
    ];
    const root = Value.fromObject(&root_entries);

    // Deep dot-path lookup
    const v1 = dlv(root, "a.b.c", null);
    expect(v1 != null).toBe(true);
    expect(v1.?.int_val).toBe(@as(i64, 42));

    // Missing path returns default fallback
    const def_val = Value.fromStr("fallback");
    const v2 = dlv(root, "a.b.missing.deep", def_val);
    expect(v2 != null).toBe(true);
    expect(std.mem.eql(u8, v2.?.str_val, "fallback")).toBe(true);

    // Null terminal value is returned as Null (NOT replaced by default, matching JS `obj === undef ? def : obj`)
    const v_null = dlv(root, "a.nul", def_val);
    expect(v_null != null).toBe(true);
    expect(v_null.?.kind == ValueKind.Null).toBe(true);

    // Traversing THROUGH null returns default fallback
    const v_thru_null = dlv(root, "a.nul.x", def_val);
    expect(v_thru_null != null).toBe(true);
    expect(std.mem.eql(u8, v_thru_null.?.str_val, "fallback")).toBe(true);

    // Typed helpers
    expect(std.mem.eql(u8, dlvString(root, "a.b.name", "none"), "cp-lang")).toBe(true);
    expect(dlvInt(root, "a.b.c", -1)).toBe(@as(i64, 42));
    expect(dlvFloat(root, "pi", 0.0)).toBe(3.14);
    expect(dlvBool(root, "a.b.flag", false)).toBe(true);
    expect(dlvInt(root, "nope", -99)).toBe(@as(i64, -99));
});

test("2. dlv — array indexing, explicit dlvPath segments (keys with dots), and null root", () => {
    const items: [2]Value = [
        Value.fromStr("first"),
        Value.fromStr("second"),
    ];
    const entries: [2]Entry = [
        Entry { key: "list", value: Value.fromArray(&items) },
        Entry { key: "a.b", value: Value.fromInt(777) },
    ];
    const root = Value.fromObject(&entries);

    // Array index traversal via dot path
    expect(std.mem.eql(u8, dlvString(root, "list.1", ""), "second")).toBe(true);
    expect(std.mem.eql(u8, dlvString(root, "list.99", "oob"), "oob")).toBe(true);

    // Explicit path slice allows keys containing literal dots
    const path: [1]string = ["a.b"];
    const v_dot = dlvPath(root, &path, null);
    expect(v_dot != null).toBe(true);
    expect(v_dot.?.int_val).toBe(@as(i64, 777));

    // Null root object safely returns default
    const v_nil = dlv(null, "a.b.c", Value.fromInt(123));
    expect(v_nil != null).toBe(true);
    expect(v_nil.?.int_val).toBe(@as(i64, 123));
});
