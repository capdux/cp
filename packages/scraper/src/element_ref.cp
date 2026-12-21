// scraper/src/element_ref.cp
// Element handle (`ElementRef`) for DOM navigation, text extraction, HTML serialization,
// and CSS selector querying matching crates.io/scraper@0.29.0 (src/element_ref/).

const std = @import("std");
import { escapeHtml } from "../../html-escape/src/index.cp";
import { eqIgnoreCase } from "cap:ascii";
import { CaseSensitivity, NodeKind, ElementData, NONE_ID, DomTree } from "./node.cp";
import { Selector } from "./selector.cp";

/// Returns true if `tag` is an HTML5 void element (serialized without a closing tag).
pub fn isVoidElement(tag: []const u8): bool {
    return eqIgnoreCase(tag, "area") or eqIgnoreCase(tag, "base") or eqIgnoreCase(tag, "br") or
           eqIgnoreCase(tag, "col") or eqIgnoreCase(tag, "embed") or eqIgnoreCase(tag, "hr") or
           eqIgnoreCase(tag, "img") or eqIgnoreCase(tag, "input") or eqIgnoreCase(tag, "link") or
           eqIgnoreCase(tag, "meta") or eqIgnoreCase(tag, "param") or eqIgnoreCase(tag, "source") or
           eqIgnoreCase(tag, "track") or eqIgnoreCase(tag, "wbr");
}

/// Returns true if `tag` is an HTML5 raw-text element (text content is not HTML-escaped on serialize).
pub fn isRawTextElement(tag: []const u8): bool {
    return eqIgnoreCase(tag, "script") or eqIgnoreCase(tag, "style") or
           eqIgnoreCase(tag, "xmp") or eqIgnoreCase(tag, "iframe") or
           eqIgnoreCase(tag, "noembed") or eqIgnoreCase(tag, "noframes") or
           eqIgnoreCase(tag, "plaintext");
}

/// Appends HTML-escaped `text` into `out` using `html-escape`.
pub fn appendEscapedHtml(allocator: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
    if (text.len == 0) return;
    let stack_buf: [512]u8 = undefined;
    if (text.len * 6 <= stack_buf.len) {
        const n = escapeHtml(text, stack_buf[0..]);
        try out.appendSlice(allocator, stack_buf[0..n]);
        return;
    }
    const heap_buf = try unsafe { allocator.alloc(u8, text.len * 6 + 16) };
    defer { unsafe { allocator.free(heap_buf); } }
    const n = escapeHtml(text, heap_buf);
    try out.appendSlice(allocator, heap_buf[0..n]);
}

/// Recursively serializes a DOM node at `node_id` into `out`.
pub fn serializeNodeInto(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, out: *std.ArrayList(u8)): !void {
    const node = &tree.nodes.items[node_id];
    switch (node.value.kind) {
        NodeKind.Document, NodeKind.Fragment => {
            let child = node.first_child;
            while (child != NONE_ID) {
                try serializeNodeInto(allocator, tree, child, out);
                child = tree.nodes.items[child].next_sibling;
            }
        },
        NodeKind.Doctype => {
            try out.appendSlice(allocator, "<!DOCTYPE ");
            try out.appendSlice(allocator, if (node.value.doctype.name.len > 0) node.value.doctype.name else "html");
            try out.append(allocator, '>');
        },
        NodeKind.Comment => {
            try out.appendSlice(allocator, "<!--");
            try out.appendSlice(allocator, node.value.text_data);
            try out.appendSlice(allocator, "-->");
        },
        NodeKind.ProcessingInstruction => {
            try out.appendSlice(allocator, "<?");
            try out.appendSlice(allocator, node.value.pi.target);
            if (node.value.pi.data.len > 0) {
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, node.value.pi.data);
            }
            try out.appendSlice(allocator, "?>");
        },
        NodeKind.Text => {
            const parent = node.parent;
            const raw_parent = parent != NONE_ID and tree.nodes.items[parent].value.kind == NodeKind.Element and
                isRawTextElement(tree.nodes.items[parent].value.element.tag_name);
            if (raw_parent) {
                try out.appendSlice(allocator, node.value.text_data);
            } else {
                try appendEscapedHtml(allocator, out, node.value.text_data);
            }
        },
        NodeKind.Element => {
            const elem = &node.value.element;
            try out.append(allocator, '<');
            try out.appendSlice(allocator, elem.tag_name);
            for (a of elem.attrs.items) {
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, a.name);
                try out.appendSlice(allocator, "=\"");
                try appendEscapedHtml(allocator, out, a.value);
                try out.append(allocator, '"');
            }
            try out.append(allocator, '>');
            if (!isVoidElement(elem.tag_name)) {
                let child = node.first_child;
                while (child != NONE_ID) {
                    try serializeNodeInto(allocator, tree, child, out);
                    child = tree.nodes.items[child].next_sibling;
                }
                try out.appendSlice(allocator, "</");
                try out.appendSlice(allocator, elem.tag_name);
                try out.append(allocator, '>');
            }
        },
    }
}

fn collectTextRec(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, out: *std.ArrayList(u8)): !void {
    const node = &tree.nodes.items[node_id];
    if (node.value.kind == NodeKind.Text) {
        try out.appendSlice(allocator, node.value.text_data);
        return;
    }
    let child = node.first_child;
    while (child != NONE_ID) {
        try collectTextRec(allocator, tree, child, out);
        child = tree.nodes.items[child].next_sibling;
    }
}

fn collectSelectRec(
    allocator: std.mem.Allocator,
    tree: *const DomTree,
    node_id: usize,
    selector: *const Selector,
    out: *std.ArrayList(ElementRef),
    include_self: bool,
): !void {
    if (include_self and tree.nodes.items[node_id].value.kind == NodeKind.Element) {
        if (selector.matchesNode(tree, node_id)) {
            try out.append(allocator, ElementRef { tree: tree, node_id: node_id });
        }
    }
    let child = tree.nodes.items[node_id].first_child;
    while (child != NONE_ID) {
        try collectSelectRec(allocator, tree, child, selector, out, true);
        child = tree.nodes.items[child].next_sibling;
    }
}

/// Borrowed reference to an element inside an `Html` DOM tree (`scraper::ElementRef`).
pub struct ElementRef {
    pub tree: *const DomTree,
    pub node_id: usize,

    pub static fn wrap(tree: *const DomTree, node_id: usize): ElementRef? {
        if (node_id == NONE_ID or node_id >= tree.nodes.items.len) return null;
        if (tree.nodes.items[node_id].value.kind != NodeKind.Element) return null;
        return ElementRef { tree: tree, node_id: node_id };
    }

    /// Returns a pointer to the underlying `ElementData`.
    pub fn value(): *const ElementData {
        const items = _.tree.nodes.items;
        return &items[_.node_id].value.element;
    }

    /// Returns the element's tag name.
    pub fn name(): []const u8 {
        return _.value().tag_name;
    }

    /// Returns the element's `id` attribute if present.
    pub fn id(): ([]const u8)? {
        return _.value().id();
    }

    /// Returns the value of attribute `attr_name`, or `null`.
    pub fn attr(attr_name: []const u8): ([]const u8)? {
        return _.value().attr(attr_name);
    }

    /// Returns true if the element has CSS class `class_name`.
    pub fn hasClass(class_name: []const u8, cs: CaseSensitivity): bool {
        return _.value().hasClass(class_name, cs);
    }

    /// Returns the parent element, or `null` if none.
    pub fn parentElement(): ElementRef? {
        const p = _.tree.parentElement(_.node_id);
        return ElementRef.wrap(_.tree, p);
    }

    /// Returns the previous sibling element, or `null`.
    pub fn prevSiblingElement(): ElementRef? {
        const p = _.tree.prevElementSibling(_.node_id);
        return ElementRef.wrap(_.tree, p);
    }

    /// Returns the next sibling element, or `null`.
    pub fn nextSiblingElement(): ElementRef? {
        const n = _.tree.nextElementSibling(_.node_id);
        return ElementRef.wrap(_.tree, n);
    }

    /// Returns true if this element has any element children.
    pub fn hasChildren(): bool {
        return _.tree.nodes.items[_.node_id].first_child != NONE_ID;
    }

    /// Collects all direct child elements into an owned slice.
    pub fn childElementsAlloc(allocator: std.mem.Allocator): ![]ElementRef {
        let list: std.ArrayList(ElementRef) = .empty;
        errdefer list.deinit(allocator);
        let child = _.tree.nodes.items[_.node_id].first_child;
        while (child != NONE_ID) {
            if (_.tree.nodes.items[child].value.kind == NodeKind.Element) {
                try list.append(allocator, ElementRef { tree: _.tree, node_id: child });
            }
            child = _.tree.nodes.items[child].next_sibling;
        }
        return list.toOwnedSlice(allocator);
    }

    /// Returns true if this element matches `selector`.
    pub fn matches(selector: *const Selector): bool {
        return selector.matchesNode(_.tree, _.node_id);
    }

    /// Selects all descendant elements (excluding self) matching `selector`.
    pub fn selectAlloc(allocator: std.mem.Allocator, selector: *const Selector): ![]ElementRef {
        let list: std.ArrayList(ElementRef) = .empty;
        errdefer list.deinit(allocator);
        try collectSelectRec(allocator, _.tree, _.node_id, selector, &list, false);
        return list.toOwnedSlice(allocator);
    }

    /// Returns the first descendant element matching `selector`, or `null`.
    pub fn selectFirst(allocator: std.mem.Allocator, selector: *const Selector): !ElementRef? {
        const all = try _.selectAlloc(allocator, selector);
        defer { unsafe { allocator.free(all); } }
        return if (all.len > 0) all[0] else null;
    }

    /// Concatenates all descendant text nodes into an owned UTF-8 string.
    pub fn textAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try collectTextRec(allocator, _.tree, _.node_id, &out);
        return out.toOwnedSlice(allocator);
    }

    /// Serializes this element and its descendants (`outerHTML`).
    pub fn htmlAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try serializeNodeInto(allocator, _.tree, _.node_id, &out);
        return out.toOwnedSlice(allocator);
    }

    /// Serializes this element's children only (`innerHTML`).
    pub fn innerHtmlAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let child = _.tree.nodes.items[_.node_id].first_child;
        while (child != NONE_ID) {
            try serializeNodeInto(allocator, _.tree, child, &out);
            child = _.tree.nodes.items[child].next_sibling;
        }
        return out.toOwnedSlice(allocator);
    }
}

export {
    isVoidElement,
    isRawTextElement,
    appendEscapedHtml,
    serializeNodeInto,
    ElementRef,
};
