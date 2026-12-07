// Tests for classcat (npm/classcat@5.0.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ClassEntry,
    ClassValue,
    cc,
    classcat,
    ccArray,
    ccObject,
} from "classcat";

test("classcat: primitives and null", () => {
    const alloc = std.testing.allocator;

    const s1 = try cc(alloc, ClassValue.fromStr("btn"));
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "btn")).toBe(true);

    const s2 = try cc(alloc, ClassValue.fromInt(42));
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "42")).toBe(true);

    const s3 = try cc(alloc, ClassValue.nullVal());
    defer alloc.free(s3);
    expect(s3.len == 0).toBe(true);
});

test("classcat: object and nested arrays", () => {
    const alloc = std.testing.allocator;

    const obj_entries: [3]ClassEntry = [
        ClassEntry { key: "btn", enabled: true },
        ClassEntry { key: "disabled", enabled: false },
        ClassEntry { key: "primary", enabled: true },
    ];
    const obj_out = try ccObject(alloc, &obj_entries);
    defer alloc.free(obj_out);
    expect(std.mem.eql(u8, obj_out, "btn primary")).toBe(true);

    const inner: [2]ClassValue = [
        ClassValue.fromStr("inner-a"),
        ClassValue.nullVal(),
    ];
    const outer: [4]ClassValue = [
        ClassValue.fromStr("outer"),
        ClassValue.fromStr(""),
        ClassValue.fromArray(&inner),
        ClassValue.fromObject(&obj_entries),
    ];
    const arr_out = try ccArray(alloc, &outer);
    defer alloc.free(arr_out);
    expect(std.mem.eql(u8, arr_out, "outer inner-a btn primary")).toBe(true);

    const alias_out = try classcat(alloc, ClassValue.fromStr("ok"));
    defer alloc.free(alias_out);
    expect(std.mem.eql(u8, alias_out, "ok")).toBe(true);
});
