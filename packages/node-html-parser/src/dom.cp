// Simplified DOM tree structures for node-html-parser:
// NodeType, DOMTokenList, Attribute, Node (HTMLElement / TextNode / CommentNode).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeHtmlEntities, escapeHtml } from "he";
import { VoidTag, isBlockElement, isRawTextElement } from "./void_tag.cp";

pub const DomError = error {
    InvalidToken,
    OutOfMemory,
};

pub const NodeType = enum(u8) {
    ELEMENT_NODE = 1,
    TEXT_NODE = 3,
    COMMENT_NODE = 8,
};

pub struct Range {
    pub start: usize = 0,
    pub end: usize = 0,
}

pub struct Attribute {
    pub name: []const u8,
    pub value: []const u8,
}

/// Decode HTML entities using `packages/he` into an allocated slice.
pub fn decodeEntitiesAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, input, '&') == null) {
        return try unsafe { alloc.dupe(u8, input) };
    }
    let buf = try unsafe { alloc.alloc(u8, input.len * 4 + 16) };
    defer { unsafe { alloc.free(buf); } }
    const decoded = decodeHtmlEntities(input, buf);
    return try unsafe { alloc.dupe(u8, decoded) };
}

/// Encode HTML entities (`&`, `<`, `>`, `"`, `'`) using `packages/he` into an allocated slice.
pub fn encodeEntitiesAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let buf = try unsafe { alloc.alloc(u8, input.len * 6 + 16) };
    defer { unsafe { alloc.free(buf); } }
    const encoded = escapeHtml(input, buf);
    return try unsafe { alloc.dupe(u8, encoded) };
}

/// Trim whitespace except a single leading/trailing non-newline space (mirrors `text.ts:trimText`).
pub fn trimText(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    if (text.len == 0) return try unsafe { alloc.dupe(u8, "") };
    let start_pos: usize? = null;
    let end_pos: usize = text.len;
    for (i of 0..text.len) {
        if (!std.ascii.isWhitespace(text[i])) {
            start_pos = i;
            break;
        }
    }
    const sp = start_pos orelse return try unsafe { alloc.dupe(u8, "") };
    let j: usize = text.len;
    while (j > sp) {
        j -= 1;
        if (!std.ascii.isWhitespace(text[j])) {
            end_pos = j;
            break;
        }
    }
    const has_leading = sp > 0 and std.ascii.isWhitespace(text[sp - 1]) and text[sp - 1] != '\r' and text[sp - 1] != '\n';
    const has_trailing = end_pos + 1 < text.len and std.ascii.isWhitespace(text[end_pos + 1]) and text[end_pos + 1] != '\r' and text[end_pos + 1] != '\n';
    let out = OwnedBytes.init(alloc);
    if (has_leading) try out.appendByte(' ');
    try out.appendSlice(text[sp..(end_pos + 1)]);
    if (has_trailing) try out.appendByte(' ');
    return try out.toOwnedSlice();
}

/// Check if raw text contains only whitespace or `&nbsp;` (mirrors `TextNode.isWhitespace`).
pub fn isWhitespaceText(raw: []const u8): bool {
    let i: usize = 0;
    while (i < raw.len) {
        if (std.ascii.isWhitespace(raw[i])) {
            i += 1;
            continue;
        }
        if (i + 6 <= raw.len and std.mem.eql(u8, raw[i..(i + 6)], "&nbsp;")) {
            i += 6;
            continue;
        }
        return false;
    }
    return true;
}

/// CSS class list mirroring `DOMTokenList` in `src/nodes/html.ts`.
pub struct DOMTokenList {
    items: std.ArrayListUnmanaged([]const u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items.deinit(alloc);
    }

    fn validateToken(token: []const u8): !void {
        if (token.len == 0) return DomError.InvalidToken;
        for (c of token) {
            if (std.ascii.isWhitespace(c)) return DomError.InvalidToken;
        }
    }

    pub fn resetFromString(*_, alloc: std.mem.Allocator, raw: []const u8): !void {
        _.items.clearRetainingCapacity();
        let it = std.mem.tokenizeAny(u8, raw, " \t\r\n\x0c");
        while (tok := it.next()) {
            if (!_.contains(tok)) {
                try _.items.append(alloc, try unsafe { alloc.dupe(u8, tok) });
            }
        }
    }

    pub fn contains(token: []const u8): bool {
        for (it of _.items.items) {
            if (std.mem.eql(u8, it, token)) return true;
        }
        return false;
    }

    pub fn add(*_, alloc: std.mem.Allocator, token: []const u8): !void {
        try validateToken(token);
        if (!_.contains(token)) {
            try _.items.append(alloc, try unsafe { alloc.dupe(u8, token) });
        }
    }

    pub fn remove(*_, token: []const u8): bool {
        for (i of 0.._.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i], token)) {
                * = _.items.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn replace(*_, alloc: std.mem.Allocator, old_tok: []const u8, new_tok: []const u8): !void {
        try validateToken(new_tok);
        for (i of 0.._.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i], old_tok)) {
                _.items.items[i] = try unsafe { alloc.dupe(u8, new_tok) };
                return;
            }
        }
        if (!_.contains(new_tok)) {
            try _.items.append(alloc, try unsafe { alloc.dupe(u8, new_tok) });
        }
    }

    pub fn toggle(*_, alloc: std.mem.Allocator, token: []const u8): !bool {
        try validateToken(token);
        if (_.remove(token)) return false;
        try _.items.append(alloc, try unsafe { alloc.dupe(u8, token) });
        return true;
    }

    pub fn length(): usize {
        return _.items.items.len;
    }

    pub fn values(): []const []const u8 {
        return _.items.items;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (i of 0.._.items.items.len) {
            if (i > 0) try out.appendByte(' ');
            try out.appendSlice(_.items.items[i]);
        }
        return try out.toOwnedSlice();
    }
}

/// Parse raw HTML attributes string into an array of decoded `Attribute` entries.
pub fn parseRawAttributes(alloc: std.mem.Allocator, raw: []const u8): !std.ArrayListUnmanaged(Attribute) {
    let attrs: std.ArrayListUnmanaged(Attribute) = .empty;
    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len and (std.ascii.isWhitespace(raw[i]) or raw[i] == '/')) i += 1;
        if (i >= raw.len) break;
        const name_start = i;
        while (i < raw.len and !std.ascii.isWhitespace(raw[i]) and raw[i] != '=' and raw[i] != '/' and raw[i] != '>') i += 1;
        if (i == name_start) { i += 1; continue; }
        const name = raw[name_start..i];

        while (i < raw.len and std.ascii.isWhitespace(raw[i])) i += 1;
        let val_slice: []const u8 = "";
        if (i < raw.len and raw[i] == '=') {
            i += 1;
            while (i < raw.len and std.ascii.isWhitespace(raw[i])) i += 1;
            if (i < raw.len and (raw[i] == '"' or raw[i] == '\'')) {
                const quote = raw[i];
                i += 1;
                const val_start = i;
                while (i < raw.len and raw[i] != quote) i += 1;
                val_slice = raw[val_start..i];
                if (i < raw.len and raw[i] == quote) i += 1;
            } else {
                const val_start = i;
                while (i < raw.len and !std.ascii.isWhitespace(raw[i]) and raw[i] != '>') i += 1;
                val_slice = raw[val_start..i];
            }
        }
        // Only keep first occurrence of duplicate attribute names (HTML5 spec)
        let dup = false;
        for (existing of attrs.items) {
            if (std.ascii.eqlIgnoreCase(existing.name, name)) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            const decoded = try decodeEntitiesAlloc(alloc, val_slice);
            try attrs.append(alloc, Attribute { name: try unsafe { alloc.dupe(u8, name) }, value: decoded });
        }
    }
    return attrs;
}

/// Unified DOM Node representing `HTMLElement`, `TextNode`, or `CommentNode`.
/// Allocated inside a `ParsedDocument`'s arena so parent/child pointers remain stable.
pub struct Node {
    pub node_type: NodeType,
    pub raw_tag_name: []const u8 = "",
    pub raw_attrs: []const u8 = "",
    pub raw_attrs_separator: u8 = ' ',
    pub raw_text_buf: []const u8 = "",
    pub id_val: []const u8 = "",
    pub class_list: DOMTokenList = DOMTokenList {},
    pub attrs: std.ArrayListUnmanaged(Attribute) = .empty,
    pub attrs_parsed: bool = false,
    pub child_nodes: std.ArrayListUnmanaged(*Node) = .empty,
    pub parent_node: (*Node)? = null,
    pub range: Range = Range {},
    pub void_tag: VoidTag = VoidTag {},

    pub static fn createElement(
        arena: std.mem.Allocator,
        tag_name: []const u8,
        raw_attrs: []const u8,
        range: Range,
        void_tag: VoidTag,
    ): !*Node {
        let n = try arena.create(Node);
        n.* = Node {
            node_type: .ELEMENT_NODE,
            raw_tag_name: try arena.dupe(u8, tag_name),
            raw_attrs: try arena.dupe(u8, raw_attrs),
            range: range,
            void_tag: void_tag,
        };
        if (raw_attrs.len > 0) {
            try n.ensureAttrs(arena);
        }
        return n;
    }

    pub static fn createText(arena: std.mem.Allocator, raw_text: []const u8, range: Range): !*Node {
        let n = try arena.create(Node);
        n.* = Node {
            node_type: .TEXT_NODE,
            raw_text_buf: try arena.dupe(u8, raw_text),
            range: range,
        };
        return n;
    }

    pub static fn createComment(arena: std.mem.Allocator, comment_text: []const u8, range: Range): !*Node {
        let n = try arena.create(Node);
        n.* = Node {
            node_type: .COMMENT_NODE,
            raw_text_buf: try arena.dupe(u8, comment_text),
            range: range,
        };
        return n;
    }

    pub fn ensureAttrs(*_, arena: std.mem.Allocator): !void {
        if (_.attrs_parsed) return;
        _.attrs_parsed = true;
        _.attrs = try parseRawAttributes(arena, _.raw_attrs);
        for (a of _.attrs.items) {
            if (std.ascii.eqlIgnoreCase(a.name, "id")) {
                _.id_val = a.value;
            } else if (std.ascii.eqlIgnoreCase(a.name, "class")) {
                try _.class_list.resetFromString(arena, a.value);
            }
        }
    }

    /// Uppercase tag name (mirrors `HTMLElement.tagName`).
    pub fn tagName(alloc: std.mem.Allocator): ![]u8 {
        return try std.ascii.allocUpperString(alloc, _.raw_tag_name);
    }

    /// Lowercase tag name (mirrors `HTMLElement.localName`).
    pub fn localName(alloc: std.mem.Allocator): ![]u8 {
        return try std.ascii.allocLowerString(alloc, _.raw_tag_name);
    }

    pub fn isVoidElement(): bool {
        return _.node_type == .ELEMENT_NODE and _.void_tag.isVoidElement(_.raw_tag_name);
    }

    pub fn isWhitespace(): bool {
        if (_.node_type != .TEXT_NODE) return false;
        return isWhitespaceText(_.raw_text_buf);
    }

    /// Append a child node and set its `parent_node`.
    pub fn appendChild(*_, arena: std.mem.Allocator, child: *Node): !*Node {
        child.parent_node = _;
        try _.child_nodes.append(arena, child);
        return child;
    }

    /// Remove a direct child node.
    pub fn removeChild(*_, child: *Node): *Node {
        for (i of 0.._.child_nodes.items.len) {
            if (_.child_nodes.items[i] == child) {
                * = _.child_nodes.orderedRemove(i);
                child.parent_node = null;
                break;
            }
        }
        return _;
    }

    /// Detach this node from its parent.
    pub fn remove(*_): *Node {
        if (p := _.parent_node) {
            * = p.removeChild(_);
        }
        return _;
    }

    /// Exchange `old_child` with `new_child` in `child_nodes`.
    pub fn exchangeChild(*_, old_child: *Node, new_child: *Node): *Node {
        for (i of 0.._.child_nodes.items.len) {
            if (_.child_nodes.items[i] == old_child) {
                old_child.parent_node = null;
                new_child.parent_node = _;
                _.child_nodes.items[i] = new_child;
                break;
            }
        }
        return _;
    }

    pub fn getAttribute(key: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (std.ascii.eqlIgnoreCase(a.name, key)) return a.value;
        }
        return null;
    }

    pub fn hasAttribute(key: []const u8): bool {
        return _.getAttribute(key) != null;
    }

    fn syncRawAttrs(*_, arena: std.mem.Allocator): !void {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        for (i of 0.._.attrs.items.len) {
            if (i > 0) try out.append(arena, ' ');
            const a = _.attrs.items[i];
            try out.appendSlice(arena, a.name);
            try out.appendSlice(arena, "=\"");
            for (c of a.value) {
                if (c == '"') try out.appendSlice(arena, "&quot;") else try out.append(arena, c);
            }
            try out.append(arena, '"');
        }
        _.raw_attrs = try out.toOwnedSlice(arena);
    }

    pub fn setAttribute(*_, arena: std.mem.Allocator, key: []const u8, value: []const u8): !*Node {
        const dup_val = try arena.dupe(u8, value);
        let found = false;
        for (i of 0.._.attrs.items.len) {
            if (std.ascii.eqlIgnoreCase(_.attrs.items[i].name, key)) {
                _.attrs.items[i].value = dup_val;
                found = true;
                break;
            }
        }
        if (!found) {
            try _.attrs.append(arena, Attribute { name: try arena.dupe(u8, key), value: dup_val });
        }
        if (std.ascii.eqlIgnoreCase(key, "id")) {
            _.id_val = dup_val;
        } else if (std.ascii.eqlIgnoreCase(key, "class")) {
            try _.class_list.resetFromString(arena, dup_val);
        }
        try _.syncRawAttrs(arena);
        return _;
    }

    pub fn removeAttribute(*_, arena: std.mem.Allocator, key: []const u8): !*Node {
        for (i of 0.._.attrs.items.len) {
            if (std.ascii.eqlIgnoreCase(_.attrs.items[i].name, key)) {
                * = _.attrs.orderedRemove(i);
                break;
            }
        }
        if (std.ascii.eqlIgnoreCase(key, "id")) _.id_val = "";
        if (std.ascii.eqlIgnoreCase(key, "class")) _.class_list.items.clearRetainingCapacity();
        try _.syncRawAttrs(arena);
        return _;
    }

    /// Raw text (without decoding entities).
    pub fn rawText(alloc: std.mem.Allocator): ![]u8 {
        if (_.node_type == .TEXT_NODE) return try unsafe { alloc.dupe(u8, _.raw_text_buf) };
        if (_.node_type == .COMMENT_NODE) return try unsafe { alloc.dupe(u8, "") };
        if (std.ascii.eqlIgnoreCase(_.raw_tag_name, "br")) return try unsafe { alloc.dupe(u8, "\n") };
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.collectRawText(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    fn collectRawText(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.node_type == .TEXT_NODE) {
            try out.appendSlice(alloc, _.raw_text_buf);
            return;
        }
        if (_.node_type == .COMMENT_NODE) return;
        if (std.ascii.eqlIgnoreCase(_.raw_tag_name, "br")) {
            try out.append(alloc, '\n');
            return;
        }
        for (child of _.child_nodes.items) {
            try child.collectRawText(alloc, out);
        }
    }

    /// Decoded text content (mirrors `HTMLElement.text` / `textContent`).
    pub fn text(alloc: std.mem.Allocator): ![]u8 {
        if (_.node_type == .TEXT_NODE) {
            if (p := _.parent_node) {
                if (isRawTextElement(p.raw_tag_name)) return try unsafe { alloc.dupe(u8, _.raw_text_buf) };
            }
            return try decodeEntitiesAlloc(alloc, _.raw_text_buf);
        }
        if (_.node_type == .COMMENT_NODE) return try unsafe { alloc.dupe(u8, "") };
        if (isRawTextElement(_.raw_tag_name)) return try _.rawText(alloc);
        if (std.ascii.eqlIgnoreCase(_.raw_tag_name, "br")) return try unsafe { alloc.dupe(u8, "\n") };
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.collectDecodedText(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    fn collectDecodedText(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.node_type == .TEXT_NODE) {
            const decoded = try decodeEntitiesAlloc(alloc, _.raw_text_buf);
            defer { unsafe { alloc.free(decoded); } }
            try out.appendSlice(alloc, decoded);
            return;
        }
        if (_.node_type == .COMMENT_NODE) return;
        if (isRawTextElement(_.raw_tag_name)) {
            try _.collectRawText(alloc, out);
            return;
        }
        if (std.ascii.eqlIgnoreCase(_.raw_tag_name, "br")) {
            try out.append(alloc, '\n');
            return;
        }
        for (child of _.child_nodes.items) {
            try child.collectDecodedText(alloc, out);
        }
    }

    /// Set text content, encoding HTML entities unless inside `<script>` or `<style>`.
    pub fn setTextContent(*_, arena: std.mem.Allocator, val: []const u8): !void {
        const encoded = if (isRawTextElement(_.raw_tag_name)) try arena.dupe(u8, val) else try encodeEntitiesAlloc(arena, val);
        _.child_nodes.clearRetainingCapacity();
        const tn = try Node.createText(arena, encoded, Range {});
        * = try _.appendChild(arena, tn);
    }

    /// Structured text with block-level line breaks (mirrors `HTMLElement.structuredText`).
    pub fn structuredText(alloc: std.mem.Allocator): ![]u8 {
        let blocks: std.ArrayListUnmanaged(std.ArrayListUnmanaged(u8)) = .empty;
        defer {
            for (i of 0..blocks.items.len) blocks.items[i].deinit(alloc);
            blocks.deinit(alloc);
        }
        try blocks.append(alloc, .empty);
        let pending_ws = false;
        try _.collectStructured(alloc, &blocks, &pending_ws);

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0..blocks.items.len) {
            const trimmed = std.mem.trim(u8, blocks.items[i].items, " \t\r\n");
            if (i > 0) try out.append(alloc, '\n');
            let prev_ws = false;
            for (c of trimmed) {
                if (std.ascii.isWhitespace(c)) {
                    if (!prev_ws) { try out.append(alloc, ' '); prev_ws = true; }
                } else {
                    try out.append(alloc, c);
                    prev_ws = false;
                }
            }
        }
        while (out.items.len > 0 and std.ascii.isWhitespace(out.items[out.items.len - 1])) {
            * = out.pop();
        }
        return try out.toOwnedSlice(alloc);
    }

    fn collectStructured(
        alloc: std.mem.Allocator,
        blocks: *std.ArrayListUnmanaged(std.ArrayListUnmanaged(u8)),
        pending_ws: *bool,
    ): !void {
        if (_.node_type == .ELEMENT_NODE) {
            const is_blk = isBlockElement(_.raw_tag_name);
            if (is_blk and blocks.items[blocks.items.len - 1].items.len > 0) {
                try blocks.append(alloc, .empty);
                pending_ws.* = false;
            }
            for (child of _.child_nodes.items) {
                try child.collectStructured(alloc, blocks, pending_ws);
            }
            if (is_blk and blocks.items[blocks.items.len - 1].items.len > 0) {
                try blocks.append(alloc, .empty);
                pending_ws.* = false;
            }
        } else if (_.node_type == .TEXT_NODE) {
            let cur = &blocks.items[blocks.items.len - 1];
            if (_.isWhitespace()) {
                if (cur.items.len > 0) pending_ws.* = true;
            } else {
                const decoded = try _.text(alloc);
                defer { unsafe { alloc.free(decoded); } }
                const tr = try trimText(alloc, decoded);
                defer { unsafe { alloc.free(tr); } }
                if (pending_ws.*) {
                    try cur.append(alloc, ' ');
                    pending_ws.* = false;
                }
                try cur.appendSlice(alloc, tr);
            }
        }
    }

    /// Serialize children to HTML (mirrors `HTMLElement.innerHTML`).
    pub fn innerHTML(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (child of _.child_nodes.items) {
            try child.writeHtml(alloc, &out);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Serialize this node and its subtree to HTML (mirrors `outerHTML` / `toString`).
    pub fn outerHTML(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeHtml(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try _.outerHTML(alloc);
    }

    fn writeHtml(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.node_type) {
            .TEXT_NODE => try out.appendSlice(alloc, _.raw_text_buf),
            .COMMENT_NODE => {
                try out.appendSlice(alloc, "<!--");
                try out.appendSlice(alloc, _.raw_text_buf);
                try out.appendSlice(alloc, "-->");
            },
            .ELEMENT_NODE => {
                if (_.raw_tag_name.len == 0) {
                    for (child of _.child_nodes.items) try child.writeHtml(alloc, out);
                    return;
                }
                try out.append(alloc, '<');
                try out.appendSlice(alloc, _.raw_tag_name);
                if (_.raw_attrs.len > 0) {
                    try out.append(alloc, _.raw_attrs_separator);
                    try out.appendSlice(alloc, _.raw_attrs);
                }
                if (_.void_tag.isVoidElement(_.raw_tag_name)) {
                    if (_.void_tag.add_closing_slash) {
                        if (_.raw_attrs.len > 0 and _.raw_attrs[_.raw_attrs.len - 1] != ' ') {
                            try out.append(alloc, ' ');
                        }
                        try out.append(alloc, '/');
                    }
                    try out.append(alloc, '>');
                    return;
                }
                try out.append(alloc, '>');
                for (child of _.child_nodes.items) try child.writeHtml(alloc, out);
                try out.appendSlice(alloc, "</");
                try out.appendSlice(alloc, _.raw_tag_name);
                try out.append(alloc, '>');
            },
        }
    }

    /// Traversal helpers matching DOM & `node-html-parser`.
    pub fn firstChild(): (*Node)? {
        return if (_.child_nodes.items.len > 0) _.child_nodes.items[0] else null;
    }

    pub fn lastChild(): (*Node)? {
        return if (_.child_nodes.items.len > 0) _.child_nodes.items[_.child_nodes.items.len - 1] else null;
    }

    pub fn firstElementChild(): (*Node)? {
        for (c of _.child_nodes.items) {
            if (c.node_type == .ELEMENT_NODE) return c;
        }
        return null;
    }

    pub fn lastElementChild(): (*Node)? {
        let i = _.child_nodes.items.len;
        while (i > 0) {
            i -= 1;
            if (_.child_nodes.items[i].node_type == .ELEMENT_NODE) return _.child_nodes.items[i];
        }
        return null;
    }

    pub fn childElementCount(): usize {
        let count: usize = 0;
        for (c of _.child_nodes.items) {
            if (c.node_type == .ELEMENT_NODE) count += 1;
        }
        return count;
    }

    pub fn nextSibling(): (*Node)? {
        const p = _.parent_node orelse return null;
        for (i of 0..p.child_nodes.items.len) {
            if (unsafe { @intFromPtr(p.child_nodes.items[i]) == @intFromPtr(_) }) {
                return if (i + 1 < p.child_nodes.items.len) p.child_nodes.items[i + 1] else null;
            }
        }
        return null;
    }

    pub fn previousSibling(): (*Node)? {
        const p = _.parent_node orelse return null;
        for (i of 0..p.child_nodes.items.len) {
            if (unsafe { @intFromPtr(p.child_nodes.items[i]) == @intFromPtr(_) }) {
                return if (i > 0) p.child_nodes.items[i - 1] else null;
            }
        }
        return null;
    }

    pub fn nextElementSibling(): (*Node)? {
        let cur = _.nextSibling();
        while (n := cur) {
            if (n.node_type == .ELEMENT_NODE) return n;
            cur = n.nextSibling();
        }
        return null;
    }

    pub fn previousElementSibling(): (*Node)? {
        let cur = _.previousSibling();
        while (n := cur) {
            if (n.node_type == .ELEMENT_NODE) return n;
            cur = n.previousSibling();
        }
        return null;
    }

    /// Deep-clone this node and all its descendants inside `arena`.
    pub fn clone(arena: std.mem.Allocator): !*Node {
        if (_.node_type == .TEXT_NODE) return try Node.createText(arena, _.raw_text_buf, _.range);
        if (_.node_type == .COMMENT_NODE) return try Node.createComment(arena, _.raw_text_buf, _.range);
        let copy = try Node.createElement(arena, _.raw_tag_name, _.raw_attrs, _.range, _.void_tag);
        copy.raw_attrs_separator = _.raw_attrs_separator;
        for (child of _.child_nodes.items) {
            const c = try child.clone(arena);
            * = try copy.appendChild(arena, c);
        }
        return copy;
    }

    /// Find the first descendant element with matching `id` attribute.
    pub fn getElementById(*_, id: []const u8): (*Node)? {
        if (_.node_type == .ELEMENT_NODE and _.id_val.len > 0 and std.mem.eql(u8, _.id_val, id)) {
            return _;
        }
        for (child of _.child_nodes.items) {
            if (found := child.getElementById(id)) return found;
        }
        return null;
    }

    /// Collect all descendant elements matching `tag` (case-insensitive, or `*` for all).
    pub fn getElementsByTagName(alloc: std.mem.Allocator, tag: []const u8): ![]*Node {
        let out: std.ArrayListUnmanaged(*Node) = .empty;
        errdefer out.deinit(alloc);
        try _.collectByTag(alloc, tag, &out);
        return try out.toOwnedSlice(alloc);
    }

    fn collectByTag(alloc: std.mem.Allocator, tag: []const u8, out: *std.ArrayListUnmanaged(*Node)): !void {
        const is_wild = std.mem.eql(u8, tag, "*");
        for (child of _.child_nodes.items) {
            if (child.node_type == .ELEMENT_NODE) {
                if (is_wild or std.ascii.eqlIgnoreCase(child.raw_tag_name, tag)) {
                    try out.append(alloc, child);
                }
                try child.collectByTag(alloc, tag, out);
            }
        }
    }

    /// Collect all descendant elements containing all space-separated `class_names`.
    pub fn getElementsByClassName(alloc: std.mem.Allocator, class_names: []const u8): ![]*Node {
        let out: std.ArrayListUnmanaged(*Node) = .empty;
        errdefer out.deinit(alloc);
        try _.collectByClass(alloc, class_names, &out);
        return try out.toOwnedSlice(alloc);
    }

    fn collectByClass(alloc: std.mem.Allocator, class_names: []const u8, out: *std.ArrayListUnmanaged(*Node)): !void {
        for (child of _.child_nodes.items) {
            if (child.node_type == .ELEMENT_NODE) {
                let all_match = true;
                let it = std.mem.tokenizeAny(u8, class_names, " \t\r\n");
                let had_any = false;
                while (cls := it.next()) {
                    had_any = true;
                    if (!child.class_list.contains(cls)) {
                        all_match = false;
                        break;
                    }
                }
                if (had_any and all_match) try out.append(alloc, child);
                try child.collectByClass(alloc, class_names, out);
            }
        }
    }
}
