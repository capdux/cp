// cap/test/testPkgIcssUtils.cp — Tests for icss-utils package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    IcssMode,
    CssNodeKind,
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
    const alloc = std.heap.page_allocator;
    let reps = StringMap.init();
    defer reps.deinit(alloc);
    try reps.put(alloc, "blue", "#0000ff");
    try reps.put(alloc, "$primary", "red");

    const r1 = try replaceValueSymbols(alloc, "1px solid blue", &reps);
    defer alloc.free(r1);
    expect(strEq(r1, "1px solid #0000ff")).toBe(true);

    const r2 = try replaceValueSymbols(alloc, "color: $primary; border: blue", &reps);
    defer alloc.free(r2);
    expect(strEq(r2, "color: red; border: #0000ff")).toBe(true);
});

test("icss-utils: replaceSymbols walks decls, rules, and at-rules", () => {
    const alloc = std.heap.page_allocator;
    let reps = StringMap.init();
    defer reps.deinit(alloc);
    try reps.put(alloc, "foo", "bar_123");
    try reps.put(alloc, "bp", "(min-width: 600px)");

    let root = CssRoot.init();
    defer root.deinit(alloc);

    let r = try CssNode.rule(alloc, ".foo", CssRaws{});
    try r.append(alloc, try CssNode.decl(alloc, "composes", "foo", CssRaws{}));
    try root.append(alloc, r);
    try root.append(alloc, try CssNode.atRule(alloc, "media", "bp", CssRaws{}));

    try replaceSymbols(alloc, &root, &reps);
    expect(strEq(root.nodes.items[0].selector.?, ".bar_123")).toBe(true);
    expect(strEq(root.nodes.items[0].nodes.items[0].value.?, "bar_123")).toBe(true);
    expect(strEq(root.nodes.items[1].params.?, "(min-width: 600px)")).toBe(true);
});

test("icss-utils: extractICSS and createICSSRules round-trip in rule and at-rule modes", () => {
    const alloc = std.heap.page_allocator;

    let imports = ImportsMap.init();
    defer imports.deinit(alloc);
    const g = try imports.getOrCreate(alloc, "./colors.css");
    try g.put(alloc, "i__blue", "blue");

    let exports_map = StringMap.init();
    defer exports_map.deinit(alloc);
    try exports_map.put(alloc, "title", "title_abc");

    let created = try createICSSRules(alloc, &imports, &exports_map, IcssMode.Rule);
    defer {
        let idx: usize = 0;
        while (idx < created.items.len) {
            created.items[idx].deinit(alloc);
            idx += 1;
        }
        created.deinit(alloc);
    }
    expect(created.items.len == 2).toBe(true);
    expect(strEq(created.items[0].selector.?, ":import('./colors.css')")).toBe(true);
    expect(strEq(created.items[1].selector.?, ":export")).toBe(true);

    // Build root and extract with remove_rules = true
    let root = CssRoot.init();
    defer root.deinit(alloc);
    let imp_at = try CssNode.atRule(alloc, "icss-import", "'./theme.css'", CssRaws{});
    try imp_at.append(alloc, try CssNode.decl(alloc, "a", "b", CssRaws{}));
    try root.append(alloc, imp_at);

    let exp_at = try CssNode.atRule(alloc, "icss-export", null, CssRaws{});
    try exp_at.append(alloc, try CssNode.decl(alloc, "x", "y", CssRaws{}));
    try root.append(alloc, exp_at);

    let extracted = try extractICSS(alloc, &root, true, IcssMode.Auto);
    defer extracted.deinit(alloc);
    expect(root.nodes.items.len == 0).toBe(true);
    expect(extracted.icssImports.count() == 1).toBe(true);
    expect(strEq(extracted.icssImports.get("./theme.css").?.get("a").?, "b")).toBe(true);
    expect(strEq(extracted.icssExports.get("x").?, "y")).toBe(true);
});
