// CSS Stylesheet Parser, Specificity, Style Cascade, Color Converter & Numeric/List Cleaners
// Ported from svgo@4.1.0 lib/style.js, plugins/minifyStyles.js, plugins/inlineStyles.js,
// plugins/convertStyleToAttrs.js, plugins/convertColors.js, plugins/cleanupNumericValues.js,
// and plugins/cleanupListOfValues.js

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isSpace, isDigit, isHexDigit, eqIgnoreCase, toLowerByte } from "cap:ascii";
import { XastDoc, NO_NODE, matches } from "./xast.cp";
import { roundFloat, formatCompactFloat } from "./path_parser.cp";
import {
    isInheritableAttr,
    isPresentationAttr,
    isColorProp,
    lookupColorNameToHex,
    lookupHexToShortColorName,
} from "./collections_attrs.cp";
import { isDynamicPseudoClass } from "./collections_elems.cp";

// ============================================================================
// CSS Specificity & Declarations
// ============================================================================

pub struct Specificity {
    pub a: u32 = 0, // ID selectors (#id)
    pub b: u32 = 0, // Class (.cls), attribute ([attr]), pseudo-class (:hover)
    pub c: u32 = 0, // Type (path), pseudo-element (::before)

    pub fn compare(other: Specificity): i32 {
        if (_.a != other.a) return if (_.a > other.a) 1 else -1;
        if (_.b != other.b) return if (_.b > other.b) 1 else -1;
        if (_.c != other.c) return if (_.c > other.c) 1 else -1;
        return 0;
    }

    pub fn greaterOrEqual(other: Specificity): bool {
        return _.compare(other) >= 0;
    }
}

pub struct CssDecl {
    pub name: []const u8,
    pub value: []const u8,
    pub important: bool = false,
}

pub struct CssRule {
    pub selector: []const u8,
    pub decls: std.ArrayListUnmanaged(CssDecl) = .empty,
    pub dynamic: bool = false,
    pub in_media: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.decls.items.len) : (i += 1) {
            unsafe { alloc.free(_.decls.items[i].name); }
            unsafe { alloc.free(_.decls.items[i].value); }
        }
        _.decls.deinit(alloc);
        unsafe { alloc.free(_.selector); }
    }
}

pub struct Stylesheet {
    pub rules: std.ArrayListUnmanaged(CssRule) = .empty,

    pub static fn init(): Stylesheet {
        return Stylesheet{ rules: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            _.rules.items[i].deinit(alloc);
        }
        _.rules.deinit(alloc);
    }
}

pub struct ComputedProp {
    pub name: []const u8,
    pub value: []const u8,
    pub inherited: bool = false,
    pub dynamic: bool = false,
    pub important: bool = false,
    pub specificity: Specificity = Specificity{},
}

pub struct ComputedStyle {
    pub props: std.ArrayListUnmanaged(ComputedProp) = .empty,

    pub static fn init(): ComputedStyle {
        return ComputedStyle{ props: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.props.items.len) : (i += 1) {
            unsafe { alloc.free(_.props.items[i].name); }
            unsafe { alloc.free(_.props.items[i].value); }
        }
        _.props.deinit(alloc);
    }

    pub fn get(name: []const u8): ComputedProp? {
        let i: usize = 0;
        while (i < _.props.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.props.items[i].name, name)) {
                return _.props.items[i];
            }
        }
        return null;
    }

    pub fn set(*_, alloc: std.mem.Allocator, prop: ComputedProp): void! {
        let i: usize = 0;
        while (i < _.props.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.props.items[i].name, prop.name)) {
                unsafe { alloc.free(_.props.items[i].name); }
                unsafe { alloc.free(_.props.items[i].value); }
                _.props.items[i] = ComputedProp{
                    name: try unsafe { alloc.dupe(u8, prop.name) },
                    value: try unsafe { alloc.dupe(u8, prop.value) },
                    inherited: prop.inherited,
                    dynamic: prop.dynamic,
                    important: prop.important,
                    specificity: prop.specificity,
                };
                return;
            }
        }
        try _.props.append(alloc, ComputedProp{
            name: try unsafe { alloc.dupe(u8, prop.name) },
            value: try unsafe { alloc.dupe(u8, prop.value) },
            inherited: prop.inherited,
            dynamic: prop.dynamic,
            important: prop.important,
            specificity: prop.specificity,
        });
    }
}

fn trimAscii(s: []const u8): []const u8 {
    let a: usize = 0;
    while (a < s.len && isSpace(s[a])) : (a += 1) {}
    let b: usize = s.len;
    while (b > a && isSpace(s[b - 1])) : (b -= 1) {}
    return s[a..b];
}

fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toLowerByte(s[i]);
    }
    return out;
}

/// Computes the CSS specificity (a, b, c) of a single selector.
pub fn computeSelectorSpecificity(sel: []const u8): Specificity {
    let spec = Specificity{};
    let i: usize = 0;
    let in_q: u8 = 0;

    while (i < sel.len) {
        const c = sel[i];
        if (in_q != 0) {
            if (c == in_q) in_q = 0;
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            i += 1;
            continue;
        }
        if (c == '#') {
            spec.a += 1;
            i += 1;
            while (i < sel.len && !isSpace(sel[i]) && sel[i] != '.' && sel[i] != '#' &&
                sel[i] != '[' && sel[i] != ':' && sel[i] != '>' && sel[i] != '+' && sel[i] != '~') : (i += 1) {}
        } else if (c == '.') {
            spec.b += 1;
            i += 1;
            while (i < sel.len && !isSpace(sel[i]) && sel[i] != '.' && sel[i] != '#' &&
                sel[i] != '[' && sel[i] != ':' && sel[i] != '>' && sel[i] != '+' && sel[i] != '~') : (i += 1) {}
        } else if (c == '[') {
            spec.b += 1;
            i += 1;
            while (i < sel.len && sel[i] != ']') : (i += 1) {}
            if (i < sel.len) i += 1;
        } else if (c == ':') {
            i += 1;
            if (i < sel.len && sel[i] == ':') {
                spec.c += 1;
                i += 1;
            } else {
                spec.b += 1;
            }
            while (i < sel.len && !isSpace(sel[i]) && sel[i] != '.' && sel[i] != '#' &&
                sel[i] != '[' && sel[i] != ':' && sel[i] != '>' && sel[i] != '+' && sel[i] != '~') : (i += 1) {}
        } else if (c == '*' || isSpace(c) || c == '>' || c == '+' || c == '~') {
            i += 1;
        } else {
            spec.c += 1;
            while (i < sel.len && !isSpace(sel[i]) && sel[i] != '.' && sel[i] != '#' &&
                sel[i] != '[' && sel[i] != ':' && sel[i] != '>' && sel[i] != '+' && sel[i] != '~') : (i += 1) {}
        }
    }
    return spec;
}

/// Returns true if a CSS selector contains a dynamic pseudo-class (e.g. `:hover`, `:focus`, `:active`).
pub fn selectorHasDynamicPseudo(sel: []const u8): bool {
    let i: usize = 0;
    while (i < sel.len) : (i += 1) {
        if (sel[i] == ':') {
            i += 1;
            if (i < sel.len && sel[i] == ':') {
                // Pseudo-element is also dynamic/non-inlineable
                return true;
            }
            const start = i;
            while (i < sel.len && !isSpace(sel[i]) && sel[i] != '.' && sel[i] != '#' &&
                sel[i] != '[' && sel[i] != ':' && sel[i] != '(' && sel[i] != ',') : (i += 1) {}
            const pname = sel[start..i];
            if (isDynamicPseudoClass(pname)) return true;
        }
    }
    return false;
}

/// Strips `/* ... */` CSS comments from a CSS string.
pub fn stripCssComments(alloc: std.mem.Allocator, css: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    let in_q: u8 = 0;
    while (i < css.len) {
        const c = css[i];
        if (in_q != 0) {
            try out.appendByte(c);
            if (c == '\\' && i + 1 < css.len) {
                i += 1;
                try out.appendByte(css[i]);
            } else if (c == in_q) {
                in_q = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            in_q = c;
            try out.appendByte(c);
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < css.len && css[i + 1] == '*') {
            i += 2;
            while (i + 1 < css.len && !(css[i] == '*' && css[i + 1] == '/')) : (i += 1) {}
            if (i + 1 < css.len) i += 2;
            continue;
        }
        try out.appendByte(c);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Parses an inline CSS `style="..."` declaration list into `CssDecl` entries.
pub fn parseInlineStyle(alloc: std.mem.Allocator, style_str: []const u8): std.ArrayListUnmanaged(CssDecl)! {
    let decls: std.ArrayListUnmanaged(CssDecl) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < decls.items.len) : (k += 1) {
            unsafe { alloc.free(decls.items[k].name); }
            unsafe { alloc.free(decls.items[k].value); }
        }
        decls.deinit(alloc);
    }

    const cleaned = try stripCssComments(alloc, style_str);
    defer { unsafe { alloc.free(cleaned); } }

    let i: usize = 0;
    let start: usize = 0;
    let paren_depth: usize = 0;
    let in_q: u8 = 0;

    while (i <= cleaned.len) : (i += 1) {
        const at_end = (i == cleaned.len);
        const c: u8 = if (at_end) ';' else cleaned[i];
        if (!at_end) {
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
                continue;
            }
            if (c == '"' || c == '\'') {
                in_q = c;
                continue;
            }
            if (c == '(') {
                paren_depth += 1;
                continue;
            }
            if (c == ')' && paren_depth > 0) {
                paren_depth -= 1;
                continue;
            }
        }

        if (at_end || (c == ';' && paren_depth == 0)) {
            const part = trimAscii(cleaned[start..i]);
            start = i + 1;
            if (part.len == 0) continue;

            const colon_opt = std.mem.indexOfScalar(u8, part, ':');
            const colon = colon_opt orelse continue;
            const raw_name = trimAscii(part[0..colon]);
            let raw_val = trimAscii(part[colon + 1 ..]);
            if (raw_name.len == 0 || raw_val.len == 0) continue;

            let important = false;
            if (raw_val.len >= 10) {
                const tail = trimAscii(raw_val[raw_val.len - 10 ..]);
                if (eqIgnoreCase(tail, "!important")) {
                    important = true;
                    raw_val = trimAscii(raw_val[0 .. raw_val.len - 10]);
                }
            }
            if (!important) {
                if (bang_idx := std.mem.lastIndexOfScalar(u8, raw_val, '!')) {
                    const after = trimAscii(raw_val[bang_idx + 1 ..]);
                    if (eqIgnoreCase(after, "important")) {
                        important = true;
                        raw_val = trimAscii(raw_val[0..bang_idx]);
                    }
                }
            }

            const name_lower = try toLowerAlloc(alloc, raw_name);
            const val_copy = try unsafe { alloc.dupe(u8, raw_val) };
            try decls.append(alloc, CssDecl{
                name: name_lower,
                value: val_copy,
                important: important,
            });
        }
    }

    return decls;
}

/// Frees a list of `CssDecl` entries.
pub fn freeCssDecls(alloc: std.mem.Allocator, decls: *std.ArrayListUnmanaged(CssDecl)) {
    let i: usize = 0;
    while (i < decls.items.len) : (i += 1) {
        unsafe { alloc.free(decls.items[i].name); }
        unsafe { alloc.free(decls.items[i].value); }
    }
    decls.deinit(alloc);
}

/// Stringifies `CssDecl` entries back into a compact inline `style` attribute value.
pub fn stringifyInlineStyle(alloc: std.mem.Allocator, decls: []const CssDecl): []u8! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        if (i > 0) try out.appendByte(';');
        try out.appendSlice(decls[i].name);
        try out.appendByte(':');
        try out.appendSlice(decls[i].value);
        if (decls[i].important) {
            try out.appendSlice("!important");
        }
    }
    return out.toOwnedSlice();
}

/// Parses a CSS stylesheet string into `Stylesheet` rules.
pub fn parseStylesheet(alloc: std.mem.Allocator, css: []const u8): Stylesheet! {
    let sheet = Stylesheet.init();
    errdefer sheet.deinit(alloc);

    const cleaned = try stripCssComments(alloc, css);
    defer { unsafe { alloc.free(cleaned); } }

    try parseRulesInto(alloc, cleaned, false, &sheet);
    return sheet;
}

fn parseRulesInto(alloc: std.mem.Allocator, css: []const u8, in_media: bool, sheet: *Stylesheet): void! {
    let i: usize = 0;
    while (i < css.len) {
        while (i < css.len && isSpace(css[i])) : (i += 1) {}
        if (i >= css.len) break;

        // Handle @-rules (@media, @keyframes, @import, @charset, etc.)
        if (css[i] == '@') {
            const at_start = i;
            let in_q: u8 = 0;
            while (i < css.len) : (i += 1) {
                const c = css[i];
                if (in_q != 0) {
                    if (c == in_q) in_q = 0;
                    continue;
                }
                if (c == '"' || c == '\'') {
                    in_q = c;
                } else if (c == ';' || c == '{') {
                    break;
                }
            }
            if (i >= css.len) break;
            if (css[i] == ';') {
                i += 1;
                continue;
            }
            // Matched '{'
            const header = trimAscii(css[at_start..i]);
            i += 1; // skip '{'
            const body_start = i;
            let depth: usize = 1;
            in_q = 0;
            while (i < css.len && depth > 0) : (i += 1) {
                const c = css[i];
                if (in_q != 0) {
                    if (c == in_q) in_q = 0;
                } else if (c == '"' || c == '\'') {
                    in_q = c;
                } else if (c == '{') {
                    depth += 1;
                } else if (c == '}') {
                    depth -= 1;
                }
            }
            const body_end = if (depth == 0 && i > 0) i - 1 else i;
            if (std.mem.startsWith(u8, header, "@media")) {
                try parseRulesInto(alloc, css[body_start..body_end], true, sheet);
            }
            continue;
        }

        // Standard rule: selector { declarations }
        const sel_start = i;
        let in_q: u8 = 0;
        while (i < css.len) : (i += 1) {
            const c = css[i];
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
            } else if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '{') {
                break;
            }
        }
        if (i >= css.len) break;
        const sel_list = trimAscii(css[sel_start..i]);
        i += 1; // skip '{'

        const body_start = i;
        let depth: usize = 1;
        in_q = 0;
        while (i < css.len && depth > 0) : (i += 1) {
            const c = css[i];
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
            } else if (c == '"' || c == '\'') {
                in_q = c;
            } else if (c == '{') {
                depth += 1;
            } else if (c == '}') {
                depth -= 1;
            }
        }
        const body_end = if (depth == 0 && i > 0) i - 1 else i;
        const decl_body = css[body_start..body_end];

        // Split comma-separated selectors into individual CssRules
        let s_idx: usize = 0;
        let s_start: usize = 0;
        let b_depth: usize = 0;
        let p_depth: usize = 0;
        while (s_idx <= sel_list.len) : (s_idx += 1) {
            const at_end = (s_idx == sel_list.len);
            const c: u8 = if (at_end) ',' else sel_list[s_idx];
            if (!at_end) {
                if (c == '[') b_depth += 1;
                if (c == ']' && b_depth > 0) b_depth -= 1;
                if (c == '(') p_depth += 1;
                if (c == ')' && p_depth > 0) p_depth -= 1;
            }
            if (at_end || (c == ',' && b_depth == 0 && p_depth == 0)) {
                const one_sel = trimAscii(sel_list[s_start..s_idx]);
                s_start = s_idx + 1;
                if (one_sel.len == 0) continue;

                let decls = try parseInlineStyle(alloc, decl_body);
                const is_dyn = in_media || selectorHasDynamicPseudo(one_sel);
                try sheet.rules.append(alloc, CssRule{
                    selector: try unsafe { alloc.dupe(u8, one_sel) },
                    decls: decls,
                    dynamic: is_dyn,
                    in_media: in_media,
                });
            }
        }
    }
}

/// Collects and parses all `<style>` elements in an `XastDoc`.
pub fn collectStylesheet(alloc: std.mem.Allocator, doc: *const XastDoc): Stylesheet! {
    let sheet = Stylesheet.init();
    errdefer sheet.deinit(alloc);

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "style")) continue;
        if (t := node.getAttr("type")) {
            if (t.len > 0 && !eqIgnoreCase(t, "text/css")) continue;
        }
        const css_text = try doc.getTextContent(alloc, nid);
        defer { unsafe { alloc.free(css_text); } }

        const cleaned = try stripCssComments(alloc, css_text);
        defer { unsafe { alloc.free(cleaned); } }
        try parseRulesInto(alloc, cleaned, false, &sheet);
    }
    return sheet;
}

/// Computes the CSS style directly applied to `node_id` (without ancestor inheritance).
pub fn computeOwnStyle(
    alloc: std.mem.Allocator,
    doc: *const XastDoc,
    sheet: *const Stylesheet,
    node_id: usize,
): ComputedStyle! {
    let cs = ComputedStyle.init();
    errdefer cs.deinit(alloc);

    const node = doc.getNode(node_id);
    if (node.kind != .Element) return cs;

    // 1. Presentation attributes (lowest specificity)
    let ai: usize = 0;
    while (ai < node.attrs.items.len) : (ai += 1) {
        const attr = node.attrs.items[ai];
        if (isPresentationAttr(attr.name)) {
            try cs.set(alloc, ComputedProp{
                name: attr.name,
                value: attr.value,
                inherited: false,
                dynamic: false,
                important: false,
                specificity: Specificity{},
            });
        }
    }

    // 2. Stylesheet rules matching node
    let ri: usize = 0;
    while (ri < sheet.rules.items.len) : (ri += 1) {
        const rule = &sheet.rules.items[ri];
        if (!matches(doc, node_id, rule.selector)) continue;
        const spec = computeSelectorSpecificity(rule.selector);
        let di: usize = 0;
        while (di < rule.decls.items.len) : (di += 1) {
            const d = rule.decls.items[di];
            if (existing := cs.get(d.name)) {
                if (existing.important && !d.important) continue;
                if (!d.important && !spec.greaterOrEqual(existing.specificity)) continue;
            }
            try cs.set(alloc, ComputedProp{
                name: d.name,
                value: d.value,
                inherited: false,
                dynamic: rule.dynamic,
                important: d.important,
                specificity: spec,
            });
        }
    }

    // 3. Inline style attribute (highest specificity)
    if (style_val := node.getAttr("style")) {
        let decls = try parseInlineStyle(alloc, style_val);
        defer freeCssDecls(alloc, &decls);
        let di: usize = 0;
        while (di < decls.items.len) : (di += 1) {
            const d = decls.items[di];
            if (existing := cs.get(d.name)) {
                if (existing.important && !d.important) continue;
            }
            try cs.set(alloc, ComputedProp{
                name: d.name,
                value: d.value,
                inherited: false,
                dynamic: false,
                important: d.important,
                specificity: Specificity{ a: 1000, b: 0, c: 0 },
            });
        }
    }

    return cs;
}

/// Computes full cascaded style including inherited properties from ancestors.
pub fn computeStyle(
    alloc: std.mem.Allocator,
    doc: *const XastDoc,
    sheet: *const Stylesheet,
    node_id: usize,
): ComputedStyle! {
    let cs = try computeOwnStyle(alloc, doc, sheet, node_id);
    errdefer cs.deinit(alloc);

    let parent_id = doc.getNode(node_id).parent;
    while (parent_id != NO_NODE && parent_id < doc.nodes.items.len) {
        const pnode = doc.getNode(parent_id);
        if (pnode.kind == .Element) {
            let parent_cs = try computeOwnStyle(alloc, doc, sheet, parent_id);
            defer parent_cs.deinit(alloc);

            let i: usize = 0;
            while (i < parent_cs.props.items.len) : (i += 1) {
                const p = parent_cs.props.items[i];
                if (!isInheritableAttr(p.name)) continue;
                if (cs.get(p.name) == null) {
                    try cs.set(alloc, ComputedProp{
                        name: p.name,
                        value: p.value,
                        inherited: true,
                        dynamic: p.dynamic,
                        important: p.important,
                        specificity: p.specificity,
                    });
                }
            }
        }
        parent_id = pnode.parent;
    }

    return cs;
}

// ============================================================================
// CSS Minifier (minifyStyles)
// ============================================================================

/// Minifies a CSS string by stripping comments, collapsing whitespace, and removing trailing semicolons.
pub fn minifyCssString(alloc: std.mem.Allocator, css: []const u8): []u8! {
    const no_comments = try stripCssComments(alloc, css);
    defer { unsafe { alloc.free(no_comments); } }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    let in_q: u8 = 0;
    let pending_space = false;

    while (i < no_comments.len) : (i += 1) {
        const c = no_comments[i];
        if (in_q != 0) {
            try out.append(alloc, c);
            if (c == '\\' && i + 1 < no_comments.len) {
                i += 1;
                try out.append(alloc, no_comments[i]);
            } else if (c == in_q) {
                in_q = 0;
            }
            continue;
        }
        if (c == '"' || c == '\'') {
            if (pending_space && out.items.len > 0) {
                const prev = out.items[out.items.len - 1];
                if (prev != ':' && prev != '{' && prev != ';' && prev != ',' && prev != '(') {
                    try out.append(alloc, ' ');
                }
            }
            pending_space = false;
            in_q = c;
            try out.append(alloc, c);
            continue;
        }
        if (isSpace(c)) {
            pending_space = true;
            continue;
        }
        // Drop redundant semicolon immediately before '}'
        if (c == '}' && out.items.len > 0 && out.items[out.items.len - 1] == ';') {
            * = out.pop();
        }
        const is_punct = (c == '{' || c == '}' || c == ':' || c == ';' || c == ',' || c == '>' || c == '+' || c == '~');
        if (pending_space && out.items.len > 0 && !is_punct) {
            const prev = out.items[out.items.len - 1];
            const prev_punct = (prev == '{' || prev == '}' || prev == ':' || prev == ';' || prev == ',' || prev == '>' || prev == '+' || prev == '~' || prev == '(');
            if (!prev_punct) {
                try out.append(alloc, ' ');
            }
        }
        pending_space = false;
        try out.append(alloc, c);
    }

    return out.toOwnedSlice(alloc);
}

// ============================================================================
// Color Conversion Engine (convertColors)
// ============================================================================

pub struct ConvertColorsParams {
    pub current_color: bool = false,
    pub names2hex: bool = true,
    pub rgb2hex: bool = true,
    pub convert_case_lower: bool = true,
    pub shorthex: bool = true,
    pub shortname: bool = true,
}

fn clampByte(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @as(u8, @intFromFloat(@round(v)));
}

const HEX_LOWER_DIGITS: []const u8 = "0123456789abcdef";

fn formatRgbHex(r: u8, g: u8, b: u8, buf: *[7]u8) {
    buf[0] = '#';
    buf[1] = HEX_LOWER_DIGITS[r >> 4];
    buf[2] = HEX_LOWER_DIGITS[r & 0x0F];
    buf[3] = HEX_LOWER_DIGITS[g >> 4];
    buf[4] = HEX_LOWER_DIGITS[g & 0x0F];
    buf[5] = HEX_LOWER_DIGITS[b >> 4];
    buf[6] = HEX_LOWER_DIGITS[b & 0x0F];
}

fn parseRgbComponent(tok: []const u8): u8? {
    const t = trimAscii(tok);
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        const pct = std.fmt.parseFloat(f64, trimAscii(t[0 .. t.len - 1])) catch return null;
        return clampByte(pct * 2.55);
    }
    const val = std.fmt.parseFloat(f64, t) catch return null;
    return clampByte(val);
}

fn tryParseRgbToHex(val: []const u8, buf: *[7]u8): bool {
    if (val.len < 10) return false;
    if (!eqIgnoreCase(val[0..4], "rgb(") || val[val.len - 1] != ')') return false;
    const inner = trimAscii(val[4 .. val.len - 1]);

    // Split by ',' (3 components)
    const c1 = std.mem.indexOfScalar(u8, inner, ',') orelse return false;
    const c2 = std.mem.indexOfScalarPos(u8, inner, c1 + 1, ',') orelse return false;
    if (std.mem.indexOfScalarPos(u8, inner, c2 + 1, ',') != null) return false;

    const r = parseRgbComponent(inner[0..c1]) orelse return false;
    const g = parseRgbComponent(inner[c1 + 1 .. c2]) orelse return false;
    const b = parseRgbComponent(inner[c2 + 1 ..]) orelse return false;
    formatRgbHex(r, g, b, buf);
    return true;
}

/// Converts and minifies a single CSS/SVG color value according to `ConvertColorsParams`.
pub fn convertColorValue(alloc: std.mem.Allocator, raw: []const u8, params: ConvertColorsParams): []u8! {
    const trimmed = trimAscii(raw);
    if (trimmed.len == 0) return try unsafe { alloc.dupe(u8, "") };
    if (eqIgnoreCase(trimmed, "none") || eqIgnoreCase(trimmed, "currentColor") ||
        std.mem.startsWith(u8, trimmed, "url("))
    {
        return try unsafe { alloc.dupe(u8, trimmed) };
    }

    if (params.current_color) {
        return try unsafe { alloc.dupe(u8, "currentColor") };
    }

    let cur = try unsafe { alloc.dupe(u8, trimmed) };
    errdefer { unsafe { alloc.free(cur); } }

    // 1. Named color -> hex
    if (params.names2hex) {
        if (hex := lookupColorNameToHex(cur)) {
            unsafe { alloc.free(cur); }
            cur = try unsafe { alloc.dupe(u8, hex) };
        }
    }

    // 2. rgb(...) -> #rrggbb
    if (params.rgb2hex) {
        let hex_buf: [7]u8 = undefined;
        if (tryParseRgbToHex(cur, &hex_buf)) {
            unsafe { alloc.free(cur); }
            cur = try unsafe { alloc.dupe(u8, hex_buf[0..7]) };
        }
    }

    // 3. Lowercase hex
    if (params.convert_case_lower && cur.len > 0 && cur[0] == '#') {
        let k: usize = 1;
        while (k < cur.len) : (k += 1) {
            cur[k] = toLowerByte(cur[k]);
        }
    }

    // 4. Shorten #rrggbb -> #rgb when pairs match
    if (params.shorthex && cur.len == 7 && cur[0] == '#') {
        if (toLowerByte(cur[1]) == toLowerByte(cur[2]) &&
            toLowerByte(cur[3]) == toLowerByte(cur[4]) &&
            toLowerByte(cur[5]) == toLowerByte(cur[6]))
        {
            let short_buf: [4]u8 = [ '#', cur[1], cur[3], cur[5] ];
            unsafe { alloc.free(cur); }
            cur = try unsafe { alloc.dupe(u8, short_buf[0..4]) };
        }
    }

    // 5. Hex -> shorter named color (e.g. #ff0000 -> red)
    if (params.shortname && cur.len > 0 && cur[0] == '#') {
        if (sname := lookupHexToShortColorName(cur)) {
            if (sname.len < cur.len) {
                unsafe { alloc.free(cur); }
                cur = try unsafe { alloc.dupe(u8, sname) };
            }
        }
    }

    return cur;
}

// ============================================================================
// Numeric Value & List of Values Cleaners
// ============================================================================

pub struct CleanupNumericParams {
    pub float_precision: i32 = 3,
    pub leading_zero: bool = true,
    pub default_px: bool = true,
    pub convert_to_px: bool = true,
}

pub struct CleanupListParams {
    pub float_precision: i32 = 3,
    pub leading_zero: bool = true,
    pub default_px: bool = true,
    pub convert_to_px: bool = true,
}

fn unitToPxFactor(unit: []const u8): f64? {
    if (std.mem.eql(u8, unit, "px")) return 1.0;
    if (std.mem.eql(u8, unit, "pt")) return 1.25;
    if (std.mem.eql(u8, unit, "pc")) return 15.0;
    if (std.mem.eql(u8, unit, "mm")) return 3.543307;
    if (std.mem.eql(u8, unit, "cm")) return 35.43307;
    if (std.mem.eql(u8, unit, "in")) return 90.0;
    return null;
}

/// Cleans a single numeric SVG attribute value (e.g. `10.000px` -> `10`, `0.50` -> `.5`, `1in` -> `90`).
pub fn cleanupNumericValue(alloc: std.mem.Allocator, raw: []const u8, params: CleanupNumericParams): []u8! {
    const t = trimAscii(raw);
    if (t.len == 0) return try unsafe { alloc.dupe(u8, "") };

    // Parse leading number
    let i: usize = 0;
    if (t[i] == '+' || t[i] == '-') i += 1;
    let has_digit = false;
    while (i < t.len && isDigit(t[i])) : (i += 1) has_digit = true;
    if (i < t.len && t[i] == '.') {
        i += 1;
        while (i < t.len && isDigit(t[i])) : (i += 1) has_digit = true;
    }
    if (!has_digit) return try unsafe { alloc.dupe(u8, t) };

    if (i < t.len && (t[i] == 'e' || t[i] == 'E')) {
        const es = i;
        i += 1;
        if (i < t.len && (t[i] == '+' || t[i] == '-')) i += 1;
        let ed = false;
        while (i < t.len && isDigit(t[i])) : (i += 1) ed = true;
        if (!ed) i = es;
    }

    const num_part = t[0..i];
    let unit_part = t[i..];

    // Check unit is valid identifier or '%'
    if (unit_part.len > 0) {
        let valid_unit = false;
        if (std.mem.eql(u8, unit_part, "%") || std.mem.eql(u8, unit_part, "px") ||
            std.mem.eql(u8, unit_part, "pt") || std.mem.eql(u8, unit_part, "pc") ||
            std.mem.eql(u8, unit_part, "mm") || std.mem.eql(u8, unit_part, "cm") ||
            std.mem.eql(u8, unit_part, "in") || std.mem.eql(u8, unit_part, "em") ||
            std.mem.eql(u8, unit_part, "ex") || std.mem.eql(u8, unit_part, "rem") ||
            std.mem.eql(u8, unit_part, "vw") || std.mem.eql(u8, unit_part, "vh"))
        {
            valid_unit = true;
        }
        if (!valid_unit) return try unsafe { alloc.dupe(u8, t) };
    }

    let val = std.fmt.parseFloat(f64, num_part) catch return try unsafe { alloc.dupe(u8, t) };

    if (params.convert_to_px && unit_part.len > 0) {
        if (factor := unitToPxFactor(unit_part)) {
            const converted = val * factor;
            const conv_str = try formatCompactFloat(alloc, converted, params.float_precision, params.leading_zero);
            if (conv_str.len <= t.len) {
                return conv_str;
            }
            unsafe { alloc.free(conv_str); }
        }
    }

    const num_str = try formatCompactFloat(alloc, val, params.float_precision, params.leading_zero);
    defer { unsafe { alloc.free(num_str); } }

    // Strip 'px' if default_px is enabled, or strip any unit if value is 0 (except '%')
    if (std.mem.eql(u8, unit_part, "px") && params.default_px) {
        unit_part = "";
    } else if (std.mem.eql(u8, num_str, "0") && !std.mem.eql(u8, unit_part, "%")) {
        unit_part = "";
    }

    if (unit_part.len == 0) {
        return try unsafe { alloc.dupe(u8, num_str) };
    }

    let out = try unsafe { alloc.alloc(u8, num_str.len + unit_part.len) };
    @memcpy(out[0..num_str.len], num_str);
    @memcpy(out[num_str.len..], unit_part);
    return out;
}

/// Cleans a whitespace/comma-separated list of numeric SVG values (e.g. `viewBox`, `points`, `stroke-dasharray`).
pub fn cleanupListOfValuesString(alloc: std.mem.Allocator, raw: []const u8, params: CleanupListParams): []u8! {
    let out = OwnedBytes.init(alloc);

    const num_params = CleanupNumericParams{
        float_precision: params.float_precision,
        leading_zero: params.leading_zero,
        default_px: params.default_px,
        convert_to_px: params.convert_to_px,
    };

    let i: usize = 0;
    let first = true;
    while (i < raw.len) {
        while (i < raw.len && (isSpace(raw[i]) || raw[i] == ',')) : (i += 1) {}
        if (i >= raw.len) break;
        const start = i;
        while (i < raw.len && !isSpace(raw[i]) && raw[i] != ',') : (i += 1) {}
        const tok = raw[start..i];
        const cleaned = try cleanupNumericValue(alloc, tok, num_params);
        defer { unsafe { alloc.free(cleaned); } }
        if (!first) try out.appendByte(' ');
        try out.appendSlice(cleaned);
        first = false;
    }

    return out.toOwnedSlice();
}

// ============================================================================
// Style Plugins: minifyStyles, inlineStyles, convertStyleToAttrs, convertColors
// ============================================================================

pub struct InlineStylesParams {
    pub only_matched_once: bool = true,
    pub remove_matched_selectors: bool = true,
    pub use_mqs: bool = false,
    pub use_pseudos: bool = false,
}

/// Runs `minifyStyles` on `<style>` elements and `style="..."` attributes.
pub fn runMinifyStyles(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);

        if (std.mem.eql(u8, node.name, "style")) {
            const css = try doc.getTextContent(alloc, nid);
            defer { unsafe { alloc.free(css); } }
            const minified = try minifyCssString(alloc, css);
            defer { unsafe { alloc.free(minified); } }
            if (minified.len == 0) {
                * = doc.removeNode(nid);
            } else {
                // Replace children with single text node
                const mnode = doc.getNodeMut(nid);
                mnode.children.clearRetainingCapacity();
                const tid = try doc.createText(minified);
                try doc.appendChild(nid, tid);
            }
        } else if (style_val := node.getAttr("style")) {
            let decls = try parseInlineStyle(alloc, style_val);
            defer freeCssDecls(alloc, &decls);
            const min_s = try stringifyInlineStyle(alloc, decls.items);
            defer { unsafe { alloc.free(min_s); } }
            if (min_s.len == 0) {
                * = doc.removeAttr(nid, "style");
            } else {
                try doc.setAttr(nid, "style", min_s);
            }
        }
    }
}

/// Runs `inlineStyles` to move matching `<style>` rules into element `style="..."` attributes.
pub fn runInlineStyles(alloc: std.mem.Allocator, doc: *XastDoc, params: InlineStylesParams): void! {
    let sheet = try collectStylesheet(alloc, doc);
    defer sheet.deinit(alloc);
    if (sheet.rules.items.len == 0) return;

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let inlined_any = false;
    let remaining_css: std.ArrayListUnmanaged(u8) = .empty;
    defer remaining_css.deinit(alloc);

    let ri: usize = 0;
    while (ri < sheet.rules.items.len) : (ri += 1) {
        const rule = &sheet.rules.items[ri];
        const can_inline = (!rule.in_media || params.use_mqs) &&
            (!selectorHasDynamicPseudo(rule.selector) || params.use_pseudos);

        let matched_nodes = ManagedVec<usize>.init(alloc);

        if (can_inline) {
            let ei: usize = 0;
            while (ei < elems.len) : (ei += 1) {
                const nid = elems[ei];
                if (!doc.isAttached(nid)) continue;
                if (matches(doc, nid, rule.selector)) {
                    try matched_nodes.push(nid);
                }
            }
        }

        const should_inline = can_inline && matched_nodes.items.len > 0 &&
            (!params.only_matched_once || matched_nodes.items.len == 1);

        if (should_inline) {
            inlined_any = true;
            let mi: usize = 0;
            while (mi < matched_nodes.items.len) : (mi += 1) {
                const target_id = matched_nodes.items[mi];
                let existing_decls: std.ArrayListUnmanaged(CssDecl) = .empty;
                defer freeCssDecls(alloc, &existing_decls);

                if (cur_style := doc.getAttr(target_id, "style")) {
                    let parsed = try parseInlineStyle(alloc, cur_style);
                    let pi: usize = 0;
                    while (pi < parsed.items.len) : (pi += 1) {
                        try existing_decls.append(alloc, parsed.items[pi]);
                    }
                    parsed.deinit(alloc);
                }

                // Merge rule decls (existing inline decls take precedence unless rule has !important)
                let di: usize = 0;
                while (di < rule.decls.items.len) : (di += 1) {
                    const rd = rule.decls.items[di];
                    let found_idx: usize? = null;
                    let xi: usize = 0;
                    while (xi < existing_decls.items.len) : (xi += 1) {
                        if (std.mem.eql(u8, existing_decls.items[xi].name, rd.name)) {
                            found_idx = xi;
                            break;
                        }
                    }
                    if (fi := found_idx) {
                        if (rd.important && !existing_decls.items[fi].important) {
                            unsafe { alloc.free(existing_decls.items[fi].value); }
                            existing_decls.items[fi].value = try unsafe { alloc.dupe(u8, rd.value) };
                            existing_decls.items[fi].important = true;
                        }
                    } else {
                        try existing_decls.append(alloc, CssDecl{
                            name: try unsafe { alloc.dupe(u8, rd.name) },
                            value: try unsafe { alloc.dupe(u8, rd.value) },
                            important: rd.important,
                        });
                    }
                }

                const merged_str = try stringifyInlineStyle(alloc, existing_decls.items);
                defer { unsafe { alloc.free(merged_str); } }
                try doc.setAttr(target_id, "style", merged_str);
            }

            if (!params.remove_matched_selectors) {
                try appendCssRule(alloc, &remaining_css, rule);
            }
        } else {
            try appendCssRule(alloc, &remaining_css, rule);
        }
    }

    if (!inlined_any || !params.remove_matched_selectors) return;

    // Update <style> elements with remaining un-inlined CSS
    let kept_first_style = false;
    let ei: usize = 0;
    while (ei < elems.len) : (ei += 1) {
        const nid = elems[ei];
        if (!doc.isAttached(nid)) continue;
        if (!std.mem.eql(u8, doc.getNode(nid).name, "style")) continue;
        if (remaining_css.items.len == 0 || kept_first_style) {
            * = doc.removeNode(nid);
        } else {
            kept_first_style = true;
            const mnode = doc.getNodeMut(nid);
            mnode.children.clearRetainingCapacity();
            const tid = try doc.createText(remaining_css.items);
            try doc.appendChild(nid, tid);
        }
    }
}

fn appendCssRule(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), rule: *const CssRule): void! {
    if (rule.decls.items.len == 0) return;
    try out.appendSlice(alloc, rule.selector);
    try out.append(alloc, '{');
    const body = try stringifyInlineStyle(alloc, rule.decls.items);
    defer { unsafe { alloc.free(body); } }
    try out.appendSlice(alloc, body);
    try out.append(alloc, '}');
}

/// Runs `convertStyleToAttrs` to move presentation properties from `style="..."` to XML attributes.
pub fn runConvertStyleToAttrs(alloc: std.mem.Allocator, doc: *XastDoc, keep_important: bool): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const style_val = doc.getAttr(nid, "style") orelse continue;

        let decls = try parseInlineStyle(alloc, style_val);
        defer freeCssDecls(alloc, &decls);

        let kept = ManagedVec<CssDecl>.init(alloc);

        let di: usize = 0;
        while (di < decls.items.len) : (di += 1) {
            const d = decls.items[di];
            if (isPresentationAttr(d.name) && !(keep_important && d.important)) {
                try doc.setAttr(nid, d.name, d.value);
            } else {
                try kept.push(d);
            }
        }

        if (kept.items.len == 0) {
            * = doc.removeAttr(nid, "style");
        } else {
            const new_style = try stringifyInlineStyle(alloc, kept.items);
            defer { unsafe { alloc.free(new_style); } }
            try doc.setAttr(nid, "style", new_style);
        }
    }
}

/// Runs `convertColors` across all color attributes in `doc`.
pub fn runConvertColors(alloc: std.mem.Allocator, doc: *XastDoc, params: ConvertColorsParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const attr_len = doc.getNode(nid).attrs.items.len;
        let ai: usize = 0;
        while (ai < attr_len) : (ai += 1) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (!isColorProp(attr.name)) continue;
            const converted = try convertColorValue(alloc, attr.value, params);
            defer { unsafe { alloc.free(converted); } }
            if (!std.mem.eql(u8, converted, attr.value)) {
                try doc.setAttr(nid, attr.name, converted);
            }
        }
    }
}
