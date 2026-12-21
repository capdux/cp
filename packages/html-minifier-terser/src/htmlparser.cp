// html-minifier-terser/src/htmlparser.cp — HTML5 Tokenizer & Entity Decoder
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";
import { isEmptyElement, isSpecialTag } from "./tags.cp";

pub enum HtmlTokenKind {
    Doctype,
    StartTag,
    EndTag,
    Text,
    Comment,
    CData,
}

pub struct HtmlAttr {
    pub name: []u8,
    pub value: ([]u8)? = null,
    pub quote: u8 = '"',

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (v := _.value) unsafe { allocator.free(v); }
    }
}

pub struct HtmlToken {
    pub kind: HtmlTokenKind,
    pub name: []u8,
    pub text: []u8,
    pub attrs: std.ArrayList(HtmlAttr) = .empty,
    pub unary: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.text); }
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            _.attrs.items[i].deinit(allocator);
            i += 1;
        }
        _.attrs.deinit(allocator);
    }
}

fn isTagNameChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == ':' || c == '_' || c == '.';
}

fn isAttrNameChar(c: u8): bool {
    return c > ' ' && c != '=' && c != '>' && c != '/' && c != '"' && c != '\'';
}

fn toLowerDup(allocator: std.mem.Allocator, s: []const u8, case_sensitive: bool): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        out[i] = if (!case_sensitive && c >= 'A' && c <= 'Z') (c + 32) else c;
        i += 1;
    }
    return out;
}

pub fn decodeHtmlEntities(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (semi := std.mem.indexOfScalarPos(u8, input, i + 1, ';')) {
                if (semi - i <= 12) {
                    const ent = input[i + 1 .. semi];
                    if (strEq(ent, "amp")) {
                        try out.append(allocator, '&');
                        i = semi + 1;
                        continue;
                    } else if (strEq(ent, "lt")) {
                        try out.append(allocator, '<');
                        i = semi + 1;
                        continue;
                    } else if (strEq(ent, "gt")) {
                        try out.append(allocator, '>');
                        i = semi + 1;
                        continue;
                    } else if (strEq(ent, "quot")) {
                        try out.append(allocator, '"');
                        i = semi + 1;
                        continue;
                    } else if (strEq(ent, "apos") || strEq(ent, "#39") || strEq(ent, "#x27") || strEq(ent, "#X27")) {
                        try out.append(allocator, '\'');
                        i = semi + 1;
                        continue;
                    } else if (strEq(ent, "nbsp")) {
                        try out.appendSlice(allocator, "\xc2\xa0");
                        i = semi + 1;
                        continue;
                    } else if (ent.len >= 2 && ent[0] == '#') {
                        let cp: u21 = 0;
                        let ok = false;
                        if (ent.len >= 3 && (ent[1] == 'x' || ent[1] == 'X')) {
                            if (v := std.fmt.parseInt(u21, ent[2..], 16) catch null) {
                                cp = v;
                                ok = true;
                            }
                        } else {
                            if (v := std.fmt.parseInt(u21, ent[1..], 10) catch null) {
                                cp = v;
                                ok = true;
                            }
                        }
                        if (ok && cp > 0 && cp <= 0x10FFFF) {
                            let ubuf: [4]u8 = undefined;
                            const ulen = std.unicode.utf8Encode(cp, &ubuf) catch 0;
                            if (ulen > 0) {
                                try out.appendSlice(allocator, ubuf[0..ulen]);
                                i = semi + 1;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn findClosingSpecialTag(html: []const u8, start: usize, tag_name: []const u8): usize? {
    let pos = start;
    while (pos + 2 + tag_name.len <= html.len) {
        if (html[pos] == '<' && html[pos + 1] == '/') {
            const cand = html[pos + 2 .. pos + 2 + tag_name.len];
            if (eqIgnoreCase(cand, tag_name)) {
                const after = pos + 2 + tag_name.len;
                if (after < html.len && (html[after] == '>' || std.ascii.isWhitespace(html[after]))) {
                    return pos;
                }
            }
        }
        pos += 1;
    }
    return null;
}

pub fn parseHtml(
    allocator: std.mem.Allocator,
    html: []const u8,
    case_sensitive: bool,
    decode_entities: bool,
): !std.ArrayList(HtmlToken) {
    let tokens: std.ArrayList(HtmlToken) = .empty;
    errdefer {
        let ti: usize = 0;
        while (ti < tokens.items.len) {
            tokens.items[ti].deinit(allocator);
            ti += 1;
        }
        tokens.deinit(allocator);
    }

    let pos: usize = 0;
    const n = html.len;

    while (pos < n) {
        if (html[pos] == '<') {
            // 1. Comment: <!-- ... -->
            if (pos + 4 <= n && strEq(html[pos .. pos + 4], "<!--")) {
                const body_start = pos + 4;
                const end_idx = std.mem.indexOfPos(u8, html, body_start, "-->") orelse n;
                const comment_body = html[body_start..end_idx];
                try tokens.append(allocator, HtmlToken{
                    kind: .Comment,
                    name: try unsafe { allocator.dupe(u8, "") },
                    text: try unsafe { allocator.dupe(u8, comment_body) },
                });
                pos = if (end_idx < n) (end_idx + 3) else n;
                continue;
            }

            // 2. CDATA: <![CDATA[ ... ]]>
            if (pos + 9 <= n && strEq(html[pos .. pos + 9], "<![CDATA[")) {
                const body_start = pos + 9;
                const end_idx = std.mem.indexOfPos(u8, html, body_start, "]]>") orelse n;
                try tokens.append(allocator, HtmlToken{
                    kind: .CData,
                    name: try unsafe { allocator.dupe(u8, "") },
                    text: try unsafe { allocator.dupe(u8, html[body_start..end_idx]) },
                });
                pos = if (end_idx < n) (end_idx + 3) else n;
                continue;
            }

            // 3. DOCTYPE: <!DOCTYPE ...>
            if (pos + 9 <= n && eqIgnoreCase(html[pos .. pos + 9], "<!doctype")) {
                const end_idx = std.mem.indexOfScalarPos(u8, html, pos + 9, '>') orelse n;
                const full = if (end_idx < n) html[pos .. end_idx + 1] else html[pos..n];
                try tokens.append(allocator, HtmlToken{
                    kind: .Doctype,
                    name: try unsafe { allocator.dupe(u8, "doctype") },
                    text: try unsafe { allocator.dupe(u8, full) },
                });
                pos = if (end_idx < n) (end_idx + 1) else n;
                continue;
            }

            // 4. End tag: </tag>
            if (pos + 2 < n && html[pos + 1] == '/' && isTagNameChar(html[pos + 2])) {
                const name_start = pos + 2;
                let name_end = name_start;
                while (name_end < n && isTagNameChar(html[name_end])) name_end += 1;
                const close_gt = std.mem.indexOfScalarPos(u8, html, name_end, '>') orelse n;
                const norm_name = try toLowerDup(allocator, html[name_start..name_end], case_sensitive);
                try tokens.append(allocator, HtmlToken{
                    kind: .EndTag,
                    name: norm_name,
                    text: try unsafe { allocator.dupe(u8, "") },
                });
                pos = if (close_gt < n) (close_gt + 1) else n;
                continue;
            }

            // 5. Start tag: <tag attr="val" ...>
            if (pos + 1 < n && isTagNameChar(html[pos + 1])) {
                const name_start = pos + 1;
                let name_end = name_start;
                while (name_end < n && isTagNameChar(html[name_end])) name_end += 1;
                const norm_tag = try toLowerDup(allocator, html[name_start..name_end], case_sensitive);
                errdefer { unsafe { allocator.free(norm_tag); } }

                let attrs: std.ArrayList(HtmlAttr) = .empty;
                errdefer {
                    let ai: usize = 0;
                    while (ai < attrs.items.len) {
                        attrs.items[ai].deinit(allocator);
                        ai += 1;
                    }
                    attrs.deinit(allocator);
                }

                let cursor = name_end;
                let unary = false;
                while (cursor < n) {
                    while (cursor < n && std.ascii.isWhitespace(html[cursor])) cursor += 1;
                    if (cursor >= n) break;
                    if (html[cursor] == '>') {
                        cursor += 1;
                        break;
                    }
                    if (html[cursor] == '/' && cursor + 1 < n && html[cursor + 1] == '>') {
                        unary = true;
                        cursor += 2;
                        break;
                    }
                    if (!isAttrNameChar(html[cursor])) {
                        cursor += 1;
                        continue;
                    }
                    const an_start = cursor;
                    while (cursor < n && isAttrNameChar(html[cursor])) cursor += 1;
                    const attr_name = try toLowerDup(allocator, html[an_start..cursor], case_sensitive);
                    errdefer { unsafe { allocator.free(attr_name); } }

                    while (cursor < n && std.ascii.isWhitespace(html[cursor])) cursor += 1;
                    let attr_val: ([]u8)? = null;
                    let attr_quote: u8 = '"';
                    if (cursor < n && html[cursor] == '=') {
                        cursor += 1;
                        while (cursor < n && std.ascii.isWhitespace(html[cursor])) cursor += 1;
                        if (cursor < n && (html[cursor] == '"' || html[cursor] == '\'')) {
                            attr_quote = html[cursor];
                            cursor += 1;
                            const vs = cursor;
                            while (cursor < n && html[cursor] != attr_quote) cursor += 1;
                            const raw_v = html[vs..cursor];
                            attr_val = if (decode_entities) try decodeHtmlEntities(allocator, raw_v) else try unsafe { allocator.dupe(u8, raw_v) };
                            if (cursor < n) cursor += 1;
                        } else {
                            attr_quote = 0;
                            const vs = cursor;
                            while (cursor < n && !std.ascii.isWhitespace(html[cursor]) && html[cursor] != '>') cursor += 1;
                            const raw_v = html[vs..cursor];
                            attr_val = if (decode_entities) try decodeHtmlEntities(allocator, raw_v) else try unsafe { allocator.dupe(u8, raw_v) };
                        }
                    }
                    try attrs.append(allocator, HtmlAttr{
                        name: attr_name,
                        value: attr_val,
                        quote: attr_quote,
                    });
                }

                const is_unary_tag = unary || isEmptyElement(norm_tag);
                try tokens.append(allocator, HtmlToken{
                    kind: .StartTag,
                    name: norm_tag,
                    text: try unsafe { allocator.dupe(u8, "") },
                    attrs: attrs,
                    unary: is_unary_tag,
                });
                pos = cursor;

                // Raw text content for <script> and <style>
                if (!is_unary_tag && isSpecialTag(norm_tag)) {
                    const close_pos = findClosingSpecialTag(html, pos, norm_tag) orelse n;
                    if (close_pos > pos) {
                        try tokens.append(allocator, HtmlToken{
                            kind: .Text,
                            name: try unsafe { allocator.dupe(u8, "") },
                            text: try unsafe { allocator.dupe(u8, html[pos..close_pos]) },
                        });
                    }
                    pos = close_pos;
                }
                continue;
            }
        }

        // 6. Plain text run until next '<'
        const text_start = pos;
        pos += 1;
        while (pos < n && html[pos] != '<') pos += 1;
        const raw_text = html[text_start..pos];
        const decoded = if (decode_entities) try decodeHtmlEntities(allocator, raw_text) else try unsafe { allocator.dupe(u8, raw_text) };
        try tokens.append(allocator, HtmlToken{
            kind: .Text,
            name: try unsafe { allocator.dupe(u8, "") },
            text: decoded,
        });
    }

    return tokens;
}
