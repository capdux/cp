// Tests for es6-error (npm/es6-error@4.1.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { ExtendableError, Es6Error } from "es6-error";

test("es6-error: base error, named subclass, stack, cause, and toString", () => {
    const alloc = std.testing.allocator;

    const base = ExtendableError.init("something broke");
    expect(std.mem.eql(u8, base.name, "ExtendableError")).toBe(true);
    expect(std.mem.eql(u8, base.message, "something broke")).toBe(true);
    expect(base.isInstanceOf("Error")).toBe(true);
    expect(base.isInstanceOf("ExtendableError")).toBe(true);

    const sub = Es6Error.initNamed("CustomHttpError", "not found")
        .withStack("    at handler (server.cp:42)")
        .withCause(&base);
    expect(sub.isInstanceOf("CustomHttpError")).toBe(true);
    expect(sub.isInstanceOf("ExtendableError")).toBe(true);
    expect(sub.cause != null).toBe(true);

    const s = try sub.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "CustomHttpError: not found")).toBe(true);

    const full = try sub.formatWithStack(alloc);
    defer alloc.free(full);
    expect(std.mem.indexOf(u8, full, "server.cp:42") != null).toBe(true);
});
