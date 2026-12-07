// Tests for delegates (npm/delegates@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { Delegator, DelegationKind, delegate } from "delegates";

test("delegates: chainable method, access, getter, setter, fluent builder", () => {
    let arena = std.heap.ArenaAllocator.init(std.testing.allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let d = delegate(alloc, "ctx", "request");
    defer d.deinit();

    * = try (try (try (try (try d.method("accepts")).access("querystring")).getter("ip")).setter("url")).fluent("header");

    expect(d.hasMethod("accepts")).toBe(true);
    expect(d.hasAccess("querystring")).toBe(true);
    expect(d.hasGetter("querystring")).toBe(true);
    expect(d.hasSetter("querystring")).toBe(true);
    expect(d.hasGetter("ip")).toBe(true);
    expect(d.hasSetter("ip")).toBe(false);
    expect(d.hasSetter("url")).toBe(true);
    expect(d.hasFluent("header")).toBe(true);
    expect(d.has("missing")).toBe(false);
    expect(d.count()).toBe(6);

    expect(d.resolveKind("accepts").? == .Method).toBe(true);
    expect(d.resolveKind("header").? == .Fluent).toBe(true);
    expect(d.resolveKind("none") == null).toBe(true);

    const path = try d.formatTargetPath(alloc, "accepts");
    expect(std.mem.eql(u8, path, "ctx.request.accepts")).toBe(true);
});
