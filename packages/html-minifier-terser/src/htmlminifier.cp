// html-minifier-terser/src/htmlminifier.cp — Main HTML5 minification pipeline
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, strEq, trim } from "cap:ascii";
import { MinifyOptions } from "./options.cp";
import {
    AttrView,
    isEmptyElement,
    isSpecialTag,
    isBooleanAttribute,
    isEventAttribute,
    isUriTypeAttribute,
    isNumberTypeAttribute,
    isScriptTypeAttribute,
    isStyleLinkTypeAttribute,
    isAttributeRedundant,
    canDeleteEmptyAttribute,
    canRemoveElement,
    canCollapseWhitespace,
    isOptionalEndTag,
    canRemovePrecedingEndTag,
    canRemoveClosingTagAtParentEnd,
} from "./tags.cp";
import { TokenChain, TokenSorter } from "./tokenchain.cp";
import { HtmlTokenKind, HtmlAttr, HtmlToken, parseHtml } from "./htmlparser.cp";
import {
    trimWhitespace,
    collapseWhitespaceAll,
    collapseWhitespaceSmart,
    isConditionalComment,
    isIgnoredComment,
    minifyInlineCss,
    minifyInlineJs,
    buildAttr,
} from "./whitespace.cp";

const IGNORE_MARKER = "<!-- htmlmin:ignore -->";

struct NormalizedAttr {
    pub name: []u8,
    pub value: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (v := _.value) unsafe { allocator.free(v); }
    }
}

fn normalizeAttrValue(
    allocator: std.mem.Allocator,
    tag: []const u8,
    attr_name: []const u8,
    raw_value: []const u8,
    options: MinifyOptions,
    class_sorter: (*const TokenSorter)?,
): ![]u8 {
    if (eqIgnoreCase(attr_name, "class")) {
        const collapsed = try collapseWhitespaceAll(allocator, trimWhitespace(raw_value));
        if (options.sort_class_name) {
            if (sorter := class_sorter) {
                defer { unsafe { allocator.free(collapsed); } }
                return try sorter.sortClassList(allocator, collapsed);
            }
        }
        return collapsed;
    }
    if (eqIgnoreCase(attr_name, "style") && options.minify_css) {
        return try minifyInlineCss(allocator, raw_value);
    }
    if (isEventAttribute(attr_name) && options.minify_js) {
        let trimmed = trimWhitespace(raw_value);
        if (trimmed.len >= 11 && eqIgnoreCase(trimmed[0..11], "javascript:")) {
            trimmed = trimWhitespace(trimmed[11..]);
        }
        return try minifyInlineJs(allocator, trimmed);
    }
    if (isUriTypeAttribute(attr_name, tag) || isNumberTypeAttribute(attr_name, tag)) {
        return try unsafe { allocator.dupe(u8, trimWhitespace(raw_value)) };
    }
    return try unsafe { allocator.dupe(u8, raw_value) };
}

fn shouldDropAttribute(
    tag: []const u8,
    attr_name: []const u8,
    attr_val: ([]const u8)?,
    all_views: []const AttrView,
    options: MinifyOptions,
): bool {
    if (options.remove_script_type_attributes && eqIgnoreCase(tag, "script") && eqIgnoreCase(attr_name, "type")) {
        if (v := attr_val) {
            if (isScriptTypeAttribute(v)) return true;
        }
    }
    if (options.remove_style_link_type_attributes && (eqIgnoreCase(tag, "style") || eqIgnoreCase(tag, "link")) && eqIgnoreCase(attr_name, "type")) {
        if (v := attr_val) {
            if (isStyleLinkTypeAttribute(v)) return true;
        }
    }
    if (options.remove_redundant_attributes) {
        if (v := attr_val) {
            if (isAttributeRedundant(tag, attr_name, v, all_views)) return true;
        }
    }
    if (options.remove_empty_attributes) {
        if (v := attr_val) {
            if (canDeleteEmptyAttribute(tag, attr_name, v)) return true;
        }
    }
    return false;
}

fn collectSortingChains(
    allocator: std.mem.Allocator,
    tokens: []const HtmlToken,
    options: MinifyOptions,
    attr_chain: *TokenChain,
    class_chain: *TokenChain,
): !void {
    for (tok of tokens) {
        if (tok.kind != .StartTag) continue;
        for (a of tok.attrs.items) {
            if (options.sort_attributes) {
                try attr_chain.addOne(allocator, a.name);
            }
            if (options.sort_class_name && eqIgnoreCase(a.name, "class")) {
                if (v := a.value) try class_chain.addClassString(allocator, v);
            }
        }
    }
}

fn sortNormalizedAttrs(attrs: []NormalizedAttr, sorter: *const TokenSorter) {
    let i: usize = 1;
    while (i < attrs.len) {
        const key = attrs[i];
        const key_rank = sorter.rankOf(key.name);
        let j: usize = i;
        while (j > 0) {
            const prev = attrs[j - 1];
            const prev_rank = sorter.rankOf(prev.name);
            const swap = if (prev_rank != key_rank) (prev_rank > key_rank) else (std.mem.order(u8, prev.name, key.name) == .gt);
            if (!swap) break;
            attrs[j] = prev;
            j -= 1;
        }
        attrs[j] = key;
        i += 1;
    }
}

fn minifySegment(allocator: std.mem.Allocator, html: []const u8, options: MinifyOptions): ![]u8 {
    let tokens = try parseHtml(allocator, html, options.case_sensitive, options.decode_entities);
    defer {
        let ti: usize = 0;
        while (ti < tokens.items.len) {
            tokens.items[ti].deinit(allocator);
            ti += 1;
        }
        tokens.deinit(allocator);
    }

    let attr_chain = TokenChain{};
    defer attr_chain.deinit(allocator);
    let class_chain = TokenChain{};
    defer class_chain.deinit(allocator);

    let attr_sorter: TokenSorter? = null;
    defer {
        if (s := attr_sorter) {
            let mut_s = s;
            mut_s.deinit(allocator);
        }
    }
    let class_sorter: TokenSorter? = null;
    defer {
        if (s := class_sorter) {
            let mut_s = s;
            mut_s.deinit(allocator);
        }
    }

    if (options.sort_attributes || options.sort_class_name) {
        try collectSortingChains(allocator, tokens.items, options, &attr_chain, &class_chain);
        if (options.sort_attributes) attr_sorter = try attr_chain.createSorter(allocator);
        if (options.sort_class_name) class_sorter = try class_chain.createSorter(allocator);
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let open_stack: std.ArrayList([]const u8) = .empty;
    defer open_stack.deinit(allocator);

    let preserve_ws_depth: usize = 0;
    let idx: usize = 0;
    const total = tokens.items.len;

    while (idx < total) {
        const tok = tokens.items[idx];

        switch (tok.kind) {
            .Doctype => {
                if (options.use_short_doctype) {
                    try out.appendSlice(allocator, "<!doctype html>");
                } else {
                    const collapsed = try collapseWhitespaceAll(allocator, tok.text);
                    defer { unsafe { allocator.free(collapsed); } }
                    try out.appendSlice(allocator, collapsed);
                }
            },
            .Comment => {
                if (isConditionalComment(tok.text)) {
                    if (options.process_conditional_comments) {
                        try out.appendSlice(allocator, "<!--");
                        try out.appendSlice(allocator, tok.text);
                        try out.appendSlice(allocator, "-->");
                    } else {
                        try out.appendSlice(allocator, "<!--");
                        try out.appendSlice(allocator, tok.text);
                        try out.appendSlice(allocator, "-->");
                    }
                } else if (!options.remove_comments || isIgnoredComment(tok.text, options)) {
                    try out.appendSlice(allocator, "<!--");
                    try out.appendSlice(allocator, tok.text);
                    try out.appendSlice(allocator, "-->");
                }
            },
            .CData => {
                try out.appendSlice(allocator, "<![CDATA[");
                try out.appendSlice(allocator, tok.text);
                try out.appendSlice(allocator, "]]>");
            },
            .StartTag => {
                // Check removeEmptyElements: <tag></tag> with no attributes
                if (options.remove_empty_elements && !tok.unary && idx + 1 < total) {
                    const next_tok = tokens.items[idx + 1];
                    if (next_tok.kind == .EndTag && eqIgnoreCase(next_tok.name, tok.name)) {
                        let views: std.ArrayList(AttrView) = .empty;
                        defer views.deinit(allocator);
                        for (a of tok.attrs.items) try views.append(allocator, AttrView{ name: a.name, value: a.value });
                        if (canRemoveElement(tok.name, views.items)) {
                            idx += 2;
                            continue;
                        }
                    }
                }

                // Omit optional <html>, <head>, <body> start tags if they have no attributes
                if (options.remove_optional_tags && tok.attrs.items.len == 0) {
                    if (eqIgnoreCase(tok.name, "html") || eqIgnoreCase(tok.name, "head") || eqIgnoreCase(tok.name, "body")) {
                        try open_stack.append(allocator, tok.name);
                        idx += 1;
                        continue;
                    }
                }

                // Build attribute view list for redundancy checks
                let all_views: std.ArrayList(AttrView) = .empty;
                defer all_views.deinit(allocator);
                for (a of tok.attrs.items) try all_views.append(allocator, AttrView{ name: a.name, value: a.value });

                let norm_attrs: std.ArrayList(NormalizedAttr) = .empty;
                defer {
                    let ni: usize = 0;
                    while (ni < norm_attrs.items.len) {
                        norm_attrs.items[ni].deinit(allocator);
                        ni += 1;
                    }
                    norm_attrs.deinit(allocator);
                }

                const cs_ptr: (*const TokenSorter)? = if (class_sorter != null) &class_sorter.? else null;
                for (a of tok.attrs.items) {
                    if (shouldDropAttribute(tok.name, a.name, a.value, all_views.items, options)) continue;
                    let nv: ([]u8)? = null;
                    if (v := a.value) {
                        nv = try normalizeAttrValue(allocator, tok.name, a.name, v, options, cs_ptr);
                    }
                    try norm_attrs.append(allocator, NormalizedAttr{
                        name: try unsafe { allocator.dupe(u8, a.name) },
                        value: nv,
                    });
                }

                if (options.sort_attributes && attr_sorter != null && norm_attrs.items.len > 1) {
                    sortNormalizedAttrs(norm_attrs.items, &attr_sorter.?);
                }

                try out.append(allocator, '<');
                try out.appendSlice(allocator, tok.name);
                const keep_slash = tok.unary && options.keep_closing_slash;

                let ai: usize = 0;
                while (ai < norm_attrs.items.len) {
                    const na = norm_attrs.items[ai];
                    const is_last = (ai + 1 == norm_attrs.items.len);
                    const rendered = try buildAttr(allocator, na.name, na.value, keep_slash, is_last, options);
                    defer { unsafe { allocator.free(rendered); } }
                    if (!options.remove_tag_whitespace || ai == 0) {
                        try out.append(allocator, ' ');
                    } else {
                        const prev_out = out.items[out.items.len - 1];
                        if (prev_out != '"' && prev_out != '\'') try out.append(allocator, ' ');
                    }
                    try out.appendSlice(allocator, rendered);
                    ai += 1;
                }

                if (keep_slash) try out.append(allocator, '/');
                try out.append(allocator, '>');

                if (!tok.unary) {
                    try open_stack.append(allocator, tok.name);
                    if (!canCollapseWhitespace(tok.name)) preserve_ws_depth += 1;
                }
            },
            .EndTag => {
                if (open_stack.items.len > 0) {
                    const top = open_stack.items[open_stack.items.len - 1];
                    if (eqIgnoreCase(top, tok.name)) {
                        * = open_stack.pop();
                        if (!canCollapseWhitespace(tok.name) && preserve_ws_depth > 0) {
                            preserve_ws_depth -= 1;
                        }
                    }
                }

                let omit_end = false;
                if (options.remove_optional_tags && isOptionalEndTag(tok.name)) {
                    if (idx + 1 >= total) {
                        omit_end = true;
                    } else {
                        const next_tok = tokens.items[idx + 1];
                        if (next_tok.kind == .StartTag && canRemovePrecedingEndTag(tok.name, next_tok.name)) {
                            omit_end = true;
                        } else if (next_tok.kind == .EndTag && canRemoveClosingTagAtParentEnd(tok.name, next_tok.name)) {
                            omit_end = true;
                        }
                    }
                }

                if (!omit_end) {
                    try out.appendSlice(allocator, "</");
                    try out.appendSlice(allocator, tok.name);
                    try out.append(allocator, '>');
                }
            },
            .Text => {
                const parent_tag: ([]const u8)? = if (open_stack.items.len > 0) open_stack.items[open_stack.items.len - 1] else null;

                if (pt := parent_tag) {
                    if (eqIgnoreCase(pt, "style") && options.minify_css) {
                        const mcss = try minifyInlineCss(allocator, tok.text);
                        defer { unsafe { allocator.free(mcss); } }
                        try out.appendSlice(allocator, mcss);
                        idx += 1;
                        continue;
                    }
                    if (eqIgnoreCase(pt, "script") && options.minify_js) {
                        const mjs = try minifyInlineJs(allocator, tok.text);
                        defer { unsafe { allocator.free(mjs); } }
                        try out.appendSlice(allocator, mjs);
                        idx += 1;
                        continue;
                    }
                }

                if (options.collapse_whitespace && preserve_ws_depth == 0) {
                    let prev_tag: ([]const u8)? = null;
                    if (idx > 0 && (tokens.items[idx - 1].kind == .StartTag || tokens.items[idx - 1].kind == .EndTag)) {
                        prev_tag = tokens.items[idx - 1].name;
                    }
                    let next_tag: ([]const u8)? = null;
                    if (idx + 1 < total && (tokens.items[idx + 1].kind == .StartTag || tokens.items[idx + 1].kind == .EndTag)) {
                        next_tag = tokens.items[idx + 1].name;
                    }
                    const collapsed = try collapseWhitespaceSmart(allocator, tok.text, prev_tag, next_tag, options);
                    defer { unsafe { allocator.free(collapsed); } }
                    try out.appendSlice(allocator, collapsed);
                } else {
                    try out.appendSlice(allocator, tok.text);
                }
            },
        }
        idx += 1;
    }

    return try out.toOwnedSlice(allocator);
}

fn applyMaxLineLength(allocator: std.mem.Allocator, input: []const u8, max_len: usize): ![]u8 {
    if (max_len == 0 || input.len <= max_len) return try unsafe { allocator.dupe(u8, input) };
    let out = OwnedBytes.init(allocator);
    let line_len: usize = 0;
    for (c of input) {
        if (c == '\n') {
            line_len = 0;
            try out.appendByte(c);
            continue;
        }
        if (line_len >= max_len && c == ' ') {
            try out.appendByte('\n');
            line_len = 0;
            continue;
        }
        try out.appendByte(c);
        line_len += 1;
    }
    return try out.toOwnedSlice();
}

// Public entry point: minifies HTML string while preserving <!-- htmlmin:ignore --> blocks.
pub fn minify(allocator: std.mem.Allocator, html: []const u8, options: MinifyOptions): ![]u8 {
    if (std.mem.indexOf(u8, html, IGNORE_MARKER) == null) {
        const res = try minifySegment(allocator, html, options);
        if (options.max_line_length > 0) {
            defer { unsafe { allocator.free(res); } }
            return try applyMaxLineLength(allocator, res, options.max_line_length);
        }
        return res;
    }

    let out = OwnedBytes.init(allocator);

    let pos: usize = 0;
    let ignored = false;
    while (pos < html.len) {
        const next_marker = std.mem.indexOfPos(u8, html, pos, IGNORE_MARKER) orelse html.len;
        const seg = html[pos..next_marker];
        if (ignored) {
            try out.appendSlice(seg);
        } else if (seg.len > 0) {
            const min_seg = try minifySegment(allocator, seg, options);
            defer { unsafe { allocator.free(min_seg); } }
            try out.appendSlice(min_seg);
        }
        if (next_marker < html.len) {
            pos = next_marker + IGNORE_MARKER.len;
            ignored = !ignored;
        } else {
            pos = html.len;
        }
    }

    const joined = try out.toOwnedSlice();
    if (options.max_line_length > 0) {
        defer { unsafe { allocator.free(joined); } }
        return try applyMaxLineLength(allocator, joined, options.max_line_length);
    }
    return joined;
}
