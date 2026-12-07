// 1:1 port of icss-utils/src/createICSSRules.js
const std = @import("std");
import { CssNode, CssRaws, IcssMode, ImportsMap, StringMap } from "./ast.cp";

fn createImportsInto(
    allocator: std.mem.Allocator,
    imports: *const ImportsMap,
    mode: IcssMode,
    out: *std.ArrayList(CssNode),
): !void {
    const use_rule = (mode != IcssMode.AtRule);

    for (group of imports.groups.items) {
        const has_decls = group.aliases.entries.items.len > 0;
        const after_raw: []const u8 = if (has_decls) "\n" else "";

        let rule_node = if (use_rule) blk: {
            const sel = try std.fmt.allocPrint(allocator, ":import('{s}')", .{group.path});
            defer allocator.free(sel);
            break :blk try CssNode.rule(allocator, sel, CssRaws{ .after = after_raw });
        } else blk: {
            const params = try std.fmt.allocPrint(allocator, "'{s}'", .{group.path});
            defer allocator.free(params);
            break :blk try CssNode.atRule(allocator, "icss-import", params, CssRaws{ .after = after_raw });
        };
        errdefer rule_node.deinit(allocator);

        if (has_decls) {
            for (entry of group.aliases.entries.items) {
                const decl_node = try CssNode.decl(
                    allocator,
                    entry.key,
                    entry.value,
                    CssRaws{ .before = "\n  " },
                );
                try rule_node.append(allocator, decl_node);
            }
        }

        try out.append(allocator, rule_node);
    }
}

fn createExportsInto(
    allocator: std.mem.Allocator,
    exports_map: *const StringMap,
    mode: IcssMode,
    out: *std.ArrayList(CssNode),
): !void {
    if (exports_map.entries.items.len == 0) {
        return;
    }

    const use_rule = (mode != IcssMode.AtRule);
    let rule_node = if (use_rule)
        try CssNode.rule(allocator, ":export", CssRaws{ .after = "\n" })
    else
        try CssNode.atRule(allocator, "icss-export", null, CssRaws{ .after = "\n" });
    errdefer rule_node.deinit(allocator);

    for (entry of exports_map.entries.items) {
        const decl_node = try CssNode.decl(
            allocator,
            entry.key,
            entry.value,
            CssRaws{ .before = "\n  " },
        );
        try rule_node.append(allocator, decl_node);
    }

    try out.append(allocator, rule_node);
}

/// Create PostCSS-compatible ICSS `:import` / `:export` (or `@icss-import` / `@icss-export`)
/// AST nodes from `imports` and `exports_map`.
///
/// Mirrors `createICSSRules(imports, exports, postcss, mode = "rule")` from `icss-utils@5.1.0`.
pub fn createICSSRules(
    allocator: std.mem.Allocator,
    imports: *const ImportsMap,
    exports_map: *const StringMap,
    mode: IcssMode,
): !std.ArrayList(CssNode) {
    let rules: std.ArrayList(CssNode) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < rules.items.len) {
            rules.items[i].deinit(allocator);
            i += 1;
        }
        rules.deinit(allocator);
    }

    try createImportsInto(allocator, imports, mode, &rules);
    try createExportsInto(allocator, exports_map, mode, &rules);
    return rules;
}
