// Tests for randexp (npm/randexp@0.7.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { RandExp, CharRange, randexp } from "randexp";

fn pickMin(a: i64, b: i64): i64 { * = b; return a; }
fn pickMax(a: i64, b: i64): i64 { * = a; return b; }

test("randexp: deterministic generation with literals, classes, quantifiers, alternation, backrefs", () => {
    const alloc = std.testing.allocator;
    let re = RandExp.init("hello [a-c]{2}\\d+", "");
    re.max = 3;
    re.customRandInt = &pickMin;
    const s1 = try re.gen(alloc);
    defer alloc.free(s1);
    expect(s1).toBe("hello aa0");

    re.customRandInt = &pickMax;
    const s2 = try re.gen(alloc);
    defer alloc.free(s2);
    expect(s2).toBe("hello cc9999");

    let re2 = RandExp.init("(foo|bar)-\\1", "");
    re2.customRandInt = &pickMax;
    const s3 = try re2.gen(alloc);
    defer alloc.free(s3);
    expect(s3).toBe("bar-bar");
});

test("randexp: ignoreCase, defaultRange, negated class, and CSPRNG randexp()", () => {
    const alloc = std.testing.allocator;
    let re = RandExp.init("a", "i");
    re.customRandInt = &pickMin;
    const s1 = try re.gen(alloc);
    defer alloc.free(s1);
    expect(s1).toBe("A");

    let re2 = RandExp.init("[^a-y]", "");
    re2.defaultRange = CharRange.init('a', 'z');
    const s2 = try re2.gen(alloc);
    defer alloc.free(s2);
    expect(s2).toBe("z");

    const s3 = try randexp(alloc, "[0-9]{4}-[a-f]{2}", "");
    defer alloc.free(s3);
    expect(s3.len).toBe(7);
    expect(s3[4]).toBe('-');
});
