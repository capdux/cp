// cap/test/testPkgFnName.cp — Tests for fn.name package
const std = @import("std");
import { test, expect } from "cap:test";
import { FnMeta, name, extractNameFromSource, extractTypeTag } from "fn.name";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("fn.name: function declaration and expression names", () => {
    const f1 = FnMeta{ .fnName = "foobar", .constructorName = "Function", .source = "function foobar() {}" };
    expect(strEq(name(f1), "foobar")).toBe(true);
    const f2 = FnMeta{ .fnName = "bar", .constructorName = "Function", .source = "function bar() {}" };
    expect(strEq(name(f2), "bar")).toBe(true);
});

test("fn.name: displayName override", () => {
    const f = FnMeta{ .fnName = "bar", .displayName = "bro", .constructorName = "Function", .source = "function bar() {}" };
    expect(strEq(name(f), "bro")).toBe(true);
});

test("fn.name: constructed object instances", () => {
    const inst = FnMeta{ .constructorName = "Bar", .typeTag = "[object Object]" };
    expect(strEq(name(inst), "Bar")).toBe(true);
});

test("fn.name: anonymous functions", () => {
    const anon = FnMeta{ .fnName = "", .source = "function () {}" };
    expect(strEq(name(anon), "anonymous")).toBe(true);
    const anon2 = FnMeta{ .fnName = "" };
    expect(strEq(name(anon2), "anonymous")).toBe(true);
});

test("fn.name: non-function values return className", () => {
    const str_val = FnMeta{ .typeTag = "[object String]" };
    expect(strEq(name(str_val), "String")).toBe(true);
    const num_val = FnMeta{ .typeTag = "Number" };
    expect(strEq(name(num_val), "Number")).toBe(true);
    expect(strEq(extractTypeTag("[object Array]"), "Array")).toBe(true);
});

test("fn.name: async and generator functions from source", () => {
    expect(strEq(extractNameFromSource("async function hello() {}"), "hello")).toBe(true);
    expect(strEq(extractNameFromSource("function* generator() {}"), "generator")).toBe(true);
    expect(strEq(extractNameFromSource("function () {}"), "anonymous")).toBe(true);
    const async_fn = FnMeta{ .source = "async function hello() {}" };
    expect(strEq(name(async_fn), "hello")).toBe(true);
});
