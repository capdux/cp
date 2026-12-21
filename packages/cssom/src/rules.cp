// CSSOM Rule classes and CSSStyleSheet
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import {
    CssomError,
    STYLE_RULE,
    IMPORT_RULE,
    MEDIA_RULE,
    FONT_FACE_RULE,
    KEYFRAMES_RULE,
    KEYFRAME_RULE,
    SUPPORTS_RULE,
    DOCUMENT_RULE,
    HOST_RULE,
    MediaList,
    MatcherList,
    isCssSpace,
    trimCss,
} from "./types.cp";
import { CSSStyleDeclaration } from "./style_decl.cp";

pub struct CSSStyleRule {
    pub alloc: std.mem.Allocator,
    pub selector_text: []u8,
    pub style: CSSStyleDeclaration,

    pub static fn init(alloc: std.mem.Allocator): CSSStyleRule {
        return CSSStyleRule {
            alloc: alloc,
            selector_text: &.{},
            style: CSSStyleDeclaration.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.selector_text.len > 0) unsafe { _.alloc.free(_.selector_text); }
        _.style.deinit();
    }

    pub fn setSelectorText(*_, sel: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, sel) };
        if (_.selector_text.len > 0) unsafe { _.alloc.free(_.selector_text); }
        _.selector_text = dup;
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        if (_.selector_text.len == 0) return unsafe { alloc.dupe(u8, "") };
        const st = try _.style.cssText(alloc);
        defer { unsafe { alloc.free(st); } }
        return std.fmt.allocPrint(alloc, "{s} {{{s}}}", .{ _.selector_text, st });
    }

    pub fn setCssText(*_, text: []const u8): void! {
        let parsed = try CSSStyleRule.parse(_.alloc, text);
        _.deinit();
        _.* = parsed;
    }

    pub fn clone(alloc: std.mem.Allocator): CSSStyleRule! {
        let out = CSSStyleRule.init(alloc);
        errdefer out.deinit();
        if (_.selector_text.len > 0) out.selector_text = try unsafe { alloc.dupe(u8, _.selector_text) };
        out.style.deinit();
        out.style = try _.style.clone(alloc);
        return out;
    }

    /// Lightweight single-rule parser matching CSSStyleRule.parse
    pub static fn parse(alloc: std.mem.Allocator, rule_text: []const u8): CSSStyleRule! {
        let rule = CSSStyleRule.init(alloc);
        errdefer rule.deinit();
        let state: u8 = 0; // 0=selector, 1=name, 2=value
        let buf = OwnedBytes.init(alloc);
        let name = OwnedBytes.init(alloc);
        let priority: []const u8 = "";
        let i: usize = 0;

        while (i < rule_text.len) {
            const c = rule_text[i];
            if (isCssSpace(c)) {
                if (state == 0 || state == 2) {
                    if (i == 0 || !isCssSpace(rule_text[i - 1])) try buf.appendByte(' ');
                }
                i += 1;
                continue;
            }
            if (c == '"' || c == '\'') {
                const quote = c;
                const end_pos = std.mem.indexOfScalarPos(u8, rule_text, i + 1, quote) ??
                    return if (quote == '"') CssomError.UnmatchedDoubleQuote else CssomError.UnmatchedSingleQuote;
                try buf.appendSlice(rule_text[i..(end_pos + 1)]);
                i = end_pos + 1;
                continue;
            }
            if (c == '/' && i + 1 < rule_text.len && rule_text[i + 1] == '*') {
                const close = std.mem.indexOfPos(u8, rule_text, i + 2, "*/") ?? return CssomError.MissingCommentEnd;
                i = close + 2;
                continue;
            }
            if (c == '{') {
                if (state == 0) {
                    try rule.setSelectorText(trimCss(buf.items));
                    buf.clearRetainingCapacity();
                    state = 1;
                }
                i += 1;
                continue;
            }
            if (c == ':') {
                if (state == 1) {
                    name.clearRetainingCapacity();
                    try name.appendSlice(trimCss(buf.items));
                    buf.clearRetainingCapacity();
                    state = 2;
                } else {
                    try buf.appendByte(c);
                }
                i += 1;
                continue;
            }
            if (c == '!' && state == 2 && i + 10 <= rule_text.len && strEq(rule_text[i..(i + 10)], "!important")) {
                priority = "important";
                i += 10;
                continue;
            }
            if (c == ';') {
                if (state == 2) {
                    try rule.style.setProperty(name.items, trimCss(buf.items), priority);
                    priority = "";
                    buf.clearRetainingCapacity();
                    state = 1;
                } else {
                    try buf.appendByte(c);
                }
                i += 1;
                continue;
            }
            if (c == '}') {
                if (state == 2) {
                    try rule.style.setProperty(name.items, trimCss(buf.items), priority);
                    priority = "";
                    buf.clearRetainingCapacity();
                } else if (state == 1) {
                    break;
                } else {
                    try buf.appendByte(c);
                }
                state = 0;
                i += 1;
                continue;
            }
            try buf.appendByte(c);
            i += 1;
        }
        return rule;
    }
}

pub struct CSSImportRule {
    pub alloc: std.mem.Allocator,
    pub href: []u8,
    pub media: MediaList,

    pub static fn init(alloc: std.mem.Allocator): CSSImportRule {
        return CSSImportRule {
            alloc: alloc,
            href: &.{},
            media: MediaList.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.href.len > 0) unsafe { _.alloc.free(_.href); }
        _.media.deinit();
    }

    pub fn setHref(*_, url: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, url) };
        if (_.href.len > 0) unsafe { _.alloc.free(_.href); }
        _.href = dup;
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const mt = try _.media.mediaText(alloc);
        defer { unsafe { alloc.free(mt); } }
        if (mt.len > 0) {
            return std.fmt.allocPrint(alloc, "@import url({s}) {s};", .{ _.href, mt });
        }
        return std.fmt.allocPrint(alloc, "@import url({s});", .{_.href});
    }

    pub fn setCssText(*_, css_text: []const u8): void! {
        let state: u8 = 0; // 0=init, 1=after-import, 2=url, 3=media
        let buf = OwnedBytes.init(_.alloc);
        let i: usize = 0;

        while (i < css_text.len) {
            const c = css_text[i];
            if (isCssSpace(c)) {
                if (state == 1) {
                    state = 2;
                } else {
                    try buf.appendByte(c);
                }
                i += 1;
                continue;
            }
            if (c == '@' && state == 0 && i + 7 <= css_text.len && strEq(css_text[i..(i + 7)], "@import")) {
                state = 1;
                i += 7;
                buf.clearRetainingCapacity();
                continue;
            }
            if (c == 'u' && state == 2 && i + 4 <= css_text.len && strEq(css_text[i..(i + 4)], "url(")) {
                const close = std.mem.indexOfScalarPos(u8, css_text, i + 4, ')') ?? return CssomError.MissingImportParen;
                let url = css_text[(i + 4)..close];
                if (url.len >= 2 && url[0] == url[url.len - 1] && (url[0] == '"' || url[0] == '\'')) {
                    url = url[1..(url.len - 1)];
                }
                try _.setHref(url);
                i = close + 1;
                state = 3;
                buf.clearRetainingCapacity();
                continue;
            }
            if ((c == '"' || c == '\'') && state == 2) {
                const close = std.mem.indexOfScalarPos(u8, css_text, i + 1, c) ?? return CssomError.MissingImportQuote;
                try _.setHref(css_text[(i + 1)..close]);
                i = close + 1;
                state = 3;
                buf.clearRetainingCapacity();
                continue;
            }
            if (c == ';') {
                if (state == 3 && buf.items.len > 0) {
                    try _.media.setMediaText(trimCss(buf.items));
                }
                i += 1;
                continue;
            }
            if (state == 3) try buf.appendByte(c);
            i += 1;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): CSSImportRule! {
        let out = CSSImportRule.init(alloc);
        errdefer out.deinit();
        if (_.href.len > 0) out.href = try unsafe { alloc.dupe(u8, _.href) };
        out.media.deinit();
        out.media = try _.media.clone(alloc);
        return out;
    }
}

pub struct CSSFontFaceRule {
    pub alloc: std.mem.Allocator,
    pub style: CSSStyleDeclaration,

    pub static fn init(alloc: std.mem.Allocator): CSSFontFaceRule {
        return CSSFontFaceRule { alloc: alloc, style: CSSStyleDeclaration.init(alloc) };
    }

    pub fn deinit(*_) { _.style.deinit(); }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const st = try _.style.cssText(alloc);
        defer { unsafe { alloc.free(st); } }
        return std.fmt.allocPrint(alloc, "@font-face {{{s}}}", .{st});
    }

    pub fn clone(alloc: std.mem.Allocator): CSSFontFaceRule! {
        return CSSFontFaceRule { alloc: alloc, style: try _.style.clone(alloc) };
    }
}

pub struct CSSKeyframeRule {
    pub alloc: std.mem.Allocator,
    pub key_text: []u8,
    pub style: CSSStyleDeclaration,

    pub static fn init(alloc: std.mem.Allocator): CSSKeyframeRule {
        return CSSKeyframeRule { alloc: alloc, key_text: &.{}, style: CSSStyleDeclaration.init(alloc) };
    }

    pub fn deinit(*_) {
        if (_.key_text.len > 0) unsafe { _.alloc.free(_.key_text); }
        _.style.deinit();
    }

    pub fn setKeyText(*_, kt: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, kt) };
        if (_.key_text.len > 0) unsafe { _.alloc.free(_.key_text); }
        _.key_text = dup;
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const st = try _.style.cssText(alloc);
        defer { unsafe { alloc.free(st); } }
        return std.fmt.allocPrint(alloc, "{s} {{{s}}}", .{ _.key_text, st });
    }

    pub fn clone(alloc: std.mem.Allocator): CSSKeyframeRule! {
        let out = CSSKeyframeRule.init(alloc);
        errdefer out.deinit();
        if (_.key_text.len > 0) out.key_text = try unsafe { alloc.dupe(u8, _.key_text) };
        out.style.deinit();
        out.style = try _.style.clone(alloc);
        return out;
    }
}

fn joinChildRulesCssText(alloc: std.mem.Allocator, rules: []const *CSSRule, sep: []const u8): []u8! {
    let buf = OwnedBytes.init(alloc);
    for (i of 0..rules.len) {
        if (i > 0 && sep.len > 0) try buf.appendSlice(sep);
        const rt = try rules[i].cssText(alloc);
        defer { unsafe { alloc.free(rt); } }
        try buf.appendSlice(rt);
    }
    return buf.toOwnedSlice();
}

fn cloneRuleList(alloc: std.mem.Allocator, src: []const *CSSRule): std.ArrayList(*CSSRule)! {
    let out: std.ArrayList(*CSSRule) = .empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[i].deinit();
            unsafe { alloc.destroy(out.items[i]); }
        }
        out.deinit(alloc);
    }
    for (i of 0..src.len) {
        const cloned = try src[i].clone(alloc);
        try out.append(alloc, cloned);
    }
    return out;
}

fn freeRuleList(alloc: std.mem.Allocator, list: *std.ArrayList(*CSSRule)) {
    for (i of 0..list.items.len) {
        list.items[i].deinit();
        unsafe { alloc.destroy(list.items[i]); }
    }
    list.deinit(alloc);
}

pub struct CSSMediaRule {
    pub alloc: std.mem.Allocator,
    pub media: MediaList,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSMediaRule {
        return CSSMediaRule { alloc: alloc, media: MediaList.init(alloc), css_rules: .empty };
    }

    pub fn deinit(*_) {
        _.media.deinit();
        freeRuleList(_.alloc, &_.css_rules);
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const mt = try _.media.mediaText(alloc);
        defer { unsafe { alloc.free(mt); } }
        const inner = try joinChildRulesCssText(alloc, _.css_rules.items, "");
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "@media {s} {{{s}}}", .{ mt, inner });
    }

    pub fn clone(alloc: std.mem.Allocator): CSSMediaRule! {
        let media = try _.media.clone(alloc);
        errdefer media.deinit();
        const rules = try cloneRuleList(alloc, _.css_rules.items);
        return CSSMediaRule { alloc: alloc, media: media, css_rules: rules };
    }
}

pub struct CSSSupportsRule {
    pub alloc: std.mem.Allocator,
    pub condition_text: []u8,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSSupportsRule {
        return CSSSupportsRule { alloc: alloc, condition_text: &.{}, css_rules: .empty };
    }

    pub fn deinit(*_) {
        if (_.condition_text.len > 0) unsafe { _.alloc.free(_.condition_text); }
        freeRuleList(_.alloc, &_.css_rules);
    }

    pub fn setConditionText(*_, cond: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, cond) };
        if (_.condition_text.len > 0) unsafe { _.alloc.free(_.condition_text); }
        _.condition_text = dup;
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const inner = try joinChildRulesCssText(alloc, _.css_rules.items, "");
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "@supports {s} {{{s}}}", .{ _.condition_text, inner });
    }

    pub fn clone(alloc: std.mem.Allocator): CSSSupportsRule! {
        let out = CSSSupportsRule.init(alloc);
        errdefer out.deinit();
        if (_.condition_text.len > 0) out.condition_text = try unsafe { alloc.dupe(u8, _.condition_text) };
        out.css_rules = try cloneRuleList(alloc, _.css_rules.items);
        return out;
    }
}

pub struct CSSDocumentRule {
    pub alloc: std.mem.Allocator,
    pub matcher: MatcherList,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSDocumentRule {
        return CSSDocumentRule { alloc: alloc, matcher: MatcherList.init(alloc), css_rules: .empty };
    }

    pub fn deinit(*_) {
        _.matcher.deinit();
        freeRuleList(_.alloc, &_.css_rules);
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const mt = try _.matcher.matcherText(alloc);
        defer { unsafe { alloc.free(mt); } }
        const inner = try joinChildRulesCssText(alloc, _.css_rules.items, "");
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "@-moz-document {s} {{{s}}}", .{ mt, inner });
    }

    pub fn clone(alloc: std.mem.Allocator): CSSDocumentRule! {
        let matcher = try _.matcher.clone(alloc);
        errdefer matcher.deinit();
        const rules = try cloneRuleList(alloc, _.css_rules.items);
        return CSSDocumentRule { alloc: alloc, matcher: matcher, css_rules: rules };
    }
}

pub struct CSSHostRule {
    pub alloc: std.mem.Allocator,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSHostRule {
        return CSSHostRule { alloc: alloc, css_rules: .empty };
    }

    pub fn deinit(*_) { freeRuleList(_.alloc, &_.css_rules); }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const inner = try joinChildRulesCssText(alloc, _.css_rules.items, "");
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "@host {{{s}}}", .{inner});
    }

    pub fn clone(alloc: std.mem.Allocator): CSSHostRule! {
        return CSSHostRule { alloc: alloc, css_rules: try cloneRuleList(alloc, _.css_rules.items) };
    }
}

pub struct CSSKeyframesRule {
    pub alloc: std.mem.Allocator,
    pub name: []u8,
    pub vendor_prefix: []u8,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSKeyframesRule {
        return CSSKeyframesRule { alloc: alloc, name: &.{}, vendor_prefix: &.{}, css_rules: .empty };
    }

    pub fn deinit(*_) {
        if (_.name.len > 0) unsafe { _.alloc.free(_.name); }
        if (_.vendor_prefix.len > 0) unsafe { _.alloc.free(_.vendor_prefix); }
        freeRuleList(_.alloc, &_.css_rules);
    }

    pub fn setName(*_, n: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, n) };
        if (_.name.len > 0) unsafe { _.alloc.free(_.name); }
        _.name = dup;
    }

    pub fn setVendorPrefix(*_, vp: []const u8): void! {
        const dup = try unsafe { _.alloc.dupe(u8, vp) };
        if (_.vendor_prefix.len > 0) unsafe { _.alloc.free(_.vendor_prefix); }
        _.vendor_prefix = dup;
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        const inner = try joinChildRulesCssText(alloc, _.css_rules.items, "\n");
        defer { unsafe { alloc.free(inner); } }
        return std.fmt.allocPrint(alloc, "@{s}keyframes {s} {{\n{s}\n}}", .{ _.vendor_prefix, _.name, inner });
    }

    pub fn clone(alloc: std.mem.Allocator): CSSKeyframesRule! {
        let out = CSSKeyframesRule.init(alloc);
        errdefer out.deinit();
        if (_.name.len > 0) out.name = try unsafe { alloc.dupe(u8, _.name) };
        if (_.vendor_prefix.len > 0) out.vendor_prefix = try unsafe { alloc.dupe(u8, _.vendor_prefix) };
        out.css_rules = try cloneRuleList(alloc, _.css_rules.items);
        return out;
    }
}

pub enum CSSRuleKind {
    style,
    import_rule,
    media,
    font_face,
    keyframes,
    keyframe,
    supports,
    document,
    host,
}

pub struct CSSRule {
    pub kind: CSSRuleKind,
    pub starts: usize = 0,
    pub ends: usize = 0,
    pub style_rule: CSSStyleRule? = null,
    pub import_rule: CSSImportRule? = null,
    pub media_rule: CSSMediaRule? = null,
    pub font_face_rule: CSSFontFaceRule? = null,
    pub keyframes_rule: CSSKeyframesRule? = null,
    pub keyframe_rule: CSSKeyframeRule? = null,
    pub supports_rule: CSSSupportsRule? = null,
    pub document_rule: CSSDocumentRule? = null,
    pub host_rule: CSSHostRule? = null,

    pub fn ruleType(): u16 {
        if (_.kind == .style) return STYLE_RULE;
        if (_.kind == .import_rule) return IMPORT_RULE;
        if (_.kind == .media) return MEDIA_RULE;
        if (_.kind == .font_face) return FONT_FACE_RULE;
        if (_.kind == .keyframes) return KEYFRAMES_RULE;
        if (_.kind == .keyframe) return KEYFRAME_RULE;
        if (_.kind == .supports) return SUPPORTS_RULE;
        if (_.kind == .document) return DOCUMENT_RULE;
        return HOST_RULE;
    }

    pub fn deinit(*_) {
        if (_.kind == .style) { if (_.style_rule != null) _.style_rule.?.deinit(); }
        else if (_.kind == .import_rule) { if (_.import_rule != null) _.import_rule.?.deinit(); }
        else if (_.kind == .media) { if (_.media_rule != null) _.media_rule.?.deinit(); }
        else if (_.kind == .font_face) { if (_.font_face_rule != null) _.font_face_rule.?.deinit(); }
        else if (_.kind == .keyframes) { if (_.keyframes_rule != null) _.keyframes_rule.?.deinit(); }
        else if (_.kind == .keyframe) { if (_.keyframe_rule != null) _.keyframe_rule.?.deinit(); }
        else if (_.kind == .supports) { if (_.supports_rule != null) _.supports_rule.?.deinit(); }
        else if (_.kind == .document) { if (_.document_rule != null) _.document_rule.?.deinit(); }
        else if (_.kind == .host) { if (_.host_rule != null) _.host_rule.?.deinit(); }
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        if (_.kind == .style) return _.style_rule.?.cssText(alloc);
        if (_.kind == .import_rule) return _.import_rule.?.cssText(alloc);
        if (_.kind == .media) return _.media_rule.?.cssText(alloc);
        if (_.kind == .font_face) return _.font_face_rule.?.cssText(alloc);
        if (_.kind == .keyframes) return _.keyframes_rule.?.cssText(alloc);
        if (_.kind == .keyframe) return _.keyframe_rule.?.cssText(alloc);
        if (_.kind == .supports) return _.supports_rule.?.cssText(alloc);
        if (_.kind == .document) return _.document_rule.?.cssText(alloc);
        return _.host_rule.?.cssText(alloc);
    }

    pub fn appendChildRule(*_, child: *CSSRule): void! {
        if (_.kind == .media) try _.media_rule.?.css_rules.append(_.media_rule.?.alloc, child);
        else if (_.kind == .supports) try _.supports_rule.?.css_rules.append(_.supports_rule.?.alloc, child);
        else if (_.kind == .document) try _.document_rule.?.css_rules.append(_.document_rule.?.alloc, child);
        else if (_.kind == .host) try _.host_rule.?.css_rules.append(_.host_rule.?.alloc, child);
        else if (_.kind == .keyframes) try _.keyframes_rule.?.css_rules.append(_.keyframes_rule.?.alloc, child);
    }

    pub fn styleDeclMut(*_): (*CSSStyleDeclaration)? {
        if (_.kind == .style) return &_.style_rule.?.style;
        if (_.kind == .font_face) return &_.font_face_rule.?.style;
        if (_.kind == .keyframe) return &_.keyframe_rule.?.style;
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): (*CSSRule)! {
        let out = try unsafe { alloc.create(CSSRule) };
        errdefer { unsafe { alloc.destroy(out); } }
        out.* = CSSRule { kind: _.kind, starts: _.starts, ends: _.ends };
        if (_.kind == .style) out.style_rule = try _.style_rule.?.clone(alloc);
        else if (_.kind == .import_rule) out.import_rule = try _.import_rule.?.clone(alloc);
        else if (_.kind == .media) out.media_rule = try _.media_rule.?.clone(alloc);
        else if (_.kind == .font_face) out.font_face_rule = try _.font_face_rule.?.clone(alloc);
        else if (_.kind == .keyframes) out.keyframes_rule = try _.keyframes_rule.?.clone(alloc);
        else if (_.kind == .keyframe) out.keyframe_rule = try _.keyframe_rule.?.clone(alloc);
        else if (_.kind == .supports) out.supports_rule = try _.supports_rule.?.clone(alloc);
        else if (_.kind == .document) out.document_rule = try _.document_rule.?.clone(alloc);
        else out.host_rule = try _.host_rule.?.clone(alloc);
        return out;
    }
}

pub struct CSSStyleSheet {
    pub alloc: std.mem.Allocator,
    pub css_rules: std.ArrayList(*CSSRule),

    pub static fn init(alloc: std.mem.Allocator): CSSStyleSheet {
        return CSSStyleSheet { alloc: alloc, css_rules: .empty };
    }

    pub fn deinit(*_) {
        freeRuleList(_.alloc, &_.css_rules);
    }

    pub fn deleteRule(*_, index: usize): void! {
        if (index >= _.css_rules.items.len) return CssomError.IndexSizeError;
        const removed = _.css_rules.orderedRemove(index);
        removed.deinit();
        unsafe { _.alloc.destroy(removed); }
    }

    pub fn toString(alloc: std.mem.Allocator): []u8! {
        let buf = OwnedBytes.init(alloc);
        for (i of 0.._.css_rules.items.len) {
            const rt = try _.css_rules.items[i].cssText(alloc);
            defer { unsafe { alloc.free(rt); } }
            try buf.appendSlice(rt);
            try buf.appendByte('\n');
        }
        return buf.toOwnedSlice();
    }

    pub fn clone(alloc: std.mem.Allocator): CSSStyleSheet! {
        return CSSStyleSheet {
            alloc: alloc,
            css_rules: try cloneRuleList(alloc, _.css_rules.items),
        };
    }
}
