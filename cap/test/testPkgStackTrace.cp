// Tests for stack-trace (npm stack-trace@1.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    ErrorLike,
    CallSite,
    CallSiteProperties,
    createParsedCallSite,
    parse,
    parseStack,
    get,
    getFromStack,
} from "../../packages/stack-trace/src/index.cp";

test("1. stack-trace — parse standard V8 stack frames, methods, and native", () => {
    let alloc = std.testing.allocator;
    const stack =
        "Error: boom\n" ++
        "    at Object.myMethod (/app/src/main.js:12:34)\n" ++
        "    at Array.forEach (native)\n" ++
        "    at /app/src/entry.js:5:1\n" ++
        "    at Foo.<anonymous> (/app/src/anon.js:99:2)";

    let frames = try parse(alloc, ErrorLike{ .stack = stack });
    defer alloc.free(frames);

    expect(frames.len).toBe(4);

    expect(std.mem.eql(u8, frames[0].getFunctionName() ?? "", "Object.myMethod")).toBe(true);
    expect(std.mem.eql(u8, frames[0].getTypeName() ?? "", "Object")).toBe(true);
    expect(std.mem.eql(u8, frames[0].getMethodName() ?? "", "myMethod")).toBe(true);
    expect(std.mem.eql(u8, frames[0].getFileName() ?? "", "/app/src/main.js")).toBe(true);
    expect(frames[0].getLineNumber() ?? 0).toBe(12);
    expect(frames[0].getColumnNumber() ?? 0).toBe(34);
    expect(frames[0].isNative() ?? true).toBe(false);

    expect(frames[1].isNative() ?? false).toBe(true);
    expect(frames[1].getFileName() == null).toBe(true);

    expect(frames[2].getFunctionName() == null).toBe(true);
    expect(std.mem.eql(u8, frames[2].getFileName() ?? "", "/app/src/entry.js")).toBe(true);
    expect(frames[2].getLineNumber() ?? 0).toBe(5);
    expect(frames[2].getColumnNumber() ?? 0).toBe(1);

    expect(frames[3].getFunctionName() == null).toBe(true);
    expect(frames[3].getMethodName() == null).toBe(true);
    expect(std.mem.eql(u8, frames[3].getTypeName() ?? "", "Foo")).toBe(true);
});

test("2. stack-trace — CJS SyntaxError first-line source location & scheme guards", () => {
    let alloc = std.testing.allocator;
    const syntax_stack =
        "/app/bad.js:42:7\n" ++
        "    at Module._compile (node:internal/modules/cjs/loader:1200:14)";

    let frames = try parseStack(alloc, syntax_stack);
    defer alloc.free(frames);
    expect(frames.len).toBe(2);
    expect(std.mem.eql(u8, frames[0].getFileName() ?? "", "/app/bad.js")).toBe(true);
    expect(frames[0].getLineNumber() ?? 0).toBe(42);
    expect(frames[0].getColumnNumber() ?? 0).toBe(7);

    // URL scheme guard must NOT treat https://... as a source location
    const url_stack =
        "https://example.com:8080\n" ++
        "    at run (app.js:1:1)";
    let frames2 = try parseStack(alloc, url_stack);
    defer alloc.free(frames2);
    expect(frames2.len).toBe(1);
});

test("3. stack-trace — dashed separator, .Module stripping & getFromStack", () => {
    let alloc = std.testing.allocator;
    const stack =
        "Error: async\n" ++
        "    at helper (/app/h.js:1:1)\n" ++
        "    at MyApp.Module.load (/app/m.js:10:2)\n" ++
        "    -----\n" ++
        "    at caller (/app/c.js:20:3)";

    let frames = try parseStack(alloc, stack);
    defer alloc.free(frames);
    expect(frames.len).toBe(4);
    expect(std.mem.eql(u8, frames[1].getTypeName() ?? "", "MyApp")).toBe(true);
    expect(std.mem.eql(u8, frames[1].getFunctionName() ?? "", "Module.load")).toBe(true);
    expect(frames[2].isNative() == null).toBe(true);
    expect(std.mem.eql(u8, frames[2].getFileName() ?? "", "    -----")).toBe(true);

    let below = try getFromStack(alloc, stack, "helper");
    defer alloc.free(below);
    expect(below.len).toBe(3);

    let empty = try get(alloc, null);
    defer alloc.free(empty);
    expect(empty.len).toBe(0);
});
