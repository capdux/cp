// cap/test/testPkgIcssUtils.cp — Tests for icss-utils package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    IcssMode,
    CssRaws,
    StringMap,
    ImportsMap,
    CssNode,
    CssRoot,
    replaceValueSymbols,
    replaceSymbols,
    extractICSS,
    createICSSRules,
} from "icss-utils";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("icss-utils: replaceValueSymbols replaces tokens and preserves surrounding syntax", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let reps: StringMap = .empty;
    try reps.put(alloc, "blue", "#0000ff");
    try reps.put(alloc, "$primary", "red");

    const r1 = try replaceValueSymbols(alloc, "1px solid blue", &reps);
    expect(strEq(r1, "1px solid #0000ff")).toBe(true);

    const r2 = try replaceValueSymbols(alloc, "color: $primary; border: blue", &reps);
    expect(strEq(r2, "color: red; border: #0000ff")).toBe(true);
});

test("icss-utils: replaceSymbols walks decls, rules, and at-rules", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let reps: StringMap = .empty;
    try reps.put(alloc, "foo", "bar_123");
    try reps.put(alloc, "bp", "(min-width: 600px)");

    let root = CssRoot.init();
    let r = CssNode.rule(".foo", CssRaws{});
    try r.append(alloc, CssNode.decl("composes", "foo", CssRaws{}));
    try root.append(alloc, r);
    try root.append(alloc, CssNode.atRule("media", "bp", CssRaws{}));

    try replaceSymbols(alloc, &root, &reps);
    expect(strEq(root.nodes.items[0].selector.?, ".bar_123")).toBe(true);
    expect(strEq(root.nodes.items[0].nodes.items[0].value.?, "bar_123")).toBe(true);
    expect(strEq(root.nodes.items[1].params.?, "(min-width: 600px)")).toBe(true);
});

test("icss-utils: extractICSS and createICSSRules round-trip in rule and at-rule modes", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let imports: ImportsMap = .empty;
    let aliases: StringMap = .empty;
    try aliases.put(alloc, "i__blue", "blue");
    try imports.put(alloc, "./colors.css", aliases);

    let exports_map: StringMap = .empty;
    try exports_map.put(alloc, "title", "title_abc");

    const created = try createICSSRules(alloc, &imports, &exports_map, IcssMode.Rule);
    expect(created.items.len == 2).toBe(true);
    expect(strEq(created.items[0].selector.?, ":import('./colors.css')")).toBe(true);
    expect(strEq(created.items[1].selector.?, ":export")).toBe(true);

    let root = CssRoot.init();
    let imp_at = CssNode.atRule("icss-import", "'./theme.css'", CssRaws{});
    try imp_at.append(alloc, CssNode.decl("a", "b", CssRaws{}));
    try root.append(alloc, imp_at);

    let exp_at = CssNode.atRule("icss-export", null, CssRaws{});
    try exp_at.append(alloc, CssNode.decl("x", "y", CssRaws{}));
    try root.append(alloc, exp_at);

    let extracted = try extractICSS(alloc, &root, true, IcssMode.Auto);
    expect(root.nodes.items.len == 0).toBe(true);
    expect(extracted.icssImports.count() == 1).toBe(true);
    expect(strEq(extracted.icssImports.get("./theme.css").?.get("a").?, "b")).toBe(true);
    expect(strEq(extracted.icssExports.get("x").?, "y")).toBe(true);
});
