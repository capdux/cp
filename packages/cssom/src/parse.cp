// CSSOM full CSS parser state machine & stylesheet clone/insertRule
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { strEq, isAlpha, isDigit } from "cap:ascii";
import {
    CssomError,
    CSSValueExpression,
    isCssSpace,
    trimCss,
} from "./types.cp";
import {
    CSSRule,
    CSSRuleKind,
    CSSStyleRule,
    CSSImportRule,
    CSSFontFaceRule,
    CSSKeyframeRule,
    CSSMediaRule,
    CSSSupportsRule,
    CSSDocumentRule,
    CSSHostRule,
    CSSKeyframesRule,
    CSSStyleSheet,
} from "./rules.cp";

enum ParseState {
    before_selector,
    selector,
    at_rule,
    at_block,
    condition_block,
    host_rule_begin,
    import_rule_begin,
    import_rule,
    font_face_rule_begin,
    keyframes_rule_begin,
    keyframe_rule_begin,
    document_rule_begin,
    before_name,
    name,
    before_value,
    value,
    value_parenthesis,
}

fn isSignificantWhitespace(state: ParseState): bool {
    return state == .selector ||
        state == .value ||
        state == .value_parenthesis ||
        state == .at_rule ||
        state == .import_rule_begin ||
        state == .import_rule ||
        state == .at_block ||
        state == .condition_block ||
        state == .document_rule_begin;
}

fn startsWithAt(s: []const u8, pos: usize, pat: []const u8): bool {
    if (pos + pat.len > s.len) return false;
    return strEq(s[pos..(pos + pat.len)], pat);
}

fn isWordChar(c: u8): bool {
    return isAlpha(c) || isDigit(c) || c == '_';
}

/// Matches /@(-(?:\w+-)+)?keyframes/ at exact position `pos`
fn matchAtKeyframes(token: []const u8, pos: usize): struct { matched: bool, total_len: usize, vendor_prefix: []const u8 } {
    if (pos >= token.len || token[pos] != '@') {
        return .{ matched: false, total_len: 0, vendor_prefix: "" };
    }
    let cur = pos + 1;
    let vp_start = cur;
    let vp_end = cur;
    if (cur < token.len && token[cur] == '-') {
        let p = cur + 1;
        let groups: usize = 0;
        while (p < token.len) {
            const w_start = p;
            while (p < token.len && isWordChar(token[p])) p += 1;
            if (p > w_start && p < token.len && token[p] == '-') {
                p += 1;
                groups += 1;
                if (startsWithAt(token, p, "keyframes")) {
                    vp_end = p;
                    cur = p;
                    break;
                }
            } else {
                break;
            }
        }
        if (groups == 0 || cur == vp_start) {
            return .{ matched: false, total_len: 0, vendor_prefix: "" };
        }
    }
    if (startsWithAt(token, cur, "keyframes")) {
        return .{
            matched: true,
            total_len: (cur + 9) - pos,
            vendor_prefix: token[vp_start..vp_end],
        };
    }
    return .{ matched: false, total_len: 0, vendor_prefix: "" };
}

fn makeRule(alloc: std.mem.Allocator, kind: CSSRuleKind, starts: usize): (*CSSRule)! {
    let r = try unsafe { alloc.create(CSSRule) };
    errdefer { unsafe { alloc.destroy(r); } }
    r.* = CSSRule { kind: kind, starts: starts };
    if (kind == .style) r.style_rule = CSSStyleRule.init(alloc);
    else if (kind == .import_rule) r.import_rule = CSSImportRule.init(alloc);
    else if (kind == .media) r.media_rule = CSSMediaRule.init(alloc);
    else if (kind == .font_face) r.font_face_rule = CSSFontFaceRule.init(alloc);
    else if (kind == .keyframes) r.keyframes_rule = CSSKeyframesRule.init(alloc);
    else if (kind == .keyframe) r.keyframe_rule = CSSKeyframeRule.init(alloc);
    else if (kind == .supports) r.supports_rule = CSSSupportsRule.init(alloc);
    else if (kind == .document) r.document_rule = CSSDocumentRule.init(alloc);
    else r.host_rule = CSSHostRule.init(alloc);
    return r;
}

fn destroyRule(alloc: std.mem.Allocator, r: *CSSRule) {
    r.deinit();
    unsafe { alloc.destroy(r); }
}

fn clearRuleSlot(alloc: std.mem.Allocator, slot: *((*CSSRule)?)) {
    if (r := slot.*) {
        destroyRule(alloc, r);
        slot.* = null;
    }
}

/// Parse a CSS stylesheet string into a CSSStyleSheet AST.
pub fn parse(alloc: std.mem.Allocator, token: []const u8): CSSStyleSheet! {
    let sheet = CSSStyleSheet.init(alloc);
    errdefer sheet.deinit();

    let state = ParseState.before_selector;
    let buffer = OwnedBytes.init(alloc);
    let prop_name = OwnedBytes.init(alloc);
    let priority: []const u8 = "";
    let value_paren_depth: usize = 0;

    let ancestor_rules = ManagedVec<*CSSRule>.init(alloc);
    defer {
        for (k of 0..ancestor_rules.items.len) destroyRule(alloc, ancestor_rules.items[k]);
        ancestor_rules.deinit();
    }

    let current_scope: (*CSSRule)? = null; // null == sheet
    let active_rule: (*CSSRule)? = null;
    errdefer {
        clearRuleSlot(alloc, &active_rule);
        clearRuleSlot(alloc, &current_scope);
    }

    let i: usize = 0;
    while (i < token.len) {
        const ch = token[i];

        if (isCssSpace(ch)) {
            if (isSignificantWhitespace(state)) try buffer.appendByte(ch);
            i += 1;
            continue;
        }

        if (ch == '"' || ch == '\'') {
            const quote = ch;
            let idx = i + 1;
            let found = false;
            while (idx < token.len) {
                if (token[idx] == quote && token[idx - 1] != '\\') {
                    idx += 1;
                    found = true;
                    break;
                }
                idx += 1;
            }
            if (!found) {
                return if (quote == '"') CssomError.UnmatchedDoubleQuote else CssomError.UnmatchedSingleQuote;
            }
            try buffer.appendSlice(token[i..idx]);
            i = idx;
            if (state == .before_value) state = .value
            else if (state == .import_rule_begin) state = .import_rule;
            continue;
        }

        if (ch == '/') {
            if (i + 1 < token.len && token[i + 1] == '*') {
                const close = std.mem.indexOfPos(u8, token, i + 2, "*/") ?? return CssomError.MissingCommentEnd;
                i = close + 2;
            } else {
                try buffer.append(alloc, ch);
                i += 1;
            }
            if (state == .import_rule_begin) {
                try buffer.append(alloc, ' ');
                state = .import_rule;
            }
            continue;
        }

        if (ch == '@') {
            if (startsWithAt(token, i, "@-moz-document")) {
                clearRuleSlot(alloc, &active_rule);
                active_rule = try makeRule(alloc, .document, i);
                state = .document_rule_begin;
                i += 14;
                buffer.clearRetainingCapacity();
                continue;
            } else if (startsWithAt(token, i, "@media")) {
                clearRuleSlot(alloc, &active_rule);
                active_rule = try makeRule(alloc, .media, i);
                state = .at_block;
                i += 6;
                buffer.clearRetainingCapacity();
                continue;
            } else if (startsWithAt(token, i, "@supports")) {
                clearRuleSlot(alloc, &active_rule);
                active_rule = try makeRule(alloc, .supports, i);
                state = .condition_block;
                i += 9;
                buffer.clearRetainingCapacity();
                continue;
            } else if (startsWithAt(token, i, "@host")) {
                clearRuleSlot(alloc, &active_rule);
                active_rule = try makeRule(alloc, .host, i);
                state = .host_rule_begin;
                i += 5;
                buffer.clearRetainingCapacity();
                continue;
            } else if (startsWithAt(token, i, "@import")) {
                clearRuleSlot(alloc, &active_rule);
                state = .import_rule_begin;
                i += 7;
                try buffer.appendSlice(alloc, "@import");
                continue;
            } else if (startsWithAt(token, i, "@font-face")) {
                clearRuleSlot(alloc, &active_rule);
                active_rule = try makeRule(alloc, .font_face, i);
                state = .font_face_rule_begin;
                i += 10;
                buffer.clearRetainingCapacity();
                continue;
            } else {
                const kf = matchAtKeyframes(token, i);
                if (kf.matched) {
                    clearRuleSlot(alloc, &active_rule);
                    let r = try makeRule(alloc, .keyframes, i);
                    if (kf.vendor_prefix.len > 0) try r.keyframes_rule.?.setVendorPrefix(kf.vendor_prefix);
                    active_rule = r;
                    state = .keyframes_rule_begin;
                    i += kf.total_len;
                    buffer.clearRetainingCapacity();
                    continue;
                } else if (state == .selector) {
                    state = .at_rule;
                }
            }
            try buffer.append(alloc, ch);
            i += 1;
            continue;
        }

        if (ch == '{') {
            if (state == .selector || state == .at_rule) {
                if (active_rule != null) {
                    let rule_ptr = active_rule.?;
                    if (rule_ptr.kind == .style) {
                        try rule_ptr.style_rule.?.setSelectorText(trimCss(buffer.items));
                        rule_ptr.style_rule.?.style.starts = i;
                    }
                }
                buffer.clearRetainingCapacity();
                state = .before_name;
            } else if (state == .at_block) {
                if (active_rule != null) {
                    try active_rule.?.media_rule.?.media.setMediaText(trimCss(buffer.items));
                    if (current_scope != null) try ancestor_rules.append(alloc, current_scope.?);
                    current_scope = active_rule;
                    active_rule = null;
                }
                buffer.clearRetainingCapacity();
                state = .before_selector;
            } else if (state == .condition_block) {
                if (active_rule != null) {
                    try active_rule.?.supports_rule.?.setConditionText(trimCss(buffer.items));
                    if (current_scope != null) try ancestor_rules.append(alloc, current_scope.?);
                    current_scope = active_rule;
                    active_rule = null;
                }
                buffer.clearRetainingCapacity();
                state = .before_selector;
            } else if (state == .host_rule_begin) {
                if (active_rule != null) {
                    if (current_scope != null) try ancestor_rules.append(alloc, current_scope.?);
                    current_scope = active_rule;
                    active_rule = null;
                }
                buffer.clearRetainingCapacity();
                state = .before_selector;
            } else if (state == .font_face_rule_begin) {
                buffer.clearRetainingCapacity();
                state = .before_name;
            } else if (state == .keyframes_rule_begin) {
                if (active_rule != null) {
                    try active_rule.?.keyframes_rule.?.setName(trimCss(buffer.items));
                    if (current_scope != null) try ancestor_rules.append(alloc, current_scope.?);
                    current_scope = active_rule;
                    active_rule = null;
                }
                buffer.clearRetainingCapacity();
                state = .keyframe_rule_begin;
            } else if (state == .keyframe_rule_begin) {
                clearRuleSlot(alloc, &active_rule);
                let kf_rule = try makeRule(alloc, .keyframe, i);
                try kf_rule.keyframe_rule.?.setKeyText(trimCss(buffer.items));
                active_rule = kf_rule;
                buffer.clearRetainingCapacity();
                state = .before_name;
            } else if (state == .document_rule_begin) {
                if (active_rule != null) {
                    try active_rule.?.document_rule.?.matcher.setMatcherText(trimCss(buffer.items));
                    if (current_scope != null) try ancestor_rules.append(alloc, current_scope.?);
                    current_scope = active_rule;
                    active_rule = null;
                }
                buffer.clearRetainingCapacity();
                state = .before_selector;
            }
            i += 1;
            continue;
        }

        if (ch == ':') {
            if (state == .name) {
                prop_name.clearRetainingCapacity();
                try prop_name.appendSlice(alloc, trimCss(buffer.items));
                buffer.clearRetainingCapacity();
                state = .before_value;
            } else {
                try buffer.append(alloc, ch);
            }
            i += 1;
            continue;
        }

        if (ch == '(') {
            if (state == .value) {
                if (strEq(trimCss(buffer.items), "expression")) {
                    const expr_parser = CSSValueExpression.init(token, i);
                    const info = try expr_parser.parse(alloc);
                    defer { unsafe { alloc.free(info.expression); } }
                    try buffer.appendSlice(alloc, info.expression);
                    i = info.idx + 1;
                    continue;
                }
                state = .value_parenthesis;
                value_paren_depth = 1;
                try buffer.append(alloc, ch);
            } else if (state == .value_parenthesis) {
                value_paren_depth += 1;
                try buffer.append(alloc, ch);
            } else {
                try buffer.append(alloc, ch);
            }
            i += 1;
            continue;
        }

        if (ch == ')') {
            if (state == .value_parenthesis) {
                if (value_paren_depth > 0) value_paren_depth -= 1;
                if (value_paren_depth == 0) state = .value;
            }
            try buffer.append(alloc, ch);
            i += 1;
            continue;
        }

        if (ch == '!') {
            if (state == .value && startsWithAt(token, i, "!important")) {
                priority = "important";
                i += 10;
                continue;
            }
            try buffer.append(alloc, ch);
            i += 1;
            continue;
        }

        if (ch == ';') {
            if (state == .value) {
                if (active_rule != null) {
                    if (decl := active_rule.?.styleDeclMut()) {
                        try decl.setProperty(prop_name.items, trimCss(buffer.items), priority);
                    }
                }
                priority = "";
                buffer.clearRetainingCapacity();
                state = .before_name;
            } else if (state == .at_rule) {
                clearRuleSlot(alloc, &active_rule);
                buffer.clearRetainingCapacity();
                state = .before_selector;
            } else if (state == .import_rule) {
                let imp = try makeRule(alloc, .import_rule, i);
                errdefer destroyRule(alloc, imp);
                try buffer.append(alloc, ';');
                try imp.import_rule.?.setCssText(buffer.items);
                try sheet.css_rules.append(alloc, imp);
                buffer.clearRetainingCapacity();
                state = .before_selector;
            } else {
                try buffer.append(alloc, ch);
            }
            i += 1;
            continue;
        }

        if (ch == '}') {
            if (state == .value || state == .before_name || state == .name) {
                if (state == .value) {
                    if (active_rule != null) {
                        if (decl := active_rule.?.styleDeclMut()) {
                            try decl.setProperty(prop_name.items, trimCss(buffer.items), priority);
                        }
                    }
                    priority = "";
                }
                if (active_rule != null) {
                    let finished_rule = active_rule.?;
                    active_rule = null;
                    finished_rule.ends = i + 1;
                    if (current_scope != null) {
                        try current_scope.?.appendChildRule(finished_rule);
                    } else {
                        try sheet.css_rules.append(alloc, finished_rule);
                    }
                }
                buffer.clearRetainingCapacity();
                if (current_scope != null) {
                    state = if (current_scope.?.kind == .keyframes) .keyframe_rule_begin else .before_selector;
                } else {
                    state = .before_selector;
                }
            } else if (state == .keyframe_rule_begin || state == .before_selector || state == .selector) {
                clearRuleSlot(alloc, &active_rule);
                const finished_scope = current_scope ?? return CssomError.UnexpectedCloseBrace;
                current_scope = null;

                let attached_to_ancestor = false;
                while (ancestor_rules.items.len > 0) {
                    const anc = ancestor_rules.pop().?;
                    if (anc.kind == .media || anc.kind == .supports) {
                        try anc.appendChildRule(finished_scope);
                        current_scope = anc;
                        attached_to_ancestor = true;
                        break;
                    }
                    destroyRule(alloc, anc);
                }

                if (!attached_to_ancestor) {
                    finished_scope.ends = i + 1;
                    try sheet.css_rules.append(alloc, finished_scope);
                }
                buffer.clearRetainingCapacity();
                state = .before_selector;
            }
            i += 1;
            continue;
        }

        // Default character handling
        if (state == .before_selector) {
            clearRuleSlot(alloc, &active_rule);
            active_rule = try makeRule(alloc, .style, i);
            state = .selector;
        } else if (state == .before_name) {
            state = .name;
        } else if (state == .before_value) {
            state = .value;
        } else if (state == .import_rule_begin) {
            state = .import_rule;
        }
        try buffer.append(alloc, ch);
        i += 1;
    }

    clearRuleSlot(alloc, &active_rule);
    clearRuleSlot(alloc, &current_scope);
    return sheet;
}

/// Insert a CSS rule string at `index` into `sheet` (W3C CSSStyleSheet.insertRule).
pub fn insertRule(sheet: *CSSStyleSheet, rule_str: []const u8, index: usize): usize! {
    if (index > sheet.css_rules.items.len) return CssomError.IndexSizeError;
    let parsed = try parse(sheet.alloc, rule_str);
    defer parsed.deinit();
    if (parsed.css_rules.items.len == 0) return index;
    const rule_ptr = parsed.css_rules.orderedRemove(0);
    try sheet.css_rules.insert(sheet.alloc, index, rule_ptr);
    return index;
}

/// Deep copy a CSSStyleSheet (CSSOM.clone).
pub fn clone(alloc: std.mem.Allocator, sheet: *const CSSStyleSheet): CSSStyleSheet! {
    return sheet.clone(alloc);
}
