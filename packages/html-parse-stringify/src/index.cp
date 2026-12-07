// Source: npm/html-parse-stringify@4.0.1 (https://github.com/i18next/html-parse-stringify, MIT) | Upstream LOC: 480 -> CP LOC: 871 (181.5%)

const std = @import("std");

/// Void HTML elements (inlined from `void-elements` so the package has zero
/// runtime dependencies). `!doctype`/`!DOCTYPE` are treated as void so a
/// doctype parses as a childless node instead of swallowing the document.
pub const VOID_ELEMENTS: [16][]const u8 = [
    "area",
    "base",
    "br",
    "col",
    "embed",
    "hr",
    "img",
    "input",
    "link",
    "meta",
    "param",
    "source",
    "track",
    "wbr",
    "!doctype",
    "!DOCTYPE",
];

/// Case-sensitive void-element lookup.
/// Stays case-sensitive on purpose: react-i18next relies on `<Br>` NOT being
/// treated as a void `<br>`.
pub fn isVoidElement(name: []const u8): bool {
    let i: usize = 0;
    while (i < VOID_ELEMENTS.len) {
        if (std.mem.eql(u8, VOID_ELEMENTS[i], name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Discriminator for HTML AST nodes.
pub enum NodeType {
    tag,
    text,
    comment,
    component,
}

/// A single HTML attribute entry.
/// Boolean attributes (e.g. `disabled`) carry `value = null` so `stringify`
/// renders them bare (`<input disabled/>` instead of `<input disabled=""/>`).
pub struct Attr {
    pub key: []const u8,
    pub value: ([]const u8)?,
}

/// Unified HTML AST node (TagNode | TextNode | CommentNode | ComponentNode).
pub struct ASTNode {
    pub node_type: NodeType,
    pub name: []const u8,
    pub void_element: bool,
    pub attrs: std.ArrayListUnmanaged(Attr),
    pub children: std.ArrayListUnmanaged(*ASTNode),
    pub content: []const u8,
    pub comment: []const u8,

    /// Allocate a new tag node on the heap.
    pub static fn createTag(allocator: std.mem.Allocator, name: []const u8, void_el: bool): !*ASTNode {
        let node = try allocator.create(ASTNode);
        errdefer allocator.destroy(node);
        const name_copy = try allocator.dupe(u8, name);
        node.* = ASTNode {
            .node_type = .tag,
            .name = name_copy,
            .void_element = void_el,
            .attrs = std.ArrayListUnmanaged(Attr).empty,
            .children = std.ArrayListUnmanaged(*ASTNode).empty,
            .content = "",
            .comment = "",
        };
        return node;
    }

    /// Allocate a new text node on the heap.
    pub static fn createText(allocator: std.mem.Allocator, text_content: []const u8): !*ASTNode {
        let node = try allocator.create(ASTNode);
        errdefer allocator.destroy(node);
        const content_copy = try allocator.dupe(u8, text_content);
        node.* = ASTNode {
            .node_type = .text,
            .name = "",
            .void_element = false,
            .attrs = std.ArrayListUnmanaged(Attr).empty,
            .children = std.ArrayListUnmanaged(*ASTNode).empty,
            .content = content_copy,
            .comment = "",
        };
        return node;
    }

    /// Allocate a new comment node on the heap.
    pub static fn createComment(allocator: std.mem.Allocator, comment_text: []const u8): !*ASTNode {
        let node = try allocator.create(ASTNode);
        errdefer allocator.destroy(node);
        const comment_copy = try allocator.dupe(u8, comment_text);
        node.* = ASTNode {
            .node_type = .comment,
            .name = "",
            .void_element = false,
            .attrs = std.ArrayListUnmanaged(Attr).empty,
            .children = std.ArrayListUnmanaged(*ASTNode).empty,
            .content = "",
            .comment = comment_copy,
        };
        return node;
    }

    /// Recursively free all owned memory in this node and its descendants.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        if (_.content.len > 0) allocator.free(_.content);
        if (_.comment.len > 0) allocator.free(_.comment);

        let a: usize = 0;
        while (a < _.attrs.items.len) {
            allocator.free(_.attrs.items[a].key);
            if (val := _.attrs.items[a].value) {
                allocator.free(val);
            }
            a += 1;
        }
        _.attrs.deinit(allocator);

        let c: usize = 0;
        while (c < _.children.items.len) {
            _.children.items[c].deinit(allocator);
            allocator.destroy(_.children.items[c]);
            c += 1;
        }
        _.children.deinit(allocator);
    }

    /// Set or update an attribute on this node (duping key and optional value).
    pub fn setAttr(*_, allocator: std.mem.Allocator, key: []const u8, value: ([]const u8)?): !bool {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].key, key)) {
                if (old_val := _.attrs.items[i].value) {
                    allocator.free(old_val);
                }
                if (new_val := value) {
                    _.attrs.items[i].value = try allocator.dupe(u8, new_val);
                } else {
                    _.attrs.items[i].value = null;
                }
                return true;
            }
            i += 1;
        }
        const key_copy = try allocator.dupe(u8, key);
        errdefer allocator.free(key_copy);
        let val_copy: ([]const u8)? = null;
        if (v := value) {
            val_copy = try allocator.dupe(u8, v);
        }
        try _.attrs.append(allocator, Attr {
            .key = key_copy,
            .value = val_copy,
        });
        return false;
    }

    /// Check whether an attribute `key` is present on this node.
    pub fn hasAttr(key: []const u8): bool {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].key, key)) return true;
            i += 1;
        }
        return false;
    }

    /// Get the string value of attribute `key`, or `null` if absent or boolean.
    pub fn getAttr(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].key, key)) {
                return _.attrs.items[i].value;
            }
            i += 1;
        }
        return null;
    }
}

/// Deprecated alias matching upstream `export type Node = ASTNode`.
pub const Node = ASTNode;

/// Owned list of root AST nodes returned by `parse()`.
pub struct Document {
    allocator: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(*ASTNode),

    pub static fn init(allocator: std.mem.Allocator): Document {
        return Document {
            .allocator = allocator,
            .nodes = std.ArrayListUnmanaged(*ASTNode).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(_.allocator);
            _.allocator.destroy(_.nodes.items[i]);
            i += 1;
        }
        _.nodes.deinit(_.allocator);
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }

    pub fn slice(): []const *ASTNode {
        return _.nodes.items;
    }
}

/// Options accepted by `parse()`.
pub struct ParseOptions {
    /// Tag names that should be treated as components (children are not parsed).
    pub components: ([]const []const u8)? = null,
    /// When set, only tags with these names are parsed as markup; any other
    /// tag-shaped input is kept as literal text. Comments are always parsed.
    pub allowed_tags: ([]const []const u8)? = null,
    /// Predicate form of `allowedTags`: returns `true` for allowed tag names.
    pub allowed_tags_fn: (*const fn ([]const u8) bool)? = null,
}

/// Placeholder for `<` of tags rejected by `options.allowed_tags`.
/// Restored to a literal `<` in text/attr/comment content after parsing.
const SENTINEL: u8 = 0x00;

fn isWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C || c == 0x0B;
}

fn isWhitespaceOnly(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (!isWhitespace(s[i])) return false;
        i += 1;
    }
    return true;
}

fn isTagStartChar(c: u8): bool {
    if (c >= 'a' && c <= 'z') return true;
    if (c >= 'A' && c <= 'Z') return true;
    if (c >= '0' && c <= '9') return true;
    return c == '-' || c == '!' || c == '/';
}

fn isRawTextTag(name: []const u8): bool {
    return std.ascii.eqlIgnoreCase(name, "script") || std.ascii.eqlIgnoreCase(name, "style");
}

fn sliceContainsName(list: []const []const u8, name: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], name)) return true;
        i += 1;
    }
    return false;
}

/// Extract tag name matching `/<\/?([^\s]+?)[/\s>]/`.
fn extractTagName(tag: []const u8): ([]const u8)? {
    if (tag.len < 2 || tag[0] != '<') return null;
    let start: usize = 1;
    if (tag[start] == '/') start += 1;
    if (start >= tag.len) return null;

    let i: usize = start;
    while (i < tag.len) {
        const c = tag[i];
        if (c == '/' || c == '>' || isWhitespace(c)) {
            if (i == start) return null;
            return tag[start..i];
        }
        i += 1;
    }
    return null;
}

fn isUnquotedAttrChar(c: u8): bool {
    return c != '\'' && c != '"' && c != '/' && c != '>' && c != '<' && !isWhitespace(c);
}

/// Parse a single HTML tag string (e.g. `<div class="a" disabled>`) into an `ASTNode`.
pub fn parseTag(allocator: std.mem.Allocator, tag: []const u8): !*ASTNode {
    let tag_name: []const u8 = "";
    let is_void = false;

    if (matched_name := extractTagName(tag)) {
        tag_name = matched_name;
        if (isVoidElement(tag_name) || (tag.len >= 2 && tag[tag.len - 2] == '/')) {
            is_void = true;
        }
        // Handle comment tag
        if (std.mem.startsWith(u8, tag_name, "!--")) {
            if (end_idx := std.mem.indexOf(u8, tag, "-->")) {
                const start_idx: usize = if (tag.len >= 4) 4 else tag.len;
                const slice = if (end_idx >= start_idx) tag[start_idx..end_idx] else "";
                return try ASTNode.createComment(allocator, slice);
            }
            return try ASTNode.createComment(allocator, "");
        }
    }

    const res = try ASTNode.createTag(allocator, tag_name, is_void);
    errdefer {
        res.deinit(allocator);
        allocator.destroy(res);
    }

    // Parse attributes starting after the tag name.
    let pos: usize = 1;
    if (pos < tag.len && tag[pos] == '/') pos += 1;
    pos += tag_name.len;

    while (pos < tag.len) {
        // Skip leading whitespace
        while (pos < tag.len && isWhitespace(tag[pos])) {
            pos += 1;
        }
        if (pos >= tag.len || tag[pos] == '>' || tag[pos] == '/') {
            break;
        }

        // Read attribute key up to '=', whitespace, '/', or '>'
        const key_start = pos;
        while (pos < tag.len && !isWhitespace(tag[pos]) && tag[pos] != '=' && tag[pos] != '>' && tag[pos] != '/') {
            pos += 1;
        }
        if (pos == key_start) {
            pos += 1;
            continue;
        }
        const key = tag[key_start..pos];

        if (pos < tag.len && tag[pos] == '=') {
            pos += 1;
            // Optional single space after '=' (matches `=\s?("..."|'...')`)
            if (pos < tag.len && isWhitespace(tag[pos])) {
                pos += 1;
            }
            if (pos < tag.len && (tag[pos] == '"' || tag[pos] == '\'')) {
                const quote = tag[pos];
                pos += 1;
                const val_start = pos;
                while (pos < tag.len && tag[pos] != quote) {
                    pos += 1;
                }
                const val = tag[val_start..pos];
                if (pos < tag.len && tag[pos] == quote) pos += 1;
                * = try res.setAttr(allocator, key, val);
            } else {
                // Unquoted value (e.g. `data-x=a=b` keeps full value after first `=`)
                const val_start = pos;
                while (pos < tag.len && isUnquotedAttrChar(tag[pos])) {
                    pos += 1;
                }
                const val = tag[val_start..pos];
                * = try res.setAttr(allocator, key, val);
            }
        } else {
            // Boolean attribute carries `null`
            * = try res.setAttr(allocator, key, null);
        }
    }

    return res;
}

/// A single tag match within the HTML source string.
struct TagMatch {
    index: usize,
    len: usize,
}

/// Find the next tag or comment match starting at or after `from`, mirroring
/// `/<!--[\s\S]*?-->|<[a-zA-Z0-9\-!/](?:"[^"]*"|'[^']*'|[^'">])*>/g`.
fn findNextTagMatch(html: []const u8, start_pos: usize): TagMatch? {
    let i: usize = start_pos;
    while (i < html.len) {
        if (html[i] != '<') {
            i += 1;
            continue;
        }
        // Alternative 1: HTML comment `<!--[\s\S]*?-->`
        if (i + 4 <= html.len && std.mem.eql(u8, html[i .. i + 4], "<!--")) {
            if (rel_end := std.mem.indexOf(u8, html[i + 4 ..], "-->")) {
                const match_len = 4 + rel_end + 3;
                return TagMatch { .index = i, .len = match_len };
            }
        }
        // Alternative 2: `<[a-zA-Z0-9\-!/](?:"[^"]*"|'[^']*'|[^'">])*>`
        if (i + 1 < html.len && isTagStartChar(html[i + 1])) {
            let j: usize = i + 2;
            let valid = false;
            while (j < html.len) {
                const c = html[j];
                if (c == '>') {
                    valid = true;
                    break;
                } else if (c == '"' || c == '\'') {
                    const q = c;
                    j += 1;
                    while (j < html.len && html[j] != q) {
                        j += 1;
                    }
                    if (j >= html.len) {
                        valid = false;
                        break;
                    }
                    j += 1;
                } else {
                    j += 1;
                }
            }
            if (valid) {
                return TagMatch { .index = i, .len = (j - i) + 1 };
            }
        }
        i += 1;
    }
    return null;
}

/// Replace all `SENTINEL` bytes in `s` with `'<'`.
fn replaceSentinelInPlace(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try allocator.dupe(u8, s);
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] == SENTINEL) out[i] = '<';
        i += 1;
    }
    return out;
}

/// Restore neutralized `<` sentinels in text, comment, and attribute values.
fn restoreSentinels(allocator: std.mem.Allocator, nodes: []const *ASTNode): !bool {
    let i: usize = 0;
    while (i < nodes.len) {
        const node = nodes[i];
        if (node.node_type == .text) {
            if (std.mem.indexOfScalar(u8, node.content, SENTINEL) != null) {
                const fixed = try replaceSentinelInPlace(allocator, node.content);
                allocator.free(node.content);
                node.content = fixed;
            }
            i += 1;
            continue;
        }
        if (node.node_type == .comment) {
            if (std.mem.indexOfScalar(u8, node.comment, SENTINEL) != null) {
                const fixed = try replaceSentinelInPlace(allocator, node.comment);
                allocator.free(node.comment);
                node.comment = fixed;
            }
            i += 1;
            continue;
        }
        let a: usize = 0;
        while (a < node.attrs.items.len) {
            if (val := node.attrs.items[a].value) {
                if (std.mem.indexOfScalar(u8, val, SENTINEL) != null) {
                    const fixed = try replaceSentinelInPlace(allocator, val);
                    allocator.free(val);
                    node.attrs.items[a].value = fixed;
                }
            }
            a += 1;
        }
        if (node.children.items.len > 0) {
            * = try restoreSentinels(allocator, node.children.items);
        }
        i += 1;
    }
    return true;
}

fn countChar(s: []const u8, ch: u8): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ch) n += 1;
        i += 1;
    }
    return n;
}

fn isTagAllowed(name: []const u8, options: ParseOptions): bool {
    if (pred := options.allowed_tags_fn) {
        return pred(name);
    }
    if (list := options.allowed_tags) {
        return sliceContainsName(list, name);
    }
    return true;
}

/// Parse an HTML string into a `Document` (list of root `ASTNode`s).
pub fn parse(allocator: std.mem.Allocator, html_input: []const u8, options: ParseOptions): !Document {
    let owned_filtered: ([]u8)? = null;
    defer {
        if (buf := owned_filtered) allocator.free(buf);
    }

    let html: []const u8 = html_input;
    let restore_needed = false;

    if (options.allowed_tags != null || options.allowed_tags_fn != null) {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let pos: usize = 0;
        let scan_pos: usize = 0;

        while (am := findNextTagMatch(html, scan_pos)) {
            const tag = html[am.index .. am.index + am.len];
            try out.appendSlice(allocator, html[pos..am.index]);

            const is_comment = std.mem.startsWith(u8, tag, "<!--");
            let allowed = is_comment;
            if (!allowed) {
                if (name := extractTagName(tag)) {
                    allowed = isTagAllowed(name, options);
                }
            }

            if (allowed) {
                try out.appendSlice(allocator, tag);
                pos = am.index + tag.len;
                scan_pos = pos;
            } else {
                restore_needed = true;
                try out.append(allocator, SENTINEL);
                pos = am.index + 1;
                scan_pos = pos;
            }
        }
        try out.appendSlice(allocator, html[pos..]);
        owned_filtered = try out.toOwnedSlice(allocator);
        html = owned_filtered.?;
    }

    let doc = Document.init(allocator);
    errdefer doc.deinit();

    // Handle leading text at top level
    const first_lt = std.mem.indexOfScalar(u8, html, '<');
    if (first_lt == null || first_lt.? != 0) {
        const leading = if (first_lt != null) html[0..first_lt.?] else html;
        const text_node = try ASTNode.createText(allocator, leading);
        try doc.nodes.append(allocator, text_node);
    }

    // Collect all tag matches
    let matches = std.ArrayListUnmanaged(TagMatch).empty;
    defer matches.deinit(allocator);
    let m_pos: usize = 0;
    while (m := findNextTagMatch(html, m_pos)) {
        try matches.append(allocator, m);
        m_pos = m.index + m.len;
    }

    // Split mismatched `<` brackets outside quoted attribute values
    let mi: usize = 0;
    while (mi < matches.items.len) {
        const m = matches.items[mi];
        if (m.len > 0) {
            const tag = html[m.index .. m.index + m.len];
            if (!std.mem.startsWith(u8, tag, "<!--")) {
                let lts: usize = 0;
                let gts: usize = 0;
                let second_lt: usize? = null;
                let quote: u8 = 0;
                let j: usize = 0;
                while (j < tag.len) {
                    const c = tag[j];
                    if (quote != 0) {
                        if (c == quote) quote = 0;
                    } else if (c == '"' || c == '\'') {
                        quote = c;
                    } else if (c == '<') {
                        lts += 1;
                        if (lts == 2) second_lt = j;
                    } else if (c == '>') {
                        gts += 1;
                    }
                    j += 1;
                }
                if (slt := second_lt) {
                    const valid_split = (slt + 1 < tag.len) && isTagStartChar(tag[slt + 1]);
                    if (lts > gts && valid_split) {
                        matches.items[mi].index += slt;
                        matches.items[mi].len -= slt;
                    }
                }
            }
        }
        mi += 1;
    }

    // Stack of open ancestor elements
    let stack = std.ArrayListUnmanaged(*ASTNode).empty;
    defer stack.deinit(allocator);

    let level: i64 = -1;
    let in_component = false;
    let raw_until: usize = 0;
    let html_lower: ([]u8)? = null;
    defer {
        if (hl := html_lower) allocator.free(hl);
    }

    let idx: usize = 0;
    while (idx < matches.items.len) {
        const m = matches.items[idx];
        idx += 1;
        if (m.len == 0) continue;
        if (m.index < raw_until) continue;

        const tag = html[m.index .. m.index + m.len];

        if (in_component) {
            if (level >= 0) {
                const cur_node = stack.items[@as(usize, @intCast(level))];
                const expected_close = try std.fmt.allocPrint(allocator, "</{s}>", .{cur_node.name});
                defer allocator.free(expected_close);
                if (!std.mem.eql(u8, tag, expected_close)) {
                    continue;
                }
                in_component = false;
            }
        }

        const is_open = tag.len < 2 || tag[1] != '/';
        const is_comment = std.mem.startsWith(u8, tag, "<!--");
        const start = m.index + tag.len;
        const has_next_char = start < html.len;
        const next_char: u8 = if (has_next_char) html[start] else 0;
        const has_next_match = idx < matches.items.len;
        const next_match_index: usize = if (has_next_match) matches.items[idx].index else html.len;

        let is_text = false;
        if (has_next_char && next_char == '<' && has_next_match) {
            const next_tag = html[start..next_match_index];
            is_text = countChar(next_tag, '<') > countChar(next_tag, '>');
        }

        if (is_comment) {
            const comment_node = try parseTag(allocator, tag);
            if (level < 0) {
                try doc.nodes.append(allocator, comment_node);
                continue;
            }
            const parent_node = stack.items[@as(usize, @intCast(level))];
            try parent_node.children.append(allocator, comment_node);

            if (next_match_index > start) {
                const txt = html[start..next_match_index];
                if (txt.len > 0) {
                    const tn = try ASTNode.createText(allocator, txt);
                    try parent_node.children.append(allocator, tn);
                }
            }
            continue;
        }

        if (is_open) {
            level += 1;
            const current = try parseTag(allocator, tag);

            if (current.node_type == .tag) {
                if (comps := options.components) {
                    if (sliceContainsName(comps, current.name)) {
                        current.node_type = .component;
                        in_component = true;
                    }
                }
            }

            let is_raw_text = false;
            if (!in_component && !current.void_element && isRawTextTag(current.name)) {
                is_raw_text = true;
                if (html_lower == null) {
                    let lower_buf = try allocator.dupe(u8, html);
                    let li: usize = 0;
                    while (li < lower_buf.len) {
                        lower_buf[li] = std.ascii.toLower(lower_buf[li]);
                        li += 1;
                    }
                    html_lower = lower_buf;
                }
                let lower_name = try allocator.dupe(u8, current.name);
                defer allocator.free(lower_name);
                let ni: usize = 0;
                while (ni < lower_name.len) {
                    lower_name[ni] = std.ascii.toLower(lower_name[ni]);
                    ni += 1;
                }
                const close_needle = try std.fmt.allocPrint(allocator, "</{s}>", .{lower_name});
                defer allocator.free(close_needle);

                const close_rel = std.mem.indexOf(u8, html_lower.?[start..], close_needle);
                const content_end = if (close_rel != null) start + close_rel.? else html.len;
                const raw_content = html[start..content_end];
                if (raw_content.len > 0) {
                    const tn = try ASTNode.createText(allocator, raw_content);
                    try current.children.append(allocator, tn);
                }
                raw_until = content_end;
            }

            if (!current.void_element && !in_component && !is_raw_text && has_next_char && next_char != '<') {
                if (next_match_index > start) {
                    const tn = try ASTNode.createText(allocator, html[start..next_match_index]);
                    try current.children.append(allocator, tn);
                }
            }

            if (level == 0) {
                try doc.nodes.append(allocator, current);
            } else {
                const parent_node = stack.items[@as(usize, @intCast(level - 1))];
                try parent_node.children.append(allocator, current);
            }

            const ulevel = @as(usize, @intCast(level));
            if (ulevel < stack.items.len) {
                stack.items[ulevel] = current;
            } else {
                try stack.append(allocator, current);
            }
        }

        const current_is_void = level >= 0 && stack.items[@as(usize, @intCast(level))].void_element;
        if (!is_open || current_is_void) {
            if (level > -1) {
                const top_node = stack.items[@as(usize, @intCast(level))];
                const close_tag_name = if (tag.len >= 3) tag[2 .. tag.len - 1] else "";
                if (top_node.void_element || std.mem.eql(u8, top_node.name, close_tag_name)) {
                    level -= 1;
                }
            }
            if (!in_component && (next_char != '<' || is_text) && has_next_char) {
                const has_end = has_next_match;
                const slice_end = if (has_end) next_match_index else html.len;
                let content = if (slice_end >= start) html[start..slice_end] else "";
                if (isWhitespaceOnly(content)) {
                    content = " ";
                }
                const parent_len: i64 = if (level == -1)
                    @as(i64, @intCast(doc.nodes.items.len))
                else
                    @as(i64, @intCast(stack.items[@as(usize, @intCast(level))].children.items.len));

                if ((has_end && (level + parent_len) >= 0) || !std.mem.eql(u8, content, " ")) {
                    const tn = try ASTNode.createText(allocator, content);
                    if (level == -1) {
                        try doc.nodes.append(allocator, tn);
                    } else {
                        try stack.items[@as(usize, @intCast(level))].children.append(allocator, tn);
                    }
                }
            }
        }
    }

    if (restore_needed) {
        * = try restoreSentinels(allocator, doc.nodes.items);
    }

    return doc;
}

/// Render attributes into `" key=\"val\" boolAttr"` format.
fn appendAttrString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), attrs: []const Attr): !bool {
    if (attrs.len == 0) return true;
    let i: usize = 0;
    while (i < attrs.len) {
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, attrs[i].key);
        if (val := attrs[i].value) {
            try out.appendSlice(allocator, "=\"");
            let j: usize = 0;
            while (j < val.len) {
                if (val[j] == '"') {
                    try out.appendSlice(allocator, "&quot;");
                } else {
                    try out.append(allocator, val[j]);
                }
                j += 1;
            }
            try out.append(allocator, '"');
        }
        i += 1;
    }
    return true;
}

/// Recursively stringify a single `ASTNode` into `out`.
fn appendStringifyNode(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), node: *const ASTNode): !bool {
    switch (node.node_type) {
        .text => {
            try out.appendSlice(allocator, node.content);
        },
        .tag, .component => {
            const is_doctype = std.ascii.eqlIgnoreCase(node.name, "!doctype");
            const tag_end: []const u8 = if (node.void_element && !is_doctype) "/>" else ">";
            try out.append(allocator, '<');
            try out.appendSlice(allocator, node.name);
            * = try appendAttrString(allocator, out, node.attrs.items);
            try out.appendSlice(allocator, tag_end);
            if (!node.void_element) {
                let c: usize = 0;
                while (c < node.children.items.len) {
                    * = try appendStringifyNode(allocator, out, node.children.items[c]);
                    c += 1;
                }
                try out.appendSlice(allocator, "</");
                try out.appendSlice(allocator, node.name);
                try out.append(allocator, '>');
            }
        },
        .comment => {
            try out.appendSlice(allocator, "<!--");
            try out.appendSlice(allocator, node.comment);
            try out.appendSlice(allocator, "-->");
        },
    }
    return true;
}

/// Stringify an array of `ASTNode` pointers back into HTML markup.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn stringify(allocator: std.mem.Allocator, nodes: []const *ASTNode): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < nodes.len) {
        * = try appendStringifyNode(allocator, &out, nodes[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Namespace mirroring the default export `HTML = { parse, stringify }`.
pub struct HTML {
    pub static fn parseHtml(allocator: std.mem.Allocator, html: []const u8, options: ParseOptions): !Document {
        return try parse(allocator, html, options);
    }

    pub static fn stringifyHtml(allocator: std.mem.Allocator, nodes: []const *ASTNode): ![]u8 {
        return try stringify(allocator, nodes);
    }
}
