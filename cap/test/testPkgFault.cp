// Tests for fault (npm/fault@2.0.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    fault,
    evalFault,
    rangeFault,
    referenceFault,
    syntaxFault,
    typeFault,
    uriFault,
    create,
    FaultArg,
} from "fault";

test("fault: formats printf placeholders and error variants", () => {
    const alloc = std.testing.allocator;
    const args: [2]FaultArg = [
        FaultArg { .str = "foo" },
        FaultArg { .int = 42 },
    ];

    let e1 = try fault.format(alloc, "Cannot handle `%s` at line %d", &args);
    defer e1.deinit(alloc);
    expect(std.mem.eql(u8, e1.name, "Error")).toBe(true);
    expect(std.mem.eql(u8, e1.message, "Cannot handle `foo` at line 42")).toBe(true);

    const extra_args: [3]FaultArg = [
        FaultArg { .str = "a" },
        FaultArg { .boolean = true },
        FaultArg { .null_val = {} },
    ];
    let e2 = try typeFault.format(alloc, "100%% %s", &extra_args);
    defer e2.deinit(alloc);
    expect(std.mem.eql(u8, e2.name, "TypeError")).toBe(true);
    expect(std.mem.eql(u8, e2.message, "100% a true null")).toBe(true);

    let e3 = try rangeFault.format(alloc, null, &.{});
    defer e3.deinit(alloc);
    expect(std.mem.eql(u8, e3.name, "RangeError")).toBe(true);
    expect(e3.message.len).toBe(0);

    expect(std.mem.eql(u8, evalFault.display_name, "EvalError")).toBe(true);
    expect(std.mem.eql(u8, referenceFault.display_name, "ReferenceError")).toBe(true);
    expect(std.mem.eql(u8, syntaxFault.display_name, "SyntaxError")).toBe(true);
    expect(std.mem.eql(u8, uriFault.display_name, "URIError")).toBe(true);

    const custom = create("CustomError");
    let e4 = try custom.format(alloc, "oops", &.{});
    defer e4.deinit(alloc);
    expect(std.mem.eql(u8, e4.name, "CustomError")).toBe(true);
    expect(std.mem.eql(u8, e4.message, "oops")).toBe(true);
});
