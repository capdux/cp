// HTML attribute representation, HTML5 entity encoding/decoding, and string utilities.
// Mirrors crates.io/dom_query entities.rs and HTML5 entity helpers.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { encodeCodepoint } from "cap:utf8";

/// Owned HTML attribute `(name, value)` pair.
pub struct Attr {
    name: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8): !Attr {
        const n = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        return Attr { name: n, value: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = "";
        _.value = "";
    }

    pub fn clone(alloc: std.mem.Allocator): !Attr {
        return try Attr.init(alloc, _.name, _.value);
    }

    pub fn setValue(*_, alloc: std.mem.Allocator, new_val: []const u8): !void {
        const v = try unsafe { alloc.dupe(u8, new_val) };
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = v;
    }

    pub fn nameEquals(other_name: []const u8): bool {
        return std.ascii.eqlIgnoreCase(_.name, other_name);
    }
}

/// Returns true if byte `c` is HTML/CSS ASCII whitespace (` `, `\t`, `\n`, `\r`, `\x0c`).
pub fn isHtmlWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c;
}

/// Trim leading and trailing HTML ASCII whitespace.
pub fn trimHtmlWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHtmlWhitespace(s[start])) start += 1;
    while (end > start && isHtmlWhitespace(s[end - 1])) end -= 1;
    return s[start..end];
}

/// Allocate an ASCII-lowercased copy of `s`.
pub fn allocAsciiLower(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = std.ascii.toLower(s[i]);
        i += 1;
    }
    return out;
}

/// Check if `haystack` contains `needle` with optional ASCII case-insensitivity.
pub fn containsStr(haystack: []const u8, needle: []const u8, case_insensitive: bool): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    if (!case_insensitive) {
        return std.mem.indexOf(u8, haystack, needle) != null;
    }
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.ascii.eqlIgnoreCase(haystack[i..i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

/// Check if `haystack` starts with `prefix` with optional ASCII case-insensitivity.
pub fn startsWithStr(haystack: []const u8, prefix: []const u8, case_insensitive: bool): bool {
    if (prefix.len > haystack.len) return false;
    if (!case_insensitive) return std.mem.startsWith(u8, haystack, prefix);
    return std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

/// Check if `haystack` ends with `suffix` with optional ASCII case-insensitivity.
pub fn endsWithStr(haystack: []const u8, suffix: []const u8, case_insensitive: bool): bool {
    if (suffix.len > haystack.len) return false;
    if (!case_insensitive) return std.mem.endsWith(u8, haystack, suffix);
    return std.ascii.eqlIgnoreCase(haystack[haystack.len - suffix.len..], suffix);
}

/// Check if `haystack` equals `other` with optional ASCII case-insensitivity.
pub fn equalsStr(a: []const u8, b: []const u8, case_insensitive: bool): bool {
    if (!case_insensitive) return std.mem.eql(u8, a, b);
    return std.ascii.eqlIgnoreCase(a, b);
}

/// Check if a whitespace-separated token list (like `class="a b c"`) contains `token`.
pub fn containsWhitespaceToken(list: []const u8, token: []const u8, case_insensitive: bool): bool {
    if (token.len == 0) return false;
    let i: usize = 0;
    while (i < list.len) {
        while (i < list.len && isHtmlWhitespace(list[i])) i += 1;
        const start = i;
        while (i < list.len && !isHtmlWhitespace(list[i])) i += 1;
        if (i > start) {
            if (equalsStr(list[start..i], token, case_insensitive)) return true;
        }
    }
    return false;
}

/// Escape text node contents for HTML serialization (`&`, `<`, `>`).
pub fn escapeHtmlText(alloc: std.mem.Allocator, text: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    for (c of text) {
        switch (c) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '<' => try out.appendSlice(alloc, "&lt;"),
            '>' => try out.appendSlice(alloc, "&gt;"),
            else => try out.append(alloc, c),
        }
    }
}

/// Escape attribute value contents for double-quoted HTML serialization (`&`, `"`, `<`, `>`).
pub fn escapeHtmlAttr(alloc: std.mem.Allocator, val: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    for (c of val) {
        switch (c) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '"' => try out.appendSlice(alloc, "&quot;"),
            else => try out.append(alloc, c),
        }
    }
}

/// Lookup common named HTML5 character references (without `&` and `;`).
pub fn lookupNamedEntity(name: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, name, "amp") || std.mem.eql(u8, name, "AMP")) return "&";
    if (std.mem.eql(u8, name, "lt") || std.mem.eql(u8, name, "LT")) return "<";
    if (std.mem.eql(u8, name, "gt") || std.mem.eql(u8, name, "GT")) return ">";
    if (std.mem.eql(u8, name, "quot") || std.mem.eql(u8, name, "QUOT")) return "\"";
    if (std.mem.eql(u8, name, "apos")) return "'";
    if (std.mem.eql(u8, name, "nbsp")) return "\u{00a0}";
    if (std.mem.eql(u8, name, "copy") || std.mem.eql(u8, name, "COPY")) return "\u{00a9}";
    if (std.mem.eql(u8, name, "reg") || std.mem.eql(u8, name, "REG")) return "\u{00ae}";
    if (std.mem.eql(u8, name, "trade")) return "\u{2122}";
    if (std.mem.eql(u8, name, "mdash")) return "\u{2014}";
    if (std.mem.eql(u8, name, "ndash")) return "\u{2013}";
    if (std.mem.eql(u8, name, "hellip")) return "\u{2026}";
    if (std.mem.eql(u8, name, "lsquo")) return "\u{2018}";
    if (std.mem.eql(u8, name, "rsquo")) return "\u{2019}";
    if (std.mem.eql(u8, name, "ldquo")) return "\u{201c}";
    if (std.mem.eql(u8, name, "rdquo")) return "\u{201d}";
    if (std.mem.eql(u8, name, "laquo")) return "\u{00ab}";
    if (std.mem.eql(u8, name, "raquo")) return "\u{00bb}";
    if (std.mem.eql(u8, name, "bull")) return "\u{2022}";
    if (std.mem.eql(u8, name, "middot")) return "\u{00b7}";
    if (std.mem.eql(u8, name, "times")) return "\u{00d7}";
    if (std.mem.eql(u8, name, "divide")) return "\u{00f7}";
    if (std.mem.eql(u8, name, "plusmn")) return "\u{00b1}";
    if (std.mem.eql(u8, name, "deg")) return "\u{00b0}";
    if (std.mem.eql(u8, name, "euro")) return "\u{20ac}";
    if (std.mem.eql(u8, name, "pound")) return "\u{00a3}";
    if (std.mem.eql(u8, name, "yen")) return "\u{00a5}";
    if (std.mem.eql(u8, name, "cent")) return "\u{00a2}";
    if (std.mem.eql(u8, name, "sect")) return "\u{00a7}";
    if (std.mem.eql(u8, name, "para")) return "\u{00b6}";
    if (std.mem.eql(u8, name, "larr")) return "\u{2190}";
    if (std.mem.eql(u8, name, "uarr")) return "\u{2191}";
    if (std.mem.eql(u8, name, "rarr")) return "\u{2192}";
    if (std.mem.eql(u8, name, "darr")) return "\u{2193}";
    if (std.mem.eql(u8, name, "harr")) return "\u{2194}";
    if (std.mem.eql(u8, name, "ensp")) return "\u{2002}";
    if (std.mem.eql(u8, name, "emsp")) return "\u{2003}";
    if (std.mem.eql(u8, name, "thinsp")) return "\u{2009}";
    if (std.mem.eql(u8, name, "zwj")) return "\u{200d}";
    if (std.mem.eql(u8, name, "zwnj")) return "\u{200c}";
    if (std.mem.eql(u8, name, "shy")) return "\u{00ad}";
    if (std.mem.eql(u8, name, "Tab")) return "\t";
    if (std.mem.eql(u8, name, "NewLine")) return "\n";
    return null;
}

/// Decode HTML5 named and numeric character references (`&amp;`, `&#65;`, `&#x1F600;`).
pub fn decodeHtmlEntities(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] != '&') {
            try out.appendByte(input[i]);
            i += 1;
            continue;
        }

        // Look ahead for ';' within reasonable entity length (max 32 chars)
        let semi: usize? = null;
        let j: usize = i + 1;
        const limit = @min(input.len, i + 34);
        while (j < limit) {
            if (input[j] == ';') {
                semi = j;
                break;
            }
            if (input[j] == '&' || isHtmlWhitespace(input[j])) break;
            j += 1;
        }

        if (end_idx := semi) {
            const body = input[i + 1..end_idx];
            if (body.len > 1 && body[0] == '#') {
                let cp: u32? = null;
                if (body.len > 2 && (body[1] == 'x' || body[1] == 'X')) {
                    cp = std.fmt.parseInt(u32, body[2..], 16) catch null;
                } else {
                    cp = std.fmt.parseInt(u32, body[1..], 10) catch null;
                }
                if (code := cp) {
                    const safe_cp: u32 = if (code == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) 0xFFFD else code;
                    let ubuf: [4]u8 = undefined;
                    const n = encodeCodepoint(safe_cp, &ubuf);
                    try out.appendSlice(ubuf[0..n]);
                    i = end_idx + 1;
                    continue;
                }
            } else if (body.len > 0) {
                if (rep := lookupNamedEntity(body)) {
                    try out.appendSlice(rep);
                    i = end_idx + 1;
                    continue;
                }
            }
        }

        try out.appendByte('&');
        i += 1;
    }

    return try out.toOwnedSlice();
}

/// Returns true if the given lowercase HTML tag name is a void (self-closing) element.
pub fn isVoidTag(tag: []const u8): bool {
    if (std.mem.eql(u8, tag, "area")) return true;
    if (std.mem.eql(u8, tag, "base")) return true;
    if (std.mem.eql(u8, tag, "br")) return true;
    if (std.mem.eql(u8, tag, "col")) return true;
    if (std.mem.eql(u8, tag, "embed")) return true;
    if (std.mem.eql(u8, tag, "hr")) return true;
    if (std.mem.eql(u8, tag, "img")) return true;
    if (std.mem.eql(u8, tag, "input")) return true;
    if (std.mem.eql(u8, tag, "link")) return true;
    if (std.mem.eql(u8, tag, "meta")) return true;
    if (std.mem.eql(u8, tag, "param")) return true;
    if (std.mem.eql(u8, tag, "source")) return true;
    if (std.mem.eql(u8, tag, "track")) return true;
    if (std.mem.eql(u8, tag, "wbr")) return true;
    return false;
}

/// Returns true if tag is a raw text element whose content is not parsed for nested HTML tags.
pub fn isRawTextTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "script") ||
        std.mem.eql(u8, tag, "style") ||
        std.mem.eql(u8, tag, "textarea") ||
        std.mem.eql(u8, tag, "title") ||
        std.mem.eql(u8, tag, "xmp");
}

/// Returns true if tag is a block-level HTML element (for text formatting & Markdown serialization).
pub fn isBlockTag(tag: []const u8): bool {
    if (std.mem.eql(u8, tag, "address") || std.mem.eql(u8, tag, "article") || std.mem.eql(u8, tag, "aside")) return true;
    if (std.mem.eql(u8, tag, "blockquote") || std.mem.eql(u8, tag, "body") || std.mem.eql(u8, tag, "caption")) return true;
    if (std.mem.eql(u8, tag, "dd") || std.mem.eql(u8, tag, "details") || std.mem.eql(u8, tag, "dialog")) return true;
    if (std.mem.eql(u8, tag, "div") || std.mem.eql(u8, tag, "dl") || std.mem.eql(u8, tag, "dt")) return true;
    if (std.mem.eql(u8, tag, "fieldset") || std.mem.eql(u8, tag, "figcaption") || std.mem.eql(u8, tag, "figure")) return true;
    if (std.mem.eql(u8, tag, "footer") || std.mem.eql(u8, tag, "form") || std.mem.eql(u8, tag, "header")) return true;
    if (std.mem.eql(u8, tag, "h1") || std.mem.eql(u8, tag, "h2") || std.mem.eql(u8, tag, "h3")) return true;
    if (std.mem.eql(u8, tag, "h4") || std.mem.eql(u8, tag, "h5") || std.mem.eql(u8, tag, "h6")) return true;
    if (std.mem.eql(u8, tag, "hr") || std.mem.eql(u8, tag, "html") || std.mem.eql(u8, tag, "li")) return true;
    if (std.mem.eql(u8, tag, "main") || std.mem.eql(u8, tag, "nav") || std.mem.eql(u8, tag, "ol")) return true;
    if (std.mem.eql(u8, tag, "p") || std.mem.eql(u8, tag, "pre") || std.mem.eql(u8, tag, "section")) return true;
    if (std.mem.eql(u8, tag, "table") || std.mem.eql(u8, tag, "tbody") || std.mem.eql(u8, tag, "td")) return true;
    if (std.mem.eql(u8, tag, "tfoot") || std.mem.eql(u8, tag, "th") || std.mem.eql(u8, tag, "thead")) return true;
    if (std.mem.eql(u8, tag, "tr") || std.mem.eql(u8, tag, "ul")) return true;
    return false;
}
