// Tests for rancor (crates.io/rancor@0.1.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Failure,
    Infallible,
    NoneError,
    BoxedError,
    RancorError,
    Source,
    Trace,
    Strategy,
    Outcome,
    ThinBox,
    boxString,
    optionIntoError,
    optionIntoTrace,
    optionIntoWithTrace,
    fail,
    FAILURE_MESSAGE,
    NONE_ERROR_MESSAGE,
} from "rancor";

struct Counter {
    value: u64,
}

fn lazyTraceLabel(ctx: []const u8): []const u8 {
    return ctx;
}

test("rancor: Failure zero-cost error strategy and Source/Trace dispatch", () => {
    const alloc = std.testing.allocator;
    const f1 = Failure.new("ignored detail");
    const f2 = f1.trace("ignored trace");
    expect(f1.eql(f2)).toBe(true);
    expect(std.mem.eql(u8, f2.message(), FAILURE_MESSAGE)).toBe(true);

    const f3 = try Source(Failure).new(alloc, "boom");
    const f4 = try Trace(Failure).addTrace(f3, alloc, "ctx");
    expect(f3.eql(f4)).toBe(true);

    const ok_inf = Outcome(i32, Infallible).fromOk(99);
    expect(ok_inf.alwaysOk()).toBe(99);
});

test("rancor: BoxedError single-pointer error with trace chain and formatting", () => {
    const alloc = std.testing.allocator;
    const base = try BoxedError.new(alloc, "divide by zero");
    const t1 = try base.trace(alloc, "in evaluate_expr");
    let t2 = try t1.trace(alloc, "while compiling module");
    defer t2.deinit(alloc);

    expect(std.mem.eql(u8, t2.rootMessage(), "divide by zero")).toBe(true);
    expect(t2.traceDepth()).toBe(2);
    expect(std.mem.eql(u8, t2.traceText().?, "while compiling module")).toBe(true);
    expect(t2.source() != null).toBe(true);

    const alt = try t2.formatAlternate(alloc);
    defer alloc.free(alt);
    expect(std.mem.indexOf(u8, alt, "divide by zero") != null).toBe(true);
    expect(std.mem.indexOf(u8, alt, "trace: while compiling module") != null).toBe(true);
    expect(std.mem.indexOf(u8, alt, "trace: in evaluate_expr") != null).toBe(true);
});

test("rancor: Strategy transparent wrapper, Outcome ResultExt, OptionExt, and ThinBox", () => {
    const alloc = std.testing.allocator;

    // Strategy wraps pointer transparently without changing address
    let c = Counter { value: 10 };
    const orig_ptr: usize = unsafe { @intFromPtr(&c.value) };
    let strat = Strategy(Counter, BoxedError).wrap(&c);
    expect(unsafe { @intFromPtr(&strat.deref().value) }).toBe(orig_ptr);
    strat.derefMut().value = 42;
    expect(c.value).toBe(42);

    // Outcome fail + trace + intoError
    let out1 = try fail(i32, BoxedError, alloc, "parse failed");
    let out2 = try out1.trace(alloc, "reading header");
    defer out2.deinitErr(alloc);
    expect(out2.isErr()).toBe(true);
    expect(out2.unwrapErr().traceDepth()).toBe(1);

    // Convert BoxedError outcome to Failure outcome
    const out_fail = try out2.intoError(Failure, alloc);
    expect(out_fail.isErr()).toBe(true);

    // OptionExt: Some and None
    const some_res = try optionIntoError(i32, Failure, alloc, 7);
    expect(some_res.unwrap()).toBe(7);

    let none_res = try optionIntoTrace(i32, BoxedError, alloc, null, "lookup key");
    defer none_res.deinitErr(alloc);
    expect(none_res.isErr()).toBe(true);
    expect(std.mem.eql(u8, none_res.unwrapErr().rootMessage(), NONE_ERROR_MESSAGE)).toBe(true);
    expect(std.mem.eql(u8, none_res.unwrapErr().traceText().?, "lookup key")).toBe(true);

    let none_lazy = try optionIntoWithTrace(i32, BoxedError, alloc, null, @as([]const u8, "lazy ctx"), lazyTraceLabel);
    defer none_lazy.deinitErr(alloc);
    expect(std.mem.eql(u8, none_lazy.unwrapErr().traceText().?, "lazy ctx")).toBe(true);

    // RancorError boxed & failure variants
    let re = try RancorError.new(alloc, "io err");
    defer re.deinit(alloc);
    expect(re.isBoxed()).toBe(true);
    expect(std.mem.eql(u8, re.message(), "io err")).toBe(true);

    const rf = RancorError.newFailure("ignored");
    expect(rf.isBoxed()).toBe(false);

    // ThinBox and DynThinBox
    let tb = try ThinBox(i32).new(alloc, 123);
    defer tb.deinit(alloc);
    expect(tb.deref().*).toBe(123);

    let dtb = try boxString(alloc, "hello thin box");
    defer dtb.deinit(alloc);
    let buf: std.ArrayList(u8) = .empty;
    defer buf.deinit(alloc);
    try dtb.formatInto(&buf, alloc);
    expect(std.mem.eql(u8, buf.items, "hello thin box")).toBe(true);
    expect(std.mem.eql(u8, NoneError.new().message(), NONE_ERROR_MESSAGE)).toBe(true);
});
