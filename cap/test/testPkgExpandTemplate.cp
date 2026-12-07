// cap/test/testPkgExpandTemplate.cp — Tests for expand-template package
const std = @import("std");
import { test, expect } from "cap:test";
import { TemplateValue, TemplateExpander, expandTemplate } from "expand-template";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("expand-template: default {} placeholders and repeated keys", () => {
    const alloc = std.heap.page_allocator;
    const expander = TemplateExpander.init("");
    expect(strEq(expander.left, "{")).toBe(true);
    expect(strEq(expander.right, "}")).toBe(true);

    const vals: [2]TemplateValue = [
        TemplateValue{ .key = "foo", .value = "BAR" },
        TemplateValue{ .key = "bar", .value = "FOO" },
    ];
    const r1 = try expander.expand(alloc, "{foo}/{bar}", vals[0..2]);
    defer alloc.free(r1);
    expect(strEq(r1, "BAR/FOO")).toBe(true);

    const one: [1]TemplateValue = [TemplateValue{ .key = "foo", .value = "FOO" }];
    const r2 = try expander.expand(alloc, "{foo}{foo}{foo}", one[0..1]);
    defer alloc.free(r2);
    expect(strEq(r2, "FOOFOOFOO")).toBe(true);
});

test("expand-template: custom separators and longer separators", () => {
    const alloc = std.heap.page_allocator;
    const vals: [2]TemplateValue = [
        TemplateValue{ .key = "foo", .value = "BAR" },
        TemplateValue{ .key = "bar", .value = "FOO" },
    ];

    const r1 = try expandTemplate(alloc, "[foo]/[bar]", vals[0..2], "[]");
    defer alloc.free(r1);
    expect(strEq(r1, "BAR/FOO")).toBe(true);

    const r2 = try expandTemplate(alloc, "[[foo]]/[[bar]]", vals[0..2], "[[]]");
    defer alloc.free(r2);
    expect(strEq(r2, "BAR/FOO")).toBe(true);
});

test("expand-template: whitespace-insensitive and dollar escape", () => {
    const alloc = std.heap.page_allocator;
    const v_foo: [1]TemplateValue = [TemplateValue{ .key = "foo", .value = "FOO" }];
    const r1 = try expandTemplate(alloc, "[ foo ][ foo  ][ foo]", v_foo[0..1], "[]");
    defer alloc.free(r1);
    expect(strEq(r1, "FOOFOOFOO")).toBe(true);

    const dollars: [5][]const u8 = ["$", "$&", "$`", "$'", "$0"];
    let i: usize = 0;
    while (i < dollars.len) {
        const dv: [1]TemplateValue = [TemplateValue{ .key = "foo", .value = dollars[i] }];
        const res = try expandTemplate(alloc, "before {foo} after", dv[0..1], "{}");
        defer alloc.free(res);
        const exp = try std.fmt.allocPrint(alloc, "before {s} after", .{dollars[i]});
        defer alloc.free(exp);
        expect(strEq(res, exp)).toBe(true);
        i += 1;
    }
});
