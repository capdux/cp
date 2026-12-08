// CSS stylesheet text parser and semantic HTML preset rules for renderkid@3.0.0
const std = @import("std");
import { isSpace } from "cap:ascii";
import { StyleProp, Styles } from "./styles.cp";
import { normalizePropertyName } from "./declaration_types.cp";

/// Parse a CSS stylesheet string (`selector { prop: val; ... }`) and register all rules into `styles`.
pub fn applyCssString(alloc: std.mem.Allocator, styles: *Styles, css: []const u8): !usize {
    let rules_added: usize = 0;
    let i: usize = 0;
    while (i < css.len) {
        // Skip whitespace and /* ... */ comments
        while (i < css.len) {
            if (isSpace(css[i])) {
                i += 1;
            } else if (i + 1 < css.len and css[i] == '/' and css[i + 1] == '*') {
                i += 2;
                while (i + 1 < css.len and !(css[i] == '*' and css[i + 1] == '/')) i += 1;
                if (i + 1 < css.len) i += 2;
            } else {
                break;
            }
        }
        if (i >= css.len) break;

        const brace_open = std.mem.indexOfScalarPos(u8, css, i, '{') orelse break;
        const selector = std.mem.trim(u8, css[i..brace_open], " \t\r\n");
        const brace_close = std.mem.indexOfScalarPos(u8, css, brace_open + 1, '}') orelse css.len;
        const body = css[brace_open + 1 .. brace_close];
        i = if (brace_close < css.len) brace_close + 1 else css.len;

        if (selector.len == 0) continue;

        let prop_list = std.ArrayList(StyleProp).empty;
        defer prop_list.deinit(alloc);

        let decl_it = std.mem.splitScalar(u8, body, ';');
        while (entry := decl_it.next()) {
            const trimmed = std.mem.trim(u8, entry, " \t\r\n");
            if (trimmed.len == 0) continue;
            const colon = std.mem.indexOfScalar(u8, trimmed, ':') orelse continue;
            const raw_prop = std.mem.trim(u8, trimmed[0..colon], " \t\r\n");
            const raw_val = std.mem.trim(u8, trimmed[colon + 1 ..], " \t\r\n");
            if (raw_prop.len == 0 or raw_val.len == 0) continue;
            try prop_list.append(alloc, StyleProp{
                prop: normalizePropertyName(raw_prop),
                val: raw_val,
            });
        }

        if (prop_list.items.len > 0) {
            try styles.setRule(selector, prop_list.items);
            rules_added += 1;
        }
    }
    return rules_added;
}

/// Apply common semantic console HTML defaults (headings, paragraphs, lists, code, quotes).
pub fn applyHtmlDefaults(styles: *Styles): !void {
    const block_only: [1]StyleProp = [ StyleProp{ prop: "display", val: "block" } ];
    try styles.setRule("div, section, article, header, footer, main, pre", &block_only);

    const p_props: [2]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "marginBottom", val: "1" },
    ];
    try styles.setRule("p", &p_props);

    const h1_props: [3]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "color", val: "bright-white" },
        StyleProp{ prop: "marginBottom", val: "1" },
    ];
    try styles.setRule("h1", &h1_props);

    const h2_props: [3]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "color", val: "bright-cyan" },
        StyleProp{ prop: "marginBottom", val: "1" },
    ];
    try styles.setRule("h2", &h2_props);

    const h3_props: [2]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "color", val: "cyan" },
    ];
    try styles.setRule("h3, h4, h5, h6", &h3_props);

    const ul_props: [2]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "marginBottom", val: "1" },
    ];
    try styles.setRule("ul, ol", &ul_props);

    const li_props: [3]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "marginLeft", val: "2" },
        StyleProp{ prop: "bullet", val: "\"*\" grey left" },
    ];
    try styles.setRule("li", &li_props);

    const bq_props: [3]StyleProp = [
        StyleProp{ prop: "display", val: "block" },
        StyleProp{ prop: "marginLeft", val: "2" },
        StyleProp{ prop: "color", val: "grey" },
    ];
    try styles.setRule("blockquote", &bq_props);

    const code_props: [1]StyleProp = [ StyleProp{ prop: "color", val: "yellow" } ];
    try styles.setRule("code", &code_props);

    const strong_props: [1]StyleProp = [ StyleProp{ prop: "color", val: "bright-white" } ];
    try styles.setRule("strong, b", &strong_props);

    const em_props: [1]StyleProp = [ StyleProp{ prop: "color", val: "bright-yellow" } ];
    try styles.setRule("em, i", &em_props);

    const link_props: [1]StyleProp = [ StyleProp{ prop: "color", val: "bright-blue" } ];
    try styles.setRule("a", &link_props);
}
