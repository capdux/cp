// packages/chromium-bidi/src/dom_accessibility_tree.cp
// W3C WebDriver BiDi `script.NodeProperties` DOM tree serializer (with maxDomDepth & shadowRoot)
// and Accessibility tree matcher for `browsingContext.locateNodes`.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";
import { ShadowTreeMode } from "./serialization_engine.cp";

/// DOM NodeType constants (W3C DOM spec).
pub const DOM_ELEMENT_NODE: u16 = 1;
pub const DOM_ATTRIBUTE_NODE: u16 = 2;
pub const DOM_TEXT_NODE: u16 = 3;
pub const DOM_CDATA_NODE: u16 = 4;
pub const DOM_COMMENT_NODE: u16 = 8;
pub const DOM_DOCUMENT_NODE: u16 = 9;
pub const DOM_DOCUMENT_TYPE_NODE: u16 = 10;
pub const DOM_DOCUMENT_FRAGMENT_NODE: u16 = 11;

/// HTML DOM attribute key-value pair.
pub struct DomAttribute {
    pub name: string = "";
    pub value: string = "";
}

/// W3C WebDriver BiDi `script.NodeProperties` representation.
pub struct DomNodeProperties {
    pub sharedId: string = "";
    pub nodeType: u16 = DOM_ELEMENT_NODE;
    pub localName: string = "";
    pub namespaceUri: string = "http://www.w3.org/1999/xhtml";
    pub nodeValue: string = "";
    pub childNodeCount: u32 = 0;
    pub shadowMode: ShadowTreeMode = ShadowTreeMode.None;
    pub attributes: std.ArrayListUnmanaged(DomAttribute) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attributes.deinit(alloc);
    }

    pub fn addAttr(*_, alloc: std.mem.Allocator, name: string, value: string): void! {
        try _.attributes.append(alloc, DomAttribute{ name: name, value: value });
    }

    pub fn getAttr(name: string): string? {
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            if (eqIgnoreCase(_.attributes.items[i].name, name)) return _.attributes.items[i].value;
            i += 1;
        }
        return null;
    }

    /// Serialize to W3C WebDriver BiDi `script.NodeRemoteValue` JSON.
    pub fn formatBidiNodeJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"type\":\"node\",\"sharedId\":");
        try appendJsonQuoted(alloc, &out, _.sharedId);
        const head = try std.fmt.allocPrint(alloc, ",\"value\":{{\"nodeType\":{d},\"childNodeCount\":{d}", .{ _.nodeType, _.childNodeCount });
        defer { unsafe { alloc.free(head); } }
        try out.appendSlice(alloc, head);

        if (_.localName.len > 0) {
            try out.appendSlice(alloc, ",\"localName\":");
            try appendJsonQuoted(alloc, &out, _.localName);
        }
        if (_.nodeValue.len > 0) {
            try out.appendSlice(alloc, ",\"nodeValue\":");
            try appendJsonQuoted(alloc, &out, _.nodeValue);
        }
        if (_.attributes.items.len > 0) {
            try out.appendSlice(alloc, ",\"attributes\":{");
            let i: usize = 0;
            while (i < _.attributes.items.len) {
                if (i > 0) try out.append(alloc, ',');
                try appendJsonQuoted(alloc, &out, _.attributes.items[i].name);
                try out.append(alloc, ':');
                try appendJsonQuoted(alloc, &out, _.attributes.items[i].value);
                i += 1;
            }
            try out.append(alloc, '}');
        }
        try out.appendSlice(alloc, "}}");
        return out.toOwnedSlice(alloc);
    }
}

/// Accessibility tree node (`Accessibility.AXNode` from CDP).
pub struct AxTreeNode {
    pub nodeId: string = "";
    pub sharedId: string = "";
    pub role: string = "";
    pub name: string = "";
    pub description: string = "";
    pub ignored: bool = false;
    pub disabled: bool = false;
    pub focused: bool = false;
}

/// Filter an Accessibility tree for non-ignored nodes matching optional `role` and `name`.
pub fn queryAccessibilityTree(
    alloc: std.mem.Allocator,
    nodes: []const AxTreeNode,
    roleFilter: string,
    nameFilter: string,
    maxCount: usize,
): std.ArrayListUnmanaged(string)! {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < nodes.len) {
        if (maxCount > 0 && out.items.len >= maxCount) break;
        const n = nodes[i];
        if (!n.ignored) {
            const roleOk = roleFilter.len == 0 || eqIgnoreCase(n.role, roleFilter);
            const nameOk = nameFilter.len == 0 || std.mem.eql(u8, n.name, nameFilter);
            if (roleOk && nameOk && n.sharedId.len > 0) {
                try out.append(alloc, n.sharedId);
            }
        }
        i += 1;
    }
    return out;
}
