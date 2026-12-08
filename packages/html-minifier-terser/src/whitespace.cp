// html-minifier-terser/src/whitespace.cp — Whitespace collapsing, inline CSS/JS minifiers & attribute serialization
const std = @import("std");
import { eqIgnoreCase, strEq, trim } from "cap:ascii";
import { MinifyOptions } from "./options.cp";
import { canRemoveAttributeQuotes, isBooleanAttribute, isInlineTag } from "./tags.cp";

pub fn isHtmlWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\x0c';
}

pub fn trimWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHtmlWhitespace(s[start])) start += 1;
    while (end > start && isHtmlWhitespace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn collapseWhitespaceAll(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let in_ws = false;
    for (c of s) {
        if (isHtmlWhitespace(c)) {
            if (!in_ws) {
                try out.append(allocator, ' ');
                in_ws = true;
            }
        } else {
            try out.append(allocator, c);
            in_ws = false;
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn collapseWhitespace(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: MinifyOptions,
    trim_left: bool,
    trim_right: bool,
): ![]u8 {
    let has_leading_ws = input.len > 0 && isHtmlWhitespace(input[0]);
    let has_trailing_ws = input.len > 0 && isHtmlWhitespace(input[input.len - 1]);
    let leading_nl = false;
    let trailing_nl = false;

    if (options.preserve_line_breaks) {
        let i: usize = 0;
        while (i < input.len && isHtmlWhitespace(input[i])) {
            if (input[i] == '\n' || input[i] == '\r') leading_nl = true;
            i += 1;
        }
        let j: usize = input.len;
        while (j > 0 && isHtmlWhitespace(input[j - 1])) {
            if (input[j - 1] == '\n' || input[j - 1] == '\r') trailing_nl = true;
            j -= 1;
        }
    }

    const core = trimWhitespace(input);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    if (core.len == 0) {
        if (options.preserve_line_breaks && (leading_nl || trailing_nl)) {
            try out.append(allocator, '\n');
        } else if (options.conservative_collapse && input.len > 0) {
            try out.append(allocator, ' ');
        } else if (!trim_left && !trim_right && input.len > 0) {
            try out.append(allocator, ' ');
        }
        return try out.toOwnedSlice(allocator);
    }

    if (has_leading_ws && (!trim_left || options.conservative_collapse)) {
        try out.append(allocator, if (options.preserve_line_breaks && leading_nl) '\n' else ' ');
    }

    let in_ws = false;
    let saw_nl = false;
    for (c of core) {
        if (isHtmlWhitespace(c)) {
            in_ws = true;
            if (c == '\n' || c == '\r') saw_nl = true;
        } else {
            if (in_ws) {
                try out.append(allocator, if (options.preserve_line_breaks && saw_nl) '\n' else ' ');
                in_ws = false;
                saw_nl = false;
            }
            try out.append(allocator, c);
        }
    }

    if (has_trailing_ws && (!trim_right || options.conservative_collapse)) {
        try out.append(allocator, if (options.preserve_line_breaks && trailing_nl) '\n' else ' ');
    }
    return try out.toOwnedSlice(allocator);
}

pub fn collapseWhitespaceSmart(
    allocator: std.mem.Allocator,
    input: []const u8,
    prev_tag: ([]const u8)?,
    next_tag: ([]const u8)?,
    options: MinifyOptions,
): ![]u8 {
    let trim_left = true;
    let trim_right = true;
    if (!options.collapse_inline_tag_whitespace) {
        if (pt := prev_tag) {
            if (isInlineTag(pt)) trim_left = false;
        }
        if (nt := next_tag) {
            if (isInlineTag(nt)) trim_right = false;
        }
    }
    return try collapseWhitespace(allocator, input, options, trim_left, trim_right);
}

pub fn isConditionalComment(text: []const u8): bool {
    const t = trimWhitespace(text);
    if (t.len == 0) return false;
    if (t[0] == '[') return true;
    if (t.len >= 7 && eqIgnoreCase(t[t.len - 7 ..], "[endif]")) return true;
    return false;
}

pub fn isIgnoredComment(text: []const u8, options: MinifyOptions): bool {
    const t = trimWhitespace(text);
    if (t.len > 0 && t[0] == '!') return true;
    for (prefix of options.ignore_comment_prefixes) {
        if (t.len >= prefix.len && strEq(t[0..prefix.len], prefix)) return true;
    }
    return false;
}

// Lightweight zero-dependency inline CSS minifier (strips /*...*/ comments, collapses spaces around : ; { } , and removes trailing ; before })
pub fn minifyInlineCss(allocator: std.mem.Allocator, css: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    const n = css.len;
    let in_str: u8 = 0;
    let pending_space = false;

    while (i < n) {
        const c = css[i];
        if (in_str != 0) {
            try out.append(allocator, c);
            if (c == '\\' && i + 1 < n) {
                i += 1;
                try out.append(allocator, css[i]);
            } else if (c == in_str) {
                in_str = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'') {
            if (pending_space && out.items.len > 0) try out.append(allocator, ' ');
            pending_space = false;
            in_str = c;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < n && css[i + 1] == '*') {
            const end_c = std.mem.indexOfPos(u8, css, i + 2, "*/") orelse n;
            i = if (end_c < n) (end_c + 2) else n;
            continue;
        }
        if (isHtmlWhitespace(c)) {
            pending_space = true;
            i += 1;
            continue;
        }
        const is_punct = (c == '{' || c == '}' || c == ':' || c == ';' || c == ',' || c == '>');
        if (is_punct) {
            if (c == '}' && out.items.len > 0 && out.items[out.items.len - 1] == ';') {
                * = out.pop();
            }
            pending_space = false;
            try out.append(allocator, c);
        } else {
            if (pending_space && out.items.len > 0) {
                const prev = out.items[out.items.len - 1];
                if (prev != '{' && prev != '}' && prev != ':' && prev != ';' && prev != ',' && prev != '>') {
                    try out.append(allocator, ' ');
                }
            }
            pending_space = false;
            try out.append(allocator, c);
        }
        i += 1;
    }

    // Trim trailing semicolon for inline style="" attributes
    if (out.items.len > 0 && out.items[out.items.len - 1] == ';') {
        * = out.pop();
    }
    return try out.toOwnedSlice(allocator);
}

// Lightweight inline JS minifier (strips // and /* */ comments, collapses redundant whitespace while preserving strings & identifiers)
pub fn minifyInlineJs(allocator: std.mem.Allocator, js: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    const n = js.len;
    let in_str: u8 = 0;
    let pending_ws = false;
    let pending_nl = false;

    while (i < n) {
        const c = js[i];
        if (in_str != 0) {
            try out.append(allocator, c);
            if (c == '\\' && i + 1 < n) {
                i += 1;
                try out.append(allocator, js[i]);
            } else if (c == in_str) {
                in_str = 0;
            }
            i += 1;
            continue;
        }
        if (c == '"' || c == '\'' || c == '`') {
            if (pending_ws && out.items.len > 0) {
                const prev = out.items[out.items.len - 1];
                if (std.ascii.isAlphanumeric(prev) || prev == '_' || prev == '$') {
                    try out.append(allocator, ' ');
                }
            }
            pending_ws = false;
            pending_nl = false;
            in_str = c;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < n && js[i + 1] == '/') {
            const nl = std.mem.indexOfScalarPos(u8, js, i + 2, '\n') orelse n;
            i = nl;
            continue;
        }
        if (c == '/' && i + 1 < n && js[i + 1] == '*') {
            const end_c = std.mem.indexOfPos(u8, js, i + 2, "*/") orelse n;
            i = if (end_c < n) (end_c + 2) else n;
            continue;
        }
        if (isHtmlWhitespace(c)) {
            pending_ws = true;
            if (c == '\n' || c == '\r') pending_nl = true;
            i += 1;
            continue;
        }
        if (pending_ws && out.items.len > 0) {
            const prev = out.items[out.items.len - 1];
            const prev_id = std.ascii.isAlphanumeric(prev) || prev == '_' || prev == '$';
            const cur_id = std.ascii.isAlphanumeric(c) || c == '_' || c == '$';
            if (prev_id && cur_id) {
                try out.append(allocator, if (pending_nl) '\n' else ' ');
            }
        }
        pending_ws = false;
        pending_nl = false;
        try out.append(allocator, c);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn buildAttr(
    allocator: std.mem.Allocator,
    attr_name: []const u8,
    attr_value: ([]const u8)?,
    has_unary_slash: bool,
    is_last: bool,
    options: MinifyOptions,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, attr_name);
    if (attr_value == null) return try out.toOwnedSlice(allocator);

    const val = attr_value.?;
    if (options.collapse_boolean_attributes && isBooleanAttribute(attr_name)) {
        return try out.toOwnedSlice(allocator);
    }

    try out.append(allocator, '=');

    let unquoted = options.remove_attribute_quotes && canRemoveAttributeQuotes(val);
    if (unquoted && is_last && has_unary_slash && val.len > 0 && val[val.len - 1] == '/') {
        unquoted = false;
    }

    if (unquoted) {
        try out.appendSlice(allocator, val);
        return try out.toOwnedSlice(allocator);
    }

    let quote: u8 = '"';
    if (options.preferSingleQuote()) {
        quote = '\'';
    } else if (!options.preferDoubleQuote()) {
        if (std.mem.indexOfScalar(u8, val, '"') != null && std.mem.indexOfScalar(u8, val, '\'') == null) {
            quote = '\'';
        }
    }

    try out.append(allocator, quote);
    for (c of val) {
        if (!options.prevent_attributes_escaping) {
            if (quote == '"' && c == '"') {
                try out.appendSlice(allocator, "&quot;");
                continue;
            }
            if (quote == '\'' && c == '\'') {
                try out.appendSlice(allocator, "&#39;");
                continue;
            }
        }
        try out.append(allocator, c);
    }
    try out.append(allocator, quote);
    return try out.toOwnedSlice(allocator);
}
