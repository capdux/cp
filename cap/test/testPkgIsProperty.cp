// Tests for is-property (npm/is-property@1.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { isProperty, isIdentifierStart, isIdentifierPart } from "is-property";

test("is-property: valid ASCII property names", () => {
    expect(isProperty("foo")).toBe(true);
    expect(isProperty("bar_baz")).toBe(true);
    expect(isProperty("$")).toBe(true);
    expect(isProperty("_")).toBe(true);
    expect(isProperty("$foo_123")).toBe(true);
    expect(isProperty("A0")).toBe(true);
});

test("is-property: invalid property names", () => {
    expect(isProperty("")).toBe(false);
    expect(isProperty("0")).toBe(false);
    expect(isProperty("1abc")).toBe(false);
    expect(isProperty("foo-bar")).toBe(false);
    expect(isProperty("foo bar")).toBe(false);
    expect(isProperty("foo.bar")).toBe(false);
    expect(isProperty("a+b")).toBe(false);
});

test("is-property: Unicode identifier start and part", () => {
    expect(isProperty("caf\xc3\xa9")).toBe(true); // café
    expect(isProperty("\xcf\x80")).toBe(true); // π
    expect(isProperty("\xe4\xb8\xad\xe6\x96\x87")).toBe(true); // 中文
    expect(isProperty("\xe4\xb8\xad123")).toBe(true);
    expect(isIdentifierStart(0x03C0)).toBe(true);
    expect(isIdentifierStart(0x0030)).toBe(false);
    expect(isIdentifierPart(0x0030)).toBe(true);
    expect(isIdentifierPart(0x200C)).toBe(true);
    expect(isIdentifierStart(0x200C)).toBe(false);
});
