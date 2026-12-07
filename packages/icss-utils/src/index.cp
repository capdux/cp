// Source: npm/icss-utils@5.1.0 (https://github.com/css-modules/icss-utils, ISC) | Upstream LOC: 194 -> CP LOC: 218 (112.4%)
// ICSS (Interoperable CSS) utilities: replaceValueSymbols, replaceSymbols, extractICSS, createICSSRules.
const std = @import("std");

pub enum IcssMode { Auto, Rule, AtRule }
pub enum CssNodeKind { Rule, AtRule, Decl }
pub struct CssRaws { pub before: ([]const u8)? = null, pub after: ([]const u8)? = null }

pub const StringMap = std.StringArrayHashMap([]const u8);
pub const ImportsMap = std.StringArrayHashMap(StringMap);

pub struct CssNode {
    pub kind: CssNodeKind,
    pub selector: ([]const u8)? = null,
    pub name: ([]const u8)? = null,
    pub params: ([]const u8)? = null,
    pub prop: ([]const u8)? = null,
    pub value: ([]const u8)? = null,
    pub raws: CssRaws = CssRaws{},
    pub nodes: std.ArrayList(CssNode) = .empty,
    pub removed: bool = false,

    pub static fn decl(prop: []const u8, value: []const u8, raws: CssRaws): CssNode {
        return CssNode{ .kind = CssNodeKind.Decl, .prop = prop, .value = value, .raws = raws };
    }
    pub static fn rule(selector: []const u8, raws: CssRaws): CssNode {
        return CssNode{ .kind = CssNodeKind.Rule, .selector = selector, .raws = raws };
    }
    pub static fn atRule(name: []const u8, params: ([]const u8)?, raws: CssRaws): CssNode {
        return CssNode{ .kind = CssNodeKind.AtRule, .name = name, .params = params, .raws = raws };
    }
    pub fn append(*_, allocator: std.mem.Allocator, child: CssNode): !void {
        try _.nodes.append(allocator, child);
    }
}

pub struct CssRoot {
    pub nodes: std.ArrayList(CssNode) = .empty,

    pub static fn init(): CssRoot { return CssRoot{}; }
    pub fn append(*_, allocator: std.mem.Allocator, node: CssNode): !void { try _.nodes.append(allocator, node); }
    pub fn compactRemoved(*_) {
        let w: usize = 0;
        let r: usize = 0;
        while (r < _.nodes.items.len) {
            if (!_.nodes.items[r].removed) {
                if (w != r) _.nodes.items[w] = _.nodes.items[r];
                w += 1;
            }
            r += 1;
        }
        _.nodes.items.len = w;
    }
}

pub struct ExtractedIcss {
    pub icssImports: ImportsMap,
    pub icssExports: StringMap,
}

fn isWordOrDash(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_' or ch == '-';
}

/// Replace ICSS symbol tokens matching `/[$]?[\w-]+/g` in `value` using `replacements`.
pub fn replaceValueSymbols(allocator: std.mem.Allocator, value: []const u8, replacements: *const StringMap): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < value.len) {
        const start = i;
        let has_dollar = false;
        if (value[i] == '$' and i + 1 < value.len and isWordOrDash(value[i + 1])) {
            has_dollar = true;
            i += 1;
        }
        if (has_dollar or isWordOrDash(value[i])) {
            while (i < value.len and isWordOrDash(value[i])) i += 1;
            const token = value[start..i];
            const rep = replacements.get(token);
            try out.appendSlice(allocator, if (rep != null and rep.?.len > 0) rep.? else token);
        } else {
            try out.append(allocator, value[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

fn walkAndReplace(allocator: std.mem.Allocator, node: *CssNode, replacements: *const StringMap): !void {
    switch (node.kind) {
        .Decl => { if (v := node.value) { if (v.len > 0) node.value = try replaceValueSymbols(allocator, v, replacements); } },
        .Rule => { if (s := node.selector) { if (s.len > 0) node.selector = try replaceValueSymbols(allocator, s, replacements); } },
        .AtRule => { if (p := node.params) { if (p.len > 0) node.params = try replaceValueSymbols(allocator, p, replacements); } },
    }
    let i: usize = 0;
    while (i < node.nodes.items.len) {
        try walkAndReplace(allocator, &node.nodes.items[i], replacements);
        i += 1;
    }
}

/// Walk all nodes in a CSS AST and replace symbol tokens in decl values, rule selectors, and at-rule params.
pub fn replaceSymbols(allocator: std.mem.Allocator, root: *CssRoot, replacements: *const StringMap): !void {
    let i: usize = 0;
    while (i < root.nodes.items.len) {
        try walkAndReplace(allocator, &root.nodes.items[i], replacements);
        i += 1;
    }
}

/// Match `^("[^"]*"|'[^']*'|[^"']+)$`.
pub fn matchBalancedQuotes(input: []const u8): ([]const u8)? {
    if (input.len == 0) return null;
    if (input[0] == '"' or input[0] == '\'') {
        if (input.len < 2 or input[input.len - 1] != input[0]) return null;
        if (std.mem.indexOfScalar(u8, input[1 .. input.len - 1], input[0]) != null) return null;
        return input;
    }
    if (std.mem.indexOfAny(u8, input, "\"'") != null) return null;
    return input;
}

/// Match `^:import\(("[^"]*"|'[^']*'|[^"']+)\)$` and return the inner path capture.
pub fn matchImportSelector(selector: []const u8): ([]const u8)? {
    if (selector.len < 10 or !std.mem.startsWith(u8, selector, ":import(") or selector[selector.len - 1] != ')') return null;
    return matchBalancedQuotes(selector[8 .. selector.len - 1]);
}

fn stripQuotes(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    for (ch of raw) { if (ch != '\'' and ch != '"') try out.append(allocator, ch); }
    return out.toOwnedSlice(allocator);
}

fn collectDeclsInto(allocator: std.mem.Allocator, node: *const CssNode, target: *StringMap): !void {
    for (child of node.nodes.items) {
        if (child.kind == CssNodeKind.Decl) {
            const prop = child.prop orelse "";
            const val = child.value orelse "";
            const before = if (b := child.raws.before) std.mem.trim(u8, b, " \t\r\n") else "";
            const key = if (before.len > 0) try std.fmt.allocPrint(allocator, "{s}{s}", .{ before, prop }) else prop;
            try target.put(key, val);
        } else {
            try collectDeclsInto(allocator, &child, target);
        }
    }
}

fn extractImportGroup(allocator: std.mem.Allocator, imports: *ImportsMap, node: *CssNode, matched: []const u8, remove_rules: bool): !void {
    const unquoted = try stripQuotes(allocator, matched);
    const gop = try imports.getOrPut(unquoted);
    if (!gop.found_existing) gop.value_ptr.* = StringMap.init(allocator);
    try collectDeclsInto(allocator, node, gop.value_ptr);
    if (remove_rules) node.removed = true;
}

/// Extract `:import(...)` / `:export` rules and `@icss-import` / `@icss-export` at-rules from a CSS AST root.
pub fn extractICSS(allocator: std.mem.Allocator, root: *CssRoot, remove_rules: bool, mode: IcssMode): !ExtractedIcss {
    let result = ExtractedIcss{ .icssImports = ImportsMap.init(allocator), .icssExports = StringMap.init(allocator) };
    let i: usize = 0;
    while (i < root.nodes.items.len) {
        let node = &root.nodes.items[i];
        if (node.kind == CssNodeKind.Rule and mode != IcssMode.AtRule) {
            if (sel := node.selector) {
                if (std.mem.startsWith(u8, sel, ":import")) {
                    if (m := matchImportSelector(sel)) try extractImportGroup(allocator, &result.icssImports, node, m, remove_rules);
                } else if (std.mem.eql(u8, sel, ":export")) {
                    try collectDeclsInto(allocator, node, &result.icssExports);
                    if (remove_rules) node.removed = true;
                }
            }
        } else if (node.kind == CssNodeKind.AtRule and mode != IcssMode.Rule) {
            if (n := node.name) {
                if (std.mem.eql(u8, n, "icss-import")) {
                    if (p := node.params) {
                        if (m := matchBalancedQuotes(p)) try extractImportGroup(allocator, &result.icssImports, node, m, remove_rules);
                    }
                } else if (std.mem.eql(u8, n, "icss-export")) {
                    try collectDeclsInto(allocator, node, &result.icssExports);
                    if (remove_rules) node.removed = true;
                }
            }
        }
        i += 1;
    }
    if (remove_rules) root.compactRemoved();
    return result;
}

/// Create PostCSS-compatible ICSS `:import` / `:export` (or `@icss-import` / `@icss-export`) AST nodes.
pub fn createICSSRules(allocator: std.mem.Allocator, imports: *const ImportsMap, exports_map: *const StringMap, mode: IcssMode): !std.ArrayList(CssNode) {
    let rules: std.ArrayList(CssNode) = .empty;
    const use_rule = (mode != IcssMode.AtRule);
    let imp_it = imports.iterator();
    while (entry := imp_it.next()) {
        const aliases = entry.value_ptr.*;
        const after_raw: []const u8 = if (aliases.count() > 0) "\n" else "";
        let rule_node = if (use_rule)
            CssNode.rule(try std.fmt.allocPrint(allocator, ":import('{s}')", .{entry.key_ptr.*}), CssRaws{ .after = after_raw })
        else
            CssNode.atRule("icss-import", try std.fmt.allocPrint(allocator, "'{s}'", .{entry.key_ptr.*}), CssRaws{ .after = after_raw });
        let al_it = aliases.iterator();
        while (al := al_it.next()) {
            try rule_node.append(allocator, CssNode.decl(al.key_ptr.*, al.value_ptr.*, CssRaws{ .before = "\n  " }));
        }
        try rules.append(allocator, rule_node);
    }
    if (exports_map.count() > 0) {
        let exp_node = if (use_rule) CssNode.rule(":export", CssRaws{ .after = "\n" }) else CssNode.atRule("icss-export", null, CssRaws{ .after = "\n" });
        let ex_it = exports_map.iterator();
        while (ex := ex_it.next()) {
            try exp_node.append(allocator, CssNode.decl(ex.key_ptr.*, ex.value_ptr.*, CssRaws{ .before = "\n  " }));
        }
        try rules.append(allocator, exp_node);
    }
    return rules;
}
