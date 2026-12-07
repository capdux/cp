// cap/test/testPkgExpandTemplate.cp — Tests for expand-template package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    DEFAULT_SEP,
    ExpandOptions,
    TemplateValue,
    TemplateExpander,
    createExpander,
    expandTemplate,
} from "expand-template";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("expand-template: default {} placeholders and repeated keys", () => {
    const alloc = std.heap.page_allocator;
    const expander = createExpander(null);
    expect(strEq(DEFAULT_SEP, "{}")).toBe(true);
    expect(strEq(expander.leftSep(), "{")).toBe(true);
    expect(strEq(expander.rightSep(), "}")).toBe(true);

    const vals: [2]TemplateValue = [
        TemplateValue{ .key = "foo", .value = "BAR" },
        TemplateValue{ .key = "bar", .value = "FOO" },
    ];
    const r1 = try expander.expand(alloc, "{foo}/{bar}", vals[0..2]);
    defer alloc.free(r1);
    expect(strEq(r1, "BAR/FOO")).toBe(true);

    const r2 = try expander.expandOne(alloc, "{foo}{foo}{foo}", "foo", "FOO");
    defer alloc.free(r2);
    expect(strEq(r2, "FOOFOOFOO")).toBe(true);
});

test("expand-template: custom separators and longer separators", () => {
    const alloc = std.heap.page_allocator;

    const vals: [2]TemplateValue = [
        TemplateValue{ .key = "foo", .value = "BAR" },
        TemplateValue{ .key = "bar", .value = "FOO" },
    ];

    const r1 = try expandTemplate(alloc, "[foo]/[bar]", vals[0..2], ExpandOptions{ .sep = "[]" });
    defer alloc.free(r1);
    expect(strEq(r1, "BAR/FOO")).toBe(true);

    const r2 = try expandTemplate(alloc, "[[foo]]/[[bar]]", vals[0..2], ExpandOptions{ .sep = "[[]]" });
    defer alloc.free(r2);
    expect(strEq(r2, "BAR/FOO")).toBe(true);
});

test("expand-template: whitespace-insensitive and dollar escape", () => {
    const alloc = std.heap.page_allocator;

    const ws_exp = TemplateExpander.init(ExpandOptions{ .sep = "[]" });
    const r1 = try ws_exp.expandOne(alloc, "[ foo ][ foo  ][ foo]", "foo", "FOO");
    defer alloc.free(r1);
    expect(strEq(r1, "FOOFOOFOO")).toBe(true);

    const def_exp = TemplateExpander.init(null);
    const d1 = try def_exp.expandOne(alloc, "before {foo} after", "foo", "$");
    defer alloc.free(d1);
    expect(strEq(d1, "before $ after")).toBe(true);

    const d2 = try def_exp.expandOne(alloc, "before {foo} after", "foo", "$&");
    defer alloc.free(d2);
    expect(strEq(d2, "before $& after")).toBe(true);

    const d3 = try def_exp.expandOne(alloc, "before {foo} after", "foo", "$`");
    defer alloc.free(d3);
    expect(strEq(d3, "before $` after")).toBe(true);

    const d4 = try def_exp.expandOne(alloc, "before {foo} after", "foo", "$'");
    defer alloc.free(d4);
    expect(strEq(d4, "before $' after")).toBe(true);

    const d5 = try def_exp.expandOne(alloc, "before {foo} after", "foo", "$0");
    defer alloc.free(d5);
    expect(strEq(d5, "before $0 after")).toBe(true);
});
