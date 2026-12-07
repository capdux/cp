// Tests for err-code (npm err-code@3.0.1 1:1 port)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ErrCodeError,
    PropValue,
    PropEntry,
    CodedError,
    assign,
    createError,
} from "../../packages/err-code/src/index.cp";

test("1. err-code — attach code & custom props to mutable Error", () => {
    const alloc = std.testing.allocator;
    let baseErr = CodedError.init("something broke");
    defer baseErr.deinit(alloc);

    const extra: [2]PropEntry = .{
        PropEntry{ .key = "status", .value = PropValue{ .int_val = 500 } },
        PropEntry{ .key = "expose", .value = PropValue{ .bool_val = true } },
    };
    let res = try createError(alloc, &baseErr, "E_INTERNAL", &extra);
    defer res.deinit(alloc);

    expect(std.mem.eql(u8, res.message, "something broke")).toBe(true);
    expect(std.mem.eql(u8, res.code.?, "E_INTERNAL")).toBe(true);
    expect(res.cloned_from_frozen).toBe(false);
    expect(res.getProp("status").?.int_val).toBe(500);
    expect(res.getProp("expose").?.bool_val).toBe(true);
    expect(std.mem.eql(u8, baseErr.code.?, "E_INTERNAL")).toBe(true);
});

test("2. err-code — code-only & props-only usage", () => {
    const alloc = std.testing.allocator;
    const empty: std.ArrayListUnmanaged(PropEntry) = .empty;
    let e1 = CodedError.init("not found");
    defer e1.deinit(alloc);

    let r1 = try createError(alloc, &e1, "ENOENT", empty.items);
    defer r1.deinit(alloc);
    expect(std.mem.eql(u8, r1.code.?, "ENOENT")).toBe(true);

    let e2 = CodedError.init("props only");
    defer e2.deinit(alloc);
    const props: [2]PropEntry = .{
        PropEntry{ .key = "detail", .value = PropValue{ .string_val = "missing file" } },
        PropEntry{ .key = "retry", .value = PropValue{ .bool_val = false } },
    };
    let r2 = try createError(alloc, &e2, null, &props);
    defer r2.deinit(alloc);
    expect(r2.code == null).toBe(true);
    expect(std.mem.eql(u8, r2.getProp("detail").?.string_val, "missing file")).toBe(true);
});

test("3. err-code — frozen Error fallback clone & invalid input guard", () => {
    const alloc = std.testing.allocator;
    let frozenErr = CodedError{ .name = "TypeError", .message = "frozen boom", .stack = "TypeError: frozen boom\n    at test:1", .frozen = true };
    defer frozenErr.deinit(alloc);

    const props: [1]PropEntry = .{
        PropEntry{ .key = "statusCode", .value = PropValue{ .int_val = 400 } },
    };
    let cloned = try createError(alloc, &frozenErr, "E_FROZEN", &props);
    defer cloned.deinit(alloc);

    expect(cloned.cloned_from_frozen).toBe(true);
    expect(std.mem.eql(u8, cloned.name, "TypeError")).toBe(true);
    expect(std.mem.eql(u8, cloned.message, "frozen boom")).toBe(true);
    expect(std.mem.eql(u8, cloned.stack.?, "TypeError: frozen boom\n    at test:1")).toBe(true);
    expect(std.mem.eql(u8, cloned.code.?, "E_FROZEN")).toBe(true);
    expect(cloned.getProp("statusCode").?.int_val).toBe(400);
    expect(frozenErr.code == null).toBe(true);

    const empty: std.ArrayListUnmanaged(PropEntry) = .empty;
    const nullRes = createError(alloc, null, "EBAD", empty.items);
    expect(nullRes == ErrCodeError.InvalidError).toBe(true);
    expect(assign(alloc, &frozenErr, &props) == ErrCodeError.ReadOnlyObject).toBe(true);
});
