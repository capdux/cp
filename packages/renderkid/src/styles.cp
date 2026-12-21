// CSS Selector engine, Rule, StyleSheet, and Styles manager for renderkid@3.0.0
// (port of Selector.js, Rule.js, StyleSheet.js, Styles.js)
const std = @import("std");
import { strEq, eqIgnoreCase, isAlpha, isSpace } from "cap:ascii";
import { DomNodeType } from "dom-converter";
import { RkNode, getCols } from "./tools.cp";
import { DeclarationBlock, MixedDeclarationSet } from "./declarations.cp";

pub struct StyleProp {
    prop: []const u8,
    val: []const u8,
}

/// Match a single compound simple selector (e.g. `*`, `div`, `.card`, `#main`, `li.active#first`) against `node`.
fn matchSimpleSelector(node: *const RkNode, sel: []const u8): bool {
    if (node.node_type != .Tag) return false;
    const s = std.mem.trim(u8, sel, " \t\r\n");
    if (s.len == 0) return false;
    if (strEq(s, "*")) return true;

    let i: usize = 0;
    // Optional tag name prefix
    if (s[i] != '.' and s[i] != '#') {
        const start = i;
        while (i < s.len and s[i] != '.' and s[i] != '#') i += 1;
        const tag = s[start..i];
        if (!strEq(tag, "*") and !eqIgnoreCase(node.name, tag)) return false;
    }

    // Subsequent .class and #id parts
    while (i < s.len) {
        const kind = s[i];
        i += 1;
        const start = i;
        while (i < s.len and s[i] != '.' and s[i] != '#') i += 1;
        const ident = s[start..i];
        if (kind == '#') {
            const node_id = node.id orelse return false;
            if (!strEq(node_id, ident)) return false;
        } else if (kind == '.') {
            if (!node.hasClass(ident)) return false;
        }
    }
    return true;
}

/// Match a single selector chain (supporting descendant `a b` and direct-child `a > b` combinators).
fn matchSingleChain(node: *const RkNode, chain: []const u8): bool {
    // Tokenize into parts and combinators (`>` vs whitespace)
    let parts: [16][]const u8 = undefined;
    let direct: [16]bool = undefined;
    let count: usize = 0;

    let i: usize = 0;
    let next_direct = false;
    while (i < chain.len) {
        while (i < chain.len and isSpace(chain[i])) i += 1;
        if (i >= chain.len) break;
        if (chain[i] == '>') {
            next_direct = true;
            i += 1;
            continue;
        }
        const start = i;
        while (i < chain.len and !isSpace(chain[i]) and chain[i] != '>') i += 1;
        if (count < 16) {
            parts[count] = chain[start..i];
            direct[count] = next_direct;
            count += 1;
        }
        next_direct = false;
    }
    if (count == 0) return false;

    // Rightmost part must match `node`
    if (!matchSimpleSelector(node, parts[count - 1])) return false;

    let cur_opt: (*const RkNode)? = node.parent;
    let idx: usize = count - 1;
    while (idx > 0) {
        const require_direct = direct[idx];
        idx -= 1;
        const target = parts[idx];

        if (require_direct) {
            const p = cur_opt orelse return false;
            if (!matchSimpleSelector(p, target)) return false;
            cur_opt = p.parent;
        } else {
            let matched = false;
            while (p := cur_opt) {
                cur_opt = p.parent;
                if (matchSimpleSelector(p, target)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) return false;
        }
    }
    return true;
}

pub struct Selector {
    text: []u8,
    priority: i64,

    pub static fn init(alloc: std.mem.Allocator, text: []const u8): !Selector {
        return Selector{
            text: try unsafe { alloc.dupe(u8, text) },
            priority: calculatePriority(text),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }

    /// Calculate RenderKid CSS selector specificity (`#` -> 100, alpha tokens -> 2, `*` -> 1).
    pub static fn calculatePriority(text: []const u8): i64 {
        let prio: i64 = 0;
        let i: usize = 0;
        while (i < text.len) {
            const c = text[i];
            if (c == '#') {
                prio += 100;
                i += 1;
            } else if (c == '*') {
                prio += 1;
                i += 1;
            } else if (isAlpha(c)) {
                prio += 2;
                while (i < text.len and isAlpha(text[i])) i += 1;
            } else {
                i += 1;
            }
        }
        return prio;
    }

    /// Test whether this selector matches `node` (supports comma-separated selector lists).
    pub fn matches(node: *const RkNode): bool {
        let it = std.mem.splitScalar(u8, _.text, ',');
        while (part := it.next()) {
            const trimmed = std.mem.trim(u8, part, " \t\r\n");
            if (trimmed.len > 0 and matchSingleChain(node, trimmed)) return true;
        }
        return false;
    }
}

pub struct Rule {
    selector: Selector,
    styles: DeclarationBlock,

    pub static fn init(alloc: std.mem.Allocator, selector_text: []const u8): !*Rule {
        let r = try unsafe { alloc.create(Rule) };
        errdefer { unsafe { alloc.destroy(r); } }
        r.* = Rule{
            selector: try Selector.init(alloc, selector_text),
            styles: DeclarationBlock.init(alloc),
        };
        return r;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.selector.deinit(alloc);
        _.styles.deinit();
    }

    pub fn setStyles(*_, props: []const StyleProp): !void {
        for (i of 0..props.len) {
            try _.styles.setRule(props[i].prop, props[i].val, _.selector.priority);
        }
    }
}

pub struct StyleSheet {
    alloc: std.mem.Allocator,
    rules: std.ArrayList(*Rule),

    pub static fn init(alloc: std.mem.Allocator): StyleSheet {
        return StyleSheet{
            alloc: alloc,
            rules: std.ArrayList(*Rule).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.rules.items.len) {
            _.rules.items[i].deinit(_.alloc);
            unsafe { _.alloc.destroy(_.rules.items[i]); }
        }
        _.rules.deinit(_.alloc);
    }

    /// Add or update a selector rule (splitting comma-separated selectors into individual rules).
    pub fn setRule(*_, selector_text: []const u8, props: []const StyleProp): !void {
        let it = std.mem.splitScalar(u8, selector_text, ',');
        while (part := it.next()) {
            const trimmed = std.mem.trim(u8, part, " \t\r\n");
            if (trimmed.len == 0) continue;
            let target_rule: (*Rule)? = null;
            for (i of 0.._.rules.items.len) {
                if (strEq(_.rules.items[i].selector.text, trimmed)) {
                    target_rule = _.rules.items[i];
                    break;
                }
            }
            if (existing := target_rule) {
                try existing.setStyles(props);
            } else {
                const r = try Rule.init(_.alloc, trimmed);
                try r.setStyles(props);
                try _.rules.append(_.alloc, r);
            }
        }
    }

    /// Mix all matching rules for `node` into `out_set`.
    pub fn applyMatchingRules(node: *const RkNode, out_set: *MixedDeclarationSet): !void {
        for (i of 0.._.rules.items.len) {
            const r = _.rules.items[i];
            if (r.selector.matches(node)) {
                try out_set.mixBlock(&r.styles, r.selector.priority);
            }
        }
    }
}

/// Top-level style manager combining RenderKid default rules with user-defined rules.
pub struct Styles {
    alloc: std.mem.Allocator,
    default_styles: StyleSheet,
    user_styles: StyleSheet,

    pub static fn init(alloc: std.mem.Allocator, terminal_width: usize): !Styles {
        let st = Styles{
            alloc: alloc,
            default_styles: StyleSheet.init(alloc),
            user_styles: StyleSheet.init(alloc),
        };
        errdefer st.deinit();

        const star_props: [1]StyleProp = [ StyleProp{ prop: "display", val: "inline" } ];
        try st.default_styles.setRule("*", &star_props);

        const w_str = try std.fmt.allocPrint(alloc, "{d} !important", .{ terminal_width });
        defer { unsafe { alloc.free(w_str); } }
        const body_props: [4]StyleProp = [
            StyleProp{ prop: "background", val: "none" },
            StyleProp{ prop: "color", val: "white" },
            StyleProp{ prop: "display", val: "block" },
            StyleProp{ prop: "width", val: w_str },
        ];
        try st.default_styles.setRule("body", &body_props);
        return st;
    }

    pub fn deinit(*_) {
        _.default_styles.deinit();
        _.user_styles.deinit();
    }

    pub fn setRule(*_, selector: []const u8, props: []const StyleProp): !void {
        try _.user_styles.setRule(selector, props);
    }

    /// Compute the cascaded `MixedDeclarationSet` for `node`.
    pub fn getStyleFor(node: *const RkNode): !MixedDeclarationSet {
        let mixed = MixedDeclarationSet.init(_.alloc);
        errdefer mixed.deinit();
        try _.default_styles.applyMatchingRules(node, &mixed);
        try _.user_styles.applyMatchingRules(node, &mixed);
        return mixed;
    }
}
