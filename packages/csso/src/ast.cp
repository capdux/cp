import { isSpace, isDigit, isAlpha, isAlnum, trim, strEq, eqIgnoreCase, startsWith, toLowerByte } from "cap:ascii";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub struct Specificity {
    pub a: u32 = 0,
    pub b: u32 = 0,
    pub c: u32 = 0,

    pub fn compare(other: Specificity): i32 {
        if (_.a != other.a) return if (_.a < other.a) -1 else 1;
        if (_.b != other.b) return if (_.b < other.b) -1 else 1;
        if (_.c != other.c) return if (_.c < other.c) -1 else 1;
        return 0;
    }

    pub fn equal(other: Specificity): bool {
        return _.a == other.a and _.b == other.b and _.c == other.c;
    }
}

pub struct Declaration {
    pub property: []const u8,
    pub value: []const u8,
    pub important: bool = false,
    pub removed: bool = false,
    pub id: u32 = 0,
}

pub struct SelectorEntry {
    pub raw: []const u8,
    pub specificity: Specificity = Specificity{},
    pub removed: bool = false,
}

pub enum NodeKind {
    rule,
    atrule,
    comment,
}

pub struct CssNode {
    pub kind: NodeKind,
    pub selectors: []SelectorEntry = &.{},
    pub declarations: []Declaration = &.{},
    pub at_name: []const u8 = "",
    pub at_prelude: []const u8 = "",
    pub children: []CssNode = &.{},
    pub has_block: bool = false,
    pub text: []const u8 = "",
    pub important_comment: bool = false,
    pub removed: bool = false,
    pub block_id: u32 = 0,
}

pub struct StyleSheet {
    pub nodes: []CssNode,
    pub first_atrules_allowed: bool = true,
}

pub struct UsageData {
    pub tags: []const []const u8 = &.{},
    pub ids: []const []const u8 = &.{},
    pub classes: []const []const u8 = &.{},
    pub has_whitelist: bool = false,
    pub blacklist_tags: []const []const u8 = &.{},
    pub blacklist_ids: []const []const u8 = &.{},
    pub blacklist_classes: []const []const u8 = &.{},
}

pub fn sliceContainsStr(list: []const []const u8, target: []const u8, ignore_case: bool): bool {
    for (item of list) {
        if (ignore_case) {
            if (eqIgnoreCase(item, target)) return true;
        } else {
            if (strEq(item, target)) return true;
        }
    }
    return false;
}

pub fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        out[i] = toLowerByte(s[i]);
    }
    return out;
}

fn isIdentChar(c: u8): bool {
    return isAlnum(c) or c == '-' or c == '_' or c >= 0x80;
}

pub fn computeSpecificity(sel: []const u8): Specificity {
    let spec = Specificity{};
    let i: usize = 0;
    let in_bracket: usize = 0;
    let in_paren: usize = 0;
    let quote: u8 = 0;
    while (i < sel.len) {
        const c = sel[i];
        if (quote != 0) {
            if (c == '\\' and i + 1 < sel.len) { i += 2; continue; }
            if (c == quote) quote = 0;
            i += 1;
            continue;
        }
        if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
        if (c == '[') {
            if (in_bracket == 0) spec.b += 1;
            in_bracket += 1;
            i += 1;
            continue;
        }
        if (c == ']') {
            if (in_bracket > 0) in_bracket -= 1;
            i += 1;
            continue;
        }
        if (in_bracket > 0) { i += 1; continue; }
        if (c == '(') { in_paren += 1; i += 1; continue; }
        if (c == ')') { if (in_paren > 0) in_paren -= 1; i += 1; continue; }
        if (c == '#') {
            i += 1;
            if (i < sel.len and isIdentChar(sel[i])) {
                spec.a += 1;
                while (i < sel.len and isIdentChar(sel[i])) i += 1;
            }
            continue;
        }
        if (c == '.') {
            i += 1;
            if (i < sel.len and isIdentChar(sel[i])) {
                spec.b += 1;
                while (i < sel.len and isIdentChar(sel[i])) i += 1;
            }
            continue;
        }
        if (c == ':') {
            let is_double = false;
            i += 1;
            if (i < sel.len and sel[i] == ':') { is_double = true; i += 1; }
            const ps = i;
            while (i < sel.len and isIdentChar(sel[i])) i += 1;
            const pname = sel[ps..i];
            if (is_double or eqIgnoreCase(pname, "before") or eqIgnoreCase(pname, "after") or eqIgnoreCase(pname, "first-line") or eqIgnoreCase(pname, "first-letter")) {
                spec.c += 1;
            } else if (!eqIgnoreCase(pname, "where") and !eqIgnoreCase(pname, "is") and !eqIgnoreCase(pname, "not")) {
                spec.b += 1;
            }
            continue;
        }
        if (c == '*' or c == '>' or c == '+' or c == '~' or isSpace(c)) {
            i += 1;
            continue;
        }
        if (isIdentChar(c) and in_paren == 0) {
            spec.c += 1;
            while (i < sel.len and isIdentChar(sel[i])) i += 1;
            continue;
        }
        i += 1;
    }
    return spec;
}

pub fn normalizeSelectorWhitespace(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    let quote: u8 = 0;
    let pending_space = false;
    const trimmed = trim(raw);
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (quote != 0) {
            try out.appendByte(c);
            if (c == '\\' and i + 1 < trimmed.len) {
                i += 1;
                try out.appendByte(trimmed[i]);
            } else if (c == quote) {
                quote = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' or c == '\'') {
            if (pending_space and out.items.len > 0) try out.appendByte(' ');
            pending_space = false;
            quote = c;
            try out.appendByte(c);
            i += 1;
            continue;
        }
        if (isSpace(c)) {
            pending_space = true;
            i += 1;
            continue;
        }
        if (c == '>' or c == '+' or c == '~' or c == ',') {
            pending_space = false;
            try out.appendByte(c);
            i += 1;
            while (i < trimmed.len and isSpace(trimmed[i])) i += 1;
            continue;
        }
        if (pending_space and out.items.len > 0) {
            const prev = out.items[out.items.len - 1];
            if (prev != '>' and prev != '+' and prev != '~' and prev != ',' and prev != '(' and prev != '[' and prev != ':') {
                try out.appendByte(' ');
            }
        }
        pending_space = false;
        try out.appendByte(c);
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn parseSelectorList(alloc: std.mem.Allocator, raw: []const u8): ![]SelectorEntry {
    let list: std.ArrayList(SelectorEntry) = .empty;
    let start: usize = 0;
    let i: usize = 0;
    let paren: usize = 0;
    let bracket: usize = 0;
    let quote: u8 = 0;
    while (i <= raw.len) {
        const at_end = (i == raw.len);
        const c: u8 = if (at_end) ',' else raw[i];
        if (!at_end) {
            if (quote != 0) {
                if (c == '\\' and i + 1 < raw.len) { i += 2; continue; }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
            if (c == '(') { paren += 1; i += 1; continue; }
            if (c == ')') { if (paren > 0) paren -= 1; i += 1; continue; }
            if (c == '[') { bracket += 1; i += 1; continue; }
            if (c == ']') { if (bracket > 0) bracket -= 1; i += 1; continue; }
        }
        if (c == ',' and paren == 0 and bracket == 0) {
            const seg = trim(raw[start..i]);
            if (seg.len > 0) {
                const norm = try normalizeSelectorWhitespace(alloc, seg);
                try list.append(alloc, SelectorEntry{
                    .raw = norm,
                    .specificity = computeSpecificity(norm),
                });
            }
            start = i + 1;
        }
        i += 1;
    }
    return list.toOwnedSlice(alloc);
}

fn stripCommentsInline(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    let quote: u8 = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (quote != 0) {
            try out.appendByte(c);
            if (c == '\\' and i + 1 < raw.len) {
                i += 1;
                try out.appendByte(raw[i]);
            } else if (c == quote) {
                quote = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' or c == '\'') {
            quote = c;
            try out.appendByte(c);
            i += 1;
            continue;
        }
        if (c == '/' and i + 1 < raw.len and raw[i + 1] == '*') {
            i += 2;
            while (i + 1 < raw.len and !(raw[i] == '*' and raw[i + 1] == '/')) i += 1;
            if (i + 1 < raw.len) i += 2 else i = raw.len;
            continue;
        }
        try out.appendByte(c);
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn parseDeclarationList(alloc: std.mem.Allocator, raw: []const u8): ![]Declaration {
    const cleaned = try stripCommentsInline(alloc, raw);
    defer { unsafe { alloc.free(cleaned); } }
    let decls = ManagedVec<Declaration>.init(alloc);
    let start: usize = 0;
    let i: usize = 0;
    let paren: usize = 0;
    let quote: u8 = 0;
    while (i <= cleaned.len) {
        const at_end = (i == cleaned.len);
        const c: u8 = if (at_end) ';' else cleaned[i];
        if (!at_end) {
            if (quote != 0) {
                if (c == '\\' and i + 1 < cleaned.len) { i += 2; continue; }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
            if (c == '(') { paren += 1; i += 1; continue; }
            if (c == ')') { if (paren > 0) paren -= 1; i += 1; continue; }
        }
        if (c == ';' and paren == 0) {
            const entry = trim(cleaned[start..i]);
            const colon = std.mem.indexOfScalar(u8, entry, ':');
            if (colon != null and colon.? > 0) {
                const raw_prop = trim(entry[0..colon.?]);
                let raw_val = trim(entry[colon.? + 1 ..]);
                let imp = false;
                if (raw_val.len >= 10) {
                    const tail_pos = std.mem.lastIndexOfScalar(u8, raw_val, '!');
                    if (tail_pos != null) {
                        const after_bang = trim(raw_val[tail_pos.? + 1 ..]);
                        if (eqIgnoreCase(after_bang, "important")) {
                            imp = true;
                            raw_val = trim(raw_val[0..tail_pos.?]);
                        }
                    }
                }
                if (raw_prop.len > 0 and raw_val.len > 0) {
                    const prop_lc = if (startsWith(raw_prop, "--")) try unsafe { alloc.dupe(u8, raw_prop) } else try toLowerAlloc(alloc, raw_prop);
                    const val_copy = try unsafe { alloc.dupe(u8, raw_val) };
                    try decls.push(Declaration{
                        .property = prop_lc,
                        .value = val_copy,
                        .important = imp,
                    });
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return decls.toOwnedSlice(alloc);
}

fn findMatchingBrace(src: []const u8, open_pos: usize): usize? {
    let depth: usize = 0;
    let i: usize = open_pos;
    let quote: u8 = 0;
    while (i < src.len) {
        const c = src[i];
        if (quote != 0) {
            if (c == '\\' and i + 1 < src.len) { i += 2; continue; }
            if (c == quote) quote = 0;
            i += 1;
            continue;
        }
        if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
        if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) i += 1;
            if (i + 1 < src.len) i += 2 else i = src.len;
            continue;
        }
        if (c == '{') depth += 1
        else if (c == '}') {
            if (depth == 0) return null;
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn isNestedRulesAtrule(name: []const u8): bool {
    return eqIgnoreCase(name, "media") or
        eqIgnoreCase(name, "supports") or
        eqIgnoreCase(name, "document") or
        eqIgnoreCase(name, "layer") or
        eqIgnoreCase(name, "container") or
        eqIgnoreCase(name, "keyframes") or
        eqIgnoreCase(name, "-webkit-keyframes") or
        eqIgnoreCase(name, "-moz-keyframes");
}

pub fn parseNodes(alloc: std.mem.Allocator, src: []const u8): ![]CssNode {
    let nodes: std.ArrayList(CssNode) = .empty;
    let i: usize = 0;
    while (i < src.len) {
        while (i < src.len and isSpace(src[i])) i += 1;
        if (i >= src.len) break;

        if (src[i] == '/' and i + 1 < src.len and src[i + 1] == '*') {
            const cstart = i + 2;
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) i += 1;
            const cend = i;
            if (i + 1 < src.len) i += 2 else i = src.len;
            const body = src[cstart..cend];
            const is_imp = (body.len > 0 and body[0] == '!');
            try nodes.append(alloc, CssNode{
                .kind = NodeKind.comment,
                .text = try unsafe { alloc.dupe(u8, body) },
                .important_comment = is_imp,
            });
            continue;
        }

        if (src[i] == '@') {
            i += 1;
            const ns = i;
            while (i < src.len and !isSpace(src[i]) and src[i] != '{' and src[i] != ';' and src[i] != '(') i += 1;
            const at_name = try toLowerAlloc(alloc, src[ns..i]);
            const ps = i;
            let quote: u8 = 0;
            while (i < src.len) {
                const c = src[i];
                if (quote != 0) {
                    if (c == '\\' and i + 1 < src.len) { i += 2; continue; }
                    if (c == quote) quote = 0;
                    i += 1;
                    continue;
                }
                if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
                if (c == ';' or c == '{') break;
                i += 1;
            }
            const prelude = try normalizeSelectorWhitespace(alloc, src[ps..i]);
            if (i < src.len and src[i] == ';') {
                i += 1;
                try nodes.append(alloc, CssNode{
                    .kind = NodeKind.atrule,
                    .at_name = at_name,
                    .at_prelude = prelude,
                    .has_block = false,
                });
            } else if (i < src.len and src[i] == '{') {
                const close = findMatchingBrace(src, i) orelse src.len;
                const inner = src[i + 1 .. close];
                i = if (close < src.len) close + 1 else src.len;
                if (isNestedRulesAtrule(at_name)) {
                    const kids = try parseNodes(alloc, inner);
                    try nodes.append(alloc, CssNode{
                        .kind = NodeKind.atrule,
                        .at_name = at_name,
                        .at_prelude = prelude,
                        .children = kids,
                        .has_block = true,
                    });
                } else {
                    const decls = try parseDeclarationList(alloc, inner);
                    try nodes.append(alloc, CssNode{
                        .kind = NodeKind.atrule,
                        .at_name = at_name,
                        .at_prelude = prelude,
                        .declarations = decls,
                        .has_block = true,
                    });
                }
            }
            continue;
        }

        const sel_start = i;
        let quote: u8 = 0;
        while (i < src.len) {
            const c = src[i];
            if (quote != 0) {
                if (c == '\\' and i + 1 < src.len) { i += 2; continue; }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
            if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
                i += 2;
                while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) i += 1;
                if (i + 1 < src.len) i += 2 else i = src.len;
                continue;
            }
            if (c == '{') break;
            i += 1;
        }
        if (i >= src.len) break;
        const sel_raw = try stripCommentsInline(alloc, src[sel_start..i]);
        defer { unsafe { alloc.free(sel_raw); } }
        const close = findMatchingBrace(src, i) orelse src.len;
        const block_raw = src[i + 1 .. close];
        i = if (close < src.len) close + 1 else src.len;

        const sels = try parseSelectorList(alloc, sel_raw);
        const decls = try parseDeclarationList(alloc, block_raw);
        try nodes.append(alloc, CssNode{
            .kind = NodeKind.rule,
            .selectors = sels,
            .declarations = decls,
            .has_block = true,
        });
    }
    return nodes.toOwnedSlice(alloc);
}

pub fn parseStyleSheet(alloc: std.mem.Allocator, src: []const u8): !StyleSheet {
    const nodes = try parseNodes(alloc, src);
    return StyleSheet{ .nodes = nodes, .first_atrules_allowed = true };
}

pub fn generateDeclarations(alloc: std.mem.Allocator, out: *std.ArrayList(u8), decls: []const Declaration): !void {
    let first = true;
    for (d of decls) {
        if (d.removed) continue;
        if (!first) try out.append(alloc, ';');
        first = false;
        try out.appendSlice(alloc, d.property);
        try out.append(alloc, ':');
        try out.appendSlice(alloc, d.value);
        if (d.important) try out.appendSlice(alloc, "!important");
    }
}

pub fn generateNodes(alloc: std.mem.Allocator, out: *std.ArrayList(u8), nodes: []const CssNode): !void {
    for (n of nodes) {
        if (n.removed) continue;
        switch (n.kind) {
            .comment => {
                try out.appendSlice(alloc, "/*");
                try out.appendSlice(alloc, n.text);
                try out.appendSlice(alloc, "*/");
            },
            .rule => {
                let has_sel = false;
                for (s of n.selectors) {
                    if (!s.removed) { has_sel = true; break; }
                }
                let has_decl = false;
                for (d of n.declarations) {
                    if (!d.removed) { has_decl = true; break; }
                }
                if (!has_sel or !has_decl) continue;
                let first_sel = true;
                for (s of n.selectors) {
                    if (s.removed) continue;
                    if (!first_sel) try out.append(alloc, ',');
                    first_sel = false;
                    try out.appendSlice(alloc, s.raw);
                }
                try out.append(alloc, '{');
                try generateDeclarations(alloc, out, n.declarations);
                try out.append(alloc, '}');
            },
            .atrule => {
                try out.append(alloc, '@');
                try out.appendSlice(alloc, n.at_name);
                if (n.at_prelude.len > 0) {
                    if (n.at_prelude[0] != '(') try out.append(alloc, ' ');
                    try out.appendSlice(alloc, n.at_prelude);
                }
                if (!n.has_block) {
                    try out.append(alloc, ';');
                } else {
                    try out.append(alloc, '{');
                    if (n.children.len > 0) {
                        try generateNodes(alloc, out, n.children);
                    } else {
                        try generateDeclarations(alloc, out, n.declarations);
                    }
                    try out.append(alloc, '}');
                }
            },
        }
    }
}

pub fn generateStyleSheet(alloc: std.mem.Allocator, sheet: StyleSheet): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    try generateNodes(alloc, &out, sheet.nodes);
    return out.toOwnedSlice(alloc);
}

pub fn generateDeclarationBlock(alloc: std.mem.Allocator, decls: []const Declaration): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    try generateDeclarations(alloc, &out, decls);
    return out.toOwnedSlice(alloc);
}
