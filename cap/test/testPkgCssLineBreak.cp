// Tests for css-line-break (npm/css-line-break@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LineBreaker, Options, BreakDecision,
    toCodePoints, fromCodePoint, lineBreakAtIndex, inlineBreakOpportunities
} from "css-line-break";

test("css-line-break: toCodePoints and fromCodePoint roundtrip", () => {
    const alloc = std.testing.allocator;
    const cps = try toCodePoints(alloc, "Hello 世界!");
    defer alloc.free(cps);
    expect(cps.len).toBe(9);
    const back = try fromCodePoint(alloc, cps);
    defer alloc.free(back);
    expect(back).toBe("Hello 世界!");
});

test("css-line-break: LineBreaker normal and mandatory breaks", () => {
    const alloc = std.testing.allocator;
    let lb = try LineBreaker.init(alloc, "Hello world\nnext", Options{});
    defer lb.deinit();

    const b1 = lb.next().?;
    const s1 = try b1.slice(alloc);
    defer alloc.free(s1);
    expect(s1).toBe("Hello ");
    expect(b1.required).toBe(false);

    const b2 = lb.next().?;
    const s2 = try b2.slice(alloc);
    defer alloc.free(s2);
    expect(s2).toBe("world\n");
    expect(b2.required).toBe(true);

    const b3 = lb.next().?;
    const s3 = try b3.slice(alloc);
    defer alloc.free(s3);
    expect(s3).toBe("next");
    expect(b3.required).toBe(true);

    expect(lb.next() == null).toBe(true);
});

test("css-line-break: word-break break-all vs keep-all and inlineBreakOpportunities", () => {
    const alloc = std.testing.allocator;
    let lbAll = try LineBreaker.init(alloc, "abc", Options{ wordBreak: .break_all });
    defer lbAll.deinit();
    const a1 = lbAll.next().?;
    const sa1 = try a1.slice(alloc);
    defer alloc.free(sa1);
    expect(sa1).toBe("a");

    let lbKeep = try LineBreaker.init(alloc, "中文", Options{ wordBreak: .keep_all });
    defer lbKeep.deinit();
    const k1 = lbKeep.next().?;
    const sk1 = try k1.slice(alloc);
    defer alloc.free(sk1);
    expect(sk1).toBe("中文");

    const cps = try toCodePoints(alloc, "a b");
    defer alloc.free(cps);
    expect(try lineBreakAtIndex(alloc, cps, 0)).toBe(BreakDecision.not_allowed);
    expect(try lineBreakAtIndex(alloc, cps, 2)).toBe(BreakDecision.allowed);
    expect(try lineBreakAtIndex(alloc, cps, 3)).toBe(BreakDecision.mandatory);

    const opps = try inlineBreakOpportunities(alloc, "a b", Options{});
    defer alloc.free(opps);
    expect(opps).toBe("×a× ÷b!");
});
