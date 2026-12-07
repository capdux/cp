// 1:1 port of icss-utils/src/replaceSymbols.js
const std = @import("std");
import { CssNode, CssNodeKind, CssRoot, StringMap } from "./ast.cp";
import { replaceValueSymbols } from "./replace_value_symbols.cp";

fn walkAndReplace(allocator: std.mem.Allocator, node: *CssNode, replacements: *const StringMap): !void {
    switch (node.kind) {
        .Decl => {
            if (val := node.value) {
                if (val.len > 0) {
                    const replaced = try replaceValueSymbols(allocator, val, replacements);
                    defer allocator.free(replaced);
                    try node.setValue(allocator, replaced);
                }
            }
        },
        .Rule => {
            if (sel := node.selector) {
                if (sel.len > 0) {
                    const replaced = try replaceValueSymbols(allocator, sel, replacements);
                    defer allocator.free(replaced);
                    try node.setSelector(allocator, replaced);
                }
            }
        },
        .AtRule => {
            if (p := node.params) {
                if (p.len > 0) {
                    const replaced = try replaceValueSymbols(allocator, p, replacements);
                    defer allocator.free(replaced);
                    try node.setParams(allocator, replaced);
                }
            }
        },
    }

    let i: usize = 0;
    while (i < node.nodes.items.len) {
        try walkAndReplace(allocator, &node.nodes.items[i], replacements);
        i += 1;
    }
}

/// Walk all nodes in a CSS AST and replace symbol tokens in declaration values,
/// rule selectors, and at-rule params.
///
/// Mirrors `replaceSymbols(css, replacements)` from `icss-utils@5.1.0`.
pub fn replaceSymbols(allocator: std.mem.Allocator, root: *CssRoot, replacements: *const StringMap): !void {
    let i: usize = 0;
    while (i < root.nodes.items.len) {
        try walkAndReplace(allocator, &root.nodes.items[i], replacements);
        i += 1;
    }
}
