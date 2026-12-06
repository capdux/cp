// Tests for stackframe (npm stackframe@1.3.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    StackFrame,
    StackFrameOptions,
    StackFrameError,
    isNumberString,
    capitalize,
} from "../../packages/stackframe/src/index.cp";

test("1. stackframe — init, getters, setters & toString", () => {
    let alloc = std.testing.allocator;
    let args: [2][]const u8 = .{ "x", "42" };
    let origin = StackFrame.init(StackFrameOptions{
        fileName: "eval_origin.js",
        lineNumber: 1,
        columnNumber: 2,
    });

    let sf = StackFrame.init(StackFrameOptions{
        functionName: "myFunc",
        fileName: "app.js",
        lineNumber: 10,
        columnNumber: 5,
        isConstructor: true,
        isEval: false,
        isNative: false,
        isToplevel: true,
        source: "    at myFunc (app.js:10:5)",
        args: args[0..],
        evalOrigin: &origin,
    });

    expect(std.mem.eql(u8, sf.getFunctionName() ?? "", "myFunc")).toBe(true);
    expect(std.mem.eql(u8, sf.getFileName() ?? "", "app.js")).toBe(true);
    expect(sf.getLineNumber() ?? 0).toBe(10);
    expect(sf.getColumnNumber() ?? 0).toBe(5);
    expect(sf.getIsConstructor() ?? false).toBe(true);
    expect(sf.getIsEval() ?? true).toBe(false);
    expect(sf.getIsNative() ?? true).toBe(false);
    expect(sf.getIsToplevel() ?? false).toBe(true);
    expect(std.mem.eql(u8, sf.getSource() ?? "", "    at myFunc (app.js:10:5)")).toBe(true);
    expect(sf.getArgs().?.len).toBe(2);
    expect(sf.getEvalOrigin() != null).toBe(true);

    let s = try sf.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "myFunc (app.js:10:5)")).toBe(true);
});

test("2. stackframe — eval formatting & anonymous frame formatting", () => {
    let alloc = std.testing.allocator;

    let eval_with_file = StackFrame.init(StackFrameOptions{
        isEval: true,
        fileName: "script.js",
        lineNumber: 3,
        columnNumber: 12,
    });
    let s1 = try eval_with_file.toString(alloc);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "[eval] (script.js:3:12)")).toBe(true);

    let eval_no_file = StackFrame.init(StackFrameOptions{
        isEval: true,
        lineNumber: 7,
        columnNumber: 1,
    });
    let s2 = try eval_no_file.toString(alloc);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "[eval]:7:1")).toBe(true);

    let anon = StackFrame.init(StackFrameOptions{
        fileName: "index.js",
        lineNumber: 99,
    });
    let s3 = try anon.toString(alloc);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "index.js:99:")).toBe(true);
});

test("3. stackframe — fromString parsing & numeric validation helpers", () => {
    let alloc = std.testing.allocator;

    let parsed = try StackFrame.fromString(alloc, "foo(1,2)@http://example.com/a.js:15:8");
    defer parsed.deinit();

    expect(std.mem.eql(u8, parsed.frame.getFunctionName() ?? "", "foo")).toBe(true);
    expect(std.mem.eql(u8, parsed.frame.getFileName() ?? "", "http://example.com/a.js")).toBe(true);
    expect(parsed.frame.getLineNumber() ?? 0).toBe(15);
    expect(parsed.frame.getColumnNumber() ?? 0).toBe(8);
    expect(parsed.frame.getArgs().?.len).toBe(2);
    expect(std.mem.eql(u8, parsed.frame.getArgs().?[0], "1")).toBe(true);
    expect(std.mem.eql(u8, parsed.frame.getArgs().?[1], "2")).toBe(true);

    expect(isNumberString("42")).toBe(true);
    expect(isNumberString("not-a-number")).toBe(false);

    let cap = try capitalize(alloc, "lineNumber");
    defer alloc.free(cap);
    expect(std.mem.eql(u8, cap, "LineNumber")).toBe(true);

    let sf = StackFrame.empty();
    let bad_num = false;
    sf.setLineNumberFromString("abc") catch |e| {
        bad_num = (e == StackFrameError.InvalidNumber);
    };
    expect(bad_num).toBe(true);
});
