// 1:1 port of icss-utils/src/extractICSS.js
const std = @import("std");
import { CssNode, CssNodeKind, CssRoot, IcssMode, ImportsMap, StringMap } from "./ast.cp";

/// Result returned by `extractICSS`.
pub struct ExtractedIcss {
    pub icssImports: ImportsMap,
    pub icssExports: StringMap,

    /// Free all owned memory in `icssImports` and `icssExports`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.icssImports.deinit(allocator);
        _.icssExports.deinit(allocator);
    }
}

/// Match `^("[^"]*"|'[^']*'|[^"']+)$`.
/// Returns the matched substring if balanced, or `null` otherwise.
pub fn matchBalancedQuotes(input: []const u8): ([]const u8)? {
    if (input.len == 0) {
        return null;
    }
    if (input[0] == '"') {
        if (input.len < 2 or input[input.len - 1] != '"') {
            return null;
        }
        let i: usize = 1;
        while (i + 1 < input.len) {
            if (input[i] == '"') {
                return null;
            }
            i += 1;
        }
        return input;
    }
    if (input[0] == '\'') {
        if (input.len < 2 or input[input.len - 1] != '\'') {
            return null;
        }
        let i: usize = 1;
        while (i + 1 < input.len) {
            if (input[i] == '\'') {
                return null;
            }
            i += 1;
        }
        return input;
    }
    // Unquoted: must contain neither `"` nor `'`.
    for (ch of input) {
        if (ch == '"' or ch == '\'') {
            return null;
        }
    }
    return input;
}

/// Match `^:import\(("[^"]*"|'[^']*'|[^"']+)\)$` and return the inner path capture.
pub fn matchImportSelector(selector: []const u8): ([]const u8)? {
    if (selector.len < 10) {
        return null;
    }
    if (!std.mem.startsWith(u8, selector, ":import(")) {
        return null;
    }
    if (selector[selector.len - 1] != ')') {
        return null;
    }
    const inner = selector[8 .. selector.len - 1];
    return matchBalancedQuotes(inner);
}

fn stripQuotes(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of raw_path) {
        if (ch != '\'' and ch != '"') {
            try out.append(allocator, ch);
        }
    }
    return out.toOwnedSlice(allocator);
}

fn collectDeclsInto(allocator: std.mem.Allocator, node: *const CssNode, target: *StringMap): !void {
    for (child of node.nodes.items) {
        if (child.kind == CssNodeKind.Decl) {
            const prop = child.prop orelse "";
            const val = child.value orelse "";
            const before = if (b := child.raws.before)
                std.mem.trim(u8, b, " \t\r\n")
            else
                "";

            if (before.len > 0) {
                const full_key = try std.fmt.allocPrint(allocator, "{s}{s}", .{ before, prop });
                defer allocator.free(full_key);
                try target.put(allocator, full_key, val);
            } else {
                try target.put(allocator, prop, val);
            }
        } else {
            try collectDeclsInto(allocator, &child, target);
        }
    }
}

/// Extract `:import(...)` / `:export` rules and `@icss-import` / `@icss-export` at-rules
/// from a CSS AST root.
///
/// Mirrors `extractICSS(css, removeRules = true, mode = "auto")` from `icss-utils@5.1.0`.
pub fn extractICSS(allocator: std.mem.Allocator, root: *CssRoot, remove_rules: bool, mode: IcssMode): !ExtractedIcss {
    let result = ExtractedIcss{
        .icssImports = ImportsMap.init(),
        .icssExports = StringMap.init(),
    };
    errdefer result.deinit(allocator);

    let i: usize = 0;
    while (i < root.nodes.items.len) {
        let node = &root.nodes.items[i];

        if (node.kind == CssNodeKind.Rule and mode != IcssMode.AtRule) {
            if (sel := node.selector) {
                if (sel.len >= 7 and std.mem.eql(u8, sel[0..7], ":import")) {
                    if (matched_path := matchImportSelector(sel)) {
                        const unquoted = try stripQuotes(allocator, matched_path);
                        defer allocator.free(unquoted);
                        const group = try result.icssImports.getOrCreate(allocator, unquoted);
                        try collectDeclsInto(allocator, node, group);
                        if (remove_rules) {
                            node.remove();
                        }
                    }
                }
                if (std.mem.eql(u8, sel, ":export")) {
                    try collectDeclsInto(allocator, node, &result.icssExports);
                    if (remove_rules) {
                        node.remove();
                    }
                }
            }
        }

        if (node.kind == CssNodeKind.AtRule and mode != IcssMode.Rule) {
            if (n := node.name) {
                if (std.mem.eql(u8, n, "icss-import")) {
                    if (p := node.params) {
                        if (matched_path := matchBalancedQuotes(p)) {
                            const unquoted = try stripQuotes(allocator, matched_path);
                            defer allocator.free(unquoted);
                            const group = try result.icssImports.getOrCreate(allocator, unquoted);
                            try collectDeclsInto(allocator, node, group);
                            if (remove_rules) {
                                node.remove();
                            }
                        }
                    }
                }
                if (std.mem.eql(u8, n, "icss-export")) {
                    try collectDeclsInto(allocator, node, &result.icssExports);
                    if (remove_rules) {
                        node.remove();
                    }
                }
            }
        }

        i += 1;
    }

    if (remove_rules) {
        root.compactRemoved(allocator);
    }

    return result;
}
