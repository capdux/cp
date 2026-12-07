// cap/test/testPkgFnName.cp — Tests for fn.name package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ValueKind,
    FnMeta,
    name,
    extractNameFromSource,
    extractTypeTag,
    defaultTypeName,
} from "fn.name";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("fn.name: function declaration and expression names", () => {
    const f1 = FnMeta.fromFunction("foobar", null, "function foobar() {}");
    expect(strEq(name(f1), "foobar")).toBe(true);

    const f2 = FnMeta.fromFunction("bar", null, "function bar() {}");
    expect(strEq(name(f2), "bar")).toBe(true);
});

test("fn.name: displayName override", () => {
    const f = FnMeta.fromFunction("bar", "bro", "function bar() {}");
    expect(strEq(name(f), "bro")).toBe(true);
});

test("fn.name: constructed object instances", () => {
    const inst = FnMeta.fromObject("Bar", null);
    expect(strEq(name(inst), "Bar")).toBe(true);
});

test("fn.name: anonymous functions", () => {
    const anon = FnMeta.anonymous("function () {}");
    expect(strEq(name(anon), "anonymous")).toBe(true);

    const anon2 = FnMeta.anonymous(null);
    expect(strEq(name(anon2), "anonymous")).toBe(true);
});

test("fn.name: non-function values return className", () => {
    const str_val = FnMeta.fromValue(ValueKind.String, "[object String]");
    expect(strEq(name(str_val), "String")).toBe(true);

    const num_val = FnMeta.fromValue(ValueKind.Number, null);
    expect(strEq(name(num_val), "Number")).toBe(true);

    expect(strEq(extractTypeTag("[object Array]"), "Array")).toBe(true);
    expect(strEq(defaultTypeName(ValueKind.Boolean), "Boolean")).toBe(true);
});

test("fn.name: async and generator functions from source", () => {
    expect(strEq(extractNameFromSource("async function hello() {}"), "hello")).toBe(true);
    expect(strEq(extractNameFromSource("function* generator() {}"), "generator")).toBe(true);
    expect(strEq(extractNameFromSource("function () {}"), "anonymous")).toBe(true);

    const async_fn = FnMeta.fromFunction(null, null, "async function hello() {}");
    expect(strEq(name(async_fn), "hello")).toBe(true);
});
