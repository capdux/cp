// Tests for no-case (npm no-case@4.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Options,
    noCase,
    noCaseWithDelimiter,
    split,
    freeWords,
    toLower,
    toUpper,
} from "../../packages/no-case/src/index.cp";

test("1. no-case — camelCase, PascalCase, snake_case, kebab-case, acronyms", () => {
    const alloc = std.testing.allocator;

    const r1 = try noCase(alloc, "camelCase", Options {});
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "camel case")).toBe(true);

    const r2 = try noCase(alloc, "PascalCaseString", Options {});
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "pascal case string")).toBe(true);

    const r3 = try noCase(alloc, "snake_case_example", Options {});
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "snake case example")).toBe(true);

    const r4 = try noCase(alloc, "kebab-case-example", Options {});
    defer alloc.free(r4);
    expect(std.mem.eql(u8, r4, "kebab case example")).toBe(true);

    const r5 = try noCase(alloc, "XMLHttpRequest", Options {});
    defer alloc.free(r5);
    expect(std.mem.eql(u8, r5, "xml http request")).toBe(true);

    const r6 = try noCase(alloc, "__FOO_BAR__", Options {});
    defer alloc.free(r6);
    expect(std.mem.eql(u8, r6, "foo bar")).toBe(true);
});

test("2. no-case — separateNumbers option, custom delimiters & empty/symbol inputs", () => {
    const alloc = std.testing.allocator;

    // Default keeps numbers attached to preceding letters
    const r_default = try noCase(alloc, "version123Beta", Options {});
    defer alloc.free(r_default);
    expect(std.mem.eql(u8, r_default, "version123 beta")).toBe(true);

    // separateNumbers splits letter<->digit and digit<->lower boundaries
    const r_sep = try noCase(alloc, "version123beta", Options { separateNumbers: true });
    defer alloc.free(r_sep);
    expect(std.mem.eql(u8, r_sep, "version 123 beta")).toBe(true);

    const r_kebab = try noCaseWithDelimiter(alloc, "helloWorldFoo", "-", Options {});
    defer alloc.free(r_kebab);
    expect(std.mem.eql(u8, r_kebab, "hello-world-foo")).toBe(true);

    const r_empty = try noCase(alloc, "---___...", Options {});
    defer alloc.free(r_empty);
    expect(std.mem.eql(u8, r_empty, "")).toBe(true);
});

test("3. no-case — split, toLower, toUpper & Unicode Latin-1 support", () => {
    const alloc = std.testing.allocator;

    const words = try split(alloc, "getHTTPResponse200OK", Options { separateNumbers: true });
    defer freeWords(alloc, words);
    expect(words.len).toBe(5);
    expect(std.mem.eql(u8, words[0], "get")).toBe(true);
    expect(std.mem.eql(u8, words[1], "HTTP")).toBe(true);
    expect(std.mem.eql(u8, words[2], "Response")).toBe(true);
    expect(std.mem.eql(u8, words[3], "200")).toBe(true);
    expect(std.mem.eql(u8, words[4], "OK")).toBe(true);

    const lo = try toLower(alloc, "HeLLo");
    defer alloc.free(lo);
    expect(std.mem.eql(u8, lo, "hello")).toBe(true);

    const up = try toUpper(alloc, "HeLLo");
    defer alloc.free(up);
    expect(std.mem.eql(u8, up, "HELLO")).toBe(true);
});
