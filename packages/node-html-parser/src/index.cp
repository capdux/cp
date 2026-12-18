// Source: npm/node-html-parser@9.0.15 (https://github.com/taoqf/node-html-parser, MIT) | Upstream LOC: 1760 -> CP LOC: 1687 (95.9%)
//
// A very fast HTML parser, generating a simplified DOM, with CSS selector query support.
const std = @import("std");

export * from "./void_tag.cp";
export * from "./dom.cp";
export * from "./selector.cp";

import { VoidTag, isClosedByOpening, isClosedByClosing, isClosedByClosingExceptP } from "./void_tag.cp";
import { Node, NodeType, Range, Attribute, DOMTokenList, decodeEntitiesAlloc, encodeEntitiesAlloc, trimText, isWhitespaceText } from "./dom.cp";
import { matches, closest, querySelector as selectorQueryOne, querySelectorAll as selectorQueryAll } from "./selector.cp";

/// Block text elements whose inner content is scanned verbatim until closing tag.
pub struct BlockTextElements {
    pub script: bool = true,
    pub noscript: bool = true,
    pub style: bool = true,
    pub pre: bool = true,

    pub fn isBlockText(tag: []const u8): bool {
        return std.ascii.eqlIgnoreCase(tag, "script") or
            std.ascii.eqlIgnoreCase(tag, "noscript") or
            std.ascii.eqlIgnoreCase(tag, "style") or
            std.ascii.eqlIgnoreCase(tag, "pre");
    }

    pub fn shouldKeepContent(tag: []const u8): bool {
        if (std.ascii.eqlIgnoreCase(tag, "script")) return _.script;
        if (std.ascii.eqlIgnoreCase(tag, "noscript")) return _.noscript;
        if (std.ascii.eqlIgnoreCase(tag, "style")) return _.style;
        if (std.ascii.eqlIgnoreCase(tag, "pre")) return _.pre;
        return true;
    }
}

/// Configuration options for `parse()` and `valid()` (mirrors `node-html-parser` `Options`).
pub struct ParseOptions {
    pub lower_case_tag_name: bool = false,
    pub comment: bool = false,
    pub fix_nested_a_tags: bool = false,
    pub parse_none_closed_tags: bool = false,
    pub preserve_tag_nesting: bool = false,
    pub close_all_by_closing: bool = false,
    pub void_tag_closing_slash: bool = false,
    pub custom_void_tags: ([]const []const u8)? = null,
    pub block_text_elements: BlockTextElements = BlockTextElements {},

    pub static fn default(): ParseOptions {
        return .{};
    }
}

/// Owned parsed HTML document with arena-managed DOM nodes.
pub struct ParsedDocument {
    pub root: *Node,
    arena: std.heap.ArenaAllocator,

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocator(*_): std.mem.Allocator {
        return _.arena.allocator();
    }

    pub fn querySelector(alloc: std.mem.Allocator, selector: []const u8): !(*Node)? {
        return try selectorQueryOne(alloc, _.root, selector);
    }

    pub fn querySelectorAll(alloc: std.mem.Allocator, selector: []const u8): ![]*Node {
        return try selectorQueryAll(alloc, _.root, selector);
    }

    pub fn getElementById(id: []const u8): (*Node)? {
        return _.root.getElementById(id);
    }

    pub fn getElementsByTagName(alloc: std.mem.Allocator, tag: []const u8): ![]*Node {
        return try _.root.getElementsByTagName(alloc, tag);
    }

    pub fn text(alloc: std.mem.Allocator): ![]u8 {
        return try _.root.text(alloc);
    }

    pub fn structuredText(alloc: std.mem.Allocator): ![]u8 {
        return try _.root.structuredText(alloc);
    }

    pub fn innerHTML(alloc: std.mem.Allocator): ![]u8 {
        return try _.root.innerHTML(alloc);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try _.root.toString(alloc);
    }
}

/// Find the end of an HTML tag starting at `pos` (where `data[pos] == '<'`), respecting quotes.
fn findTagEnd(data: []const u8, start: usize): usize? {
    let i = start + 1;
    let quote: u8 = 0;
    while (i < data.len) {
        const c = data[i];
        if (quote != 0) {
            if (c == quote) quote = 0;
        } else if (c == '"' or c == '\'') {
            quote = c;
        } else if (c == '>') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Case-insensitive substring search for closing tag `</tag>` starting at `start_pos`.
fn findClosingTag(data: []const u8, tag: []const u8, start_pos: usize): usize? {
    let i = start_pos;
    while (i + tag.len + 3 <= data.len) {
        if (data[i] == '<' and data[i + 1] == '/') {
            if (std.ascii.eqlIgnoreCase(data[(i + 2)..(i + 2 + tag.len)], tag)) {
                let k = i + 2 + tag.len;
                while (k < data.len and std.ascii.isWhitespace(data[k])) k += 1;
                if (k < data.len and data[k] == '>') return i;
            }
        }
        i += 1;
    }
    return null;
}

fn reparentChildren(arena: std.mem.Allocator, source: *Node, parent: *Node): !void {
    const children = try arena.dupe(*Node, source.child_nodes.items);
    source.child_nodes.clearRetainingCapacity();
    for (child of children) {
        child.parent_node = null;
        * = try parent.appendChild(arena, child);
    }
}

/// Core HTML tokenizer and stack-based tree builder (mirrors `base_parse` in `src/nodes/html.ts`).
fn baseParse(
    arena: std.mem.Allocator,
    data: []const u8,
    options: ParseOptions,
    out_stack: *std.ArrayListUnmanaged(*Node),
): !*Node {
    const void_tag = VoidTag {
        add_closing_slash: options.void_tag_closing_slash,
        custom_tags: options.custom_void_tags,
    };
    const root = try Node.createElement(arena, "", "", Range { start: 0, end: data.len }, void_tag);
    try out_stack.append(arena, root);

    let current_parent = root;
    let no_nested_a_idx: usize? = null;
    let pos: usize = 0;

    while (pos < data.len) {
        const lt_opt = std.mem.indexOfScalarPos(u8, data, pos, '<');
        if (lt_opt == null) {
            if (pos < data.len) {
                const tn = try Node.createText(arena, data[pos..], Range { start: pos, end: data.len });
                * = try current_parent.appendChild(arena, tn);
            }
            break;
        }
        const lt = lt_opt.?;

        if (lt > pos) {
            const tn = try Node.createText(arena, data[pos..lt], Range { start: pos, end: lt });
            * = try current_parent.appendChild(arena, tn);
        }

        // Comment: <!-- ... -->
        if (lt + 4 <= data.len and std.mem.eql(u8, data[lt..(lt + 4)], "<!--")) {
            const end_comment = std.mem.indexOfPos(u8, data, lt + 4, "-->");
            const c_end = if (end_comment != null) end_comment.? + 3 else data.len;
            const body_end = end_comment orelse data.len;
            if (options.comment) {
                const cn = try Node.createComment(arena, data[(lt + 4)..body_end], Range { start: lt, end: c_end });
                * = try current_parent.appendChild(arena, cn);
            }
            pos = c_end;
            continue;
        }

        // CDATA: <![CDATA[ ... ]]>
        if (lt + 9 <= data.len and std.mem.eql(u8, data[lt..(lt + 9)], "<![CDATA[")) {
            const end_cd = std.mem.indexOfPos(u8, data, lt + 9, "]]>");
            const cd_end = if (end_cd != null) end_cd.? + 3 else data.len;
            const tn = try Node.createText(arena, data[lt..cd_end], Range { start: lt, end: cd_end });
            * = try current_parent.appendChild(arena, tn);
            pos = cd_end;
            continue;
        }

        // DOCTYPE / declaration: <!...> or <?...>
        if (lt + 1 < data.len and (data[lt + 1] == '!' or data[lt + 1] == '?')) {
            const gt = findTagEnd(data, lt) orelse data.len - 1;
            pos = gt + 1;
            continue;
        }

        // Must start a valid tag name or closing slash
        if (lt + 1 >= data.len or (!std.ascii.isAlphabetic(data[lt + 1]) and data[lt + 1] != '/')) {
            const tn = try Node.createText(arena, data[lt..(lt + 1)], Range { start: lt, end: lt + 1 });
            * = try current_parent.appendChild(arena, tn);
            pos = lt + 1;
            continue;
        }

        const gt_opt = findTagEnd(data, lt);
        if (gt_opt == null) {
            const tn = try Node.createText(arena, data[lt..], Range { start: lt, end: data.len });
            * = try current_parent.appendChild(arena, tn);
            break;
        }
        const gt = gt_opt.?;

        let leading_slash = false;
        let cur = lt + 1;
        if (cur < gt and data[cur] == '/') {
            leading_slash = true;
            cur += 1;
        }
        const name_start = cur;
        while (cur < gt and !std.ascii.isWhitespace(data[cur]) and data[cur] != '/') cur += 1;
        if (cur == name_start) {
            pos = gt + 1;
            continue;
        }

        const raw_tag = data[name_start..cur];
        const tag_name = if (options.lower_case_tag_name) try std.ascii.allocLowerString(arena, raw_tag) else raw_tag;

        let attrs_end = gt;
        let closing_slash = false;
        if (!leading_slash and attrs_end > cur and data[attrs_end - 1] == '/') {
            closing_slash = true;
            attrs_end -= 1;
        }
        let raw_attrs_sep: u8 = ' ';
        let raw_attrs: []const u8 = "";
        if (cur < attrs_end) {
            if (std.ascii.isWhitespace(data[cur])) {
                raw_attrs_sep = data[cur];
                raw_attrs = std.mem.trimEnd(u8, data[(cur + 1)..attrs_end], " \t\r\n");
            } else {
                raw_attrs = std.mem.trimEnd(u8, data[cur..attrs_end], " \t\r\n");
            }
        }

        pos = gt + 1;

        if (!leading_slash) {
            if (!closing_slash and !options.preserve_tag_nesting) {
                while (out_stack.items.len > 1 and isClosedByOpening(current_parent.raw_tag_name, tag_name)) {
                    * = out_stack.pop();
                    current_parent = out_stack.items[out_stack.items.len - 1];
                }
            }
            if (options.fix_nested_a_tags and std.ascii.eqlIgnoreCase(tag_name, "a")) {
                if (idx := no_nested_a_idx) {
                    if (idx < out_stack.items.len) {
                        out_stack.items.len = idx;
                        current_parent = out_stack.items[out_stack.items.len - 1];
                    }
                }
                no_nested_a_idx = out_stack.items.len;
            }

            let element = try Node.createElement(arena, tag_name, raw_attrs, Range { start: lt, end: pos }, void_tag);
            element.raw_attrs_separator = raw_attrs_sep;
            current_parent = try current_parent.appendChild(arena, element);
            try out_stack.append(arena, current_parent);

            if (!closing_slash and options.block_text_elements.isBlockText(tag_name)) {
                const close_idx = findClosingTag(data, tag_name, pos);
                const text_end = close_idx orelse data.len;
                if (options.block_text_elements.shouldKeepContent(tag_name)) {
                    const inner = data[pos..text_end];
                    if (inner.len > 0 and !isWhitespaceText(inner)) {
                        const tn = try Node.createText(arena, inner, Range { start: pos, end: text_end });
                        * = try current_parent.appendChild(arena, tn);
                    }
                }
                if (ci := close_idx) {
                    const close_gt = findTagEnd(data, ci) orelse data.len - 1;
                    pos = close_gt + 1;
                    leading_slash = true;
                } else {
                    pos = data.len;
                }
            }
        }

        if (leading_slash or closing_slash or void_tag.isVoidElement(tag_name)) {
            if (no_nested_a_idx != null and std.ascii.eqlIgnoreCase(tag_name, "a")) {
                no_nested_a_idx = null;
            }
            while (out_stack.items.len > 1) {
                if (std.ascii.eqlIgnoreCase(current_parent.raw_tag_name, tag_name)) {
                    current_parent.range.end = pos;
                    * = out_stack.pop();
                    current_parent = out_stack.items[out_stack.items.len - 1];
                    break;
                }
                if (isClosedByClosing(current_parent.raw_tag_name, tag_name)) {
                    * = out_stack.pop();
                    current_parent = out_stack.items[out_stack.items.len - 1];
                    continue;
                }
                if (std.ascii.eqlIgnoreCase(current_parent.raw_tag_name, "p") and out_stack.items.len > 2) {
                    const container = out_stack.items[out_stack.items.len - 2];
                    if (std.ascii.eqlIgnoreCase(container.raw_tag_name, tag_name) and !isClosedByClosingExceptP(tag_name)) {
                        current_parent.range.end = pos;
                        * = out_stack.pop();
                        current_parent = out_stack.items[out_stack.items.len - 1];
                        continue;
                    }
                }
                if (options.close_all_by_closing) {
                    let match_idx: usize? = null;
                    let k = out_stack.items.len - 1;
                    while (k > 0) {
                        k -= 1;
                        if (std.ascii.eqlIgnoreCase(out_stack.items[k].raw_tag_name, tag_name)) {
                            match_idx = k;
                            break;
                        }
                    }
                    if (mi := match_idx) {
                        while (out_stack.items.len > mi + 1) {
                            current_parent.range.end = pos;
                            * = out_stack.pop();
                            current_parent = out_stack.items[out_stack.items.len - 1];
                        }
                        continue;
                    }
                }
                break;
            }
        }
    }
    return root;
}

/// Parse an HTML string into a `ParsedDocument` containing the root `Node`.
pub fn parse(allocator: std.mem.Allocator, data: []const u8, options: ParseOptions): !ParsedDocument {
    let arena = std.heap.ArenaAllocator.init(allocator);
    errdefer arena.deinit();
    const a = arena.allocator();

    let stack: std.ArrayListUnmanaged(*Node) = .empty;
    const root = try baseParse(a, data, options, &stack);

    while (stack.items.len > 1) {
        const last = stack.pop().?;
        const one_before = stack.items[stack.items.len - 1];
        if (!options.parse_none_closed_tags) {
            if (last.parent_node != null and last.parent_node.?.parent_node != null) {
                if (last.parent_node.? == one_before and std.ascii.eqlIgnoreCase(last.raw_tag_name, one_before.raw_tag_name)) {
                    * = one_before.removeChild(last);
                    try reparentChildren(a, last, one_before.parent_node.?);
                    * = stack.pop();
                } else {
                    * = one_before.removeChild(last);
                    try reparentChildren(a, last, one_before);
                }
            }
        }
    }

    return ParsedDocument { root: root, arena: arena };
}

/// Return true if `data` is balanced / valid HTML (all opened non-void tags are properly closed).
pub fn valid(allocator: std.mem.Allocator, data: []const u8, options: ParseOptions): !bool {
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const a = arena.allocator();

    let stack: std.ArrayListUnmanaged(*Node) = .empty;
    * = try baseParse(a, data, options, &stack);
    return stack.items.len == 1;
}
