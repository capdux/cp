// packages/chromium-bidi/src/dom_accessibility_tree.cp
// W3C WebDriver BiDi `script.NodeProperties` DOM tree serializer (with maxDomDepth & shadowRoot)
// and Accessibility tree matcher for `browsingContext.locateNodes`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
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
    pub attributes: ManagedVec<DomAttribute> = ManagedVec<DomAttribute>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.attributes.deinit();
    }

    pub fn addAttr(*_, alloc: std.mem.Allocator, name: string, value: string): void! {
        if (_.attributes.capacity() == 0) _.attributes.alloc = alloc;
        try _.attributes.push(DomAttribute{ name: name, value: value });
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
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try out.appendSlice("{\"type\":\"node\",\"sharedId\":");
        try appendJsonQuoted(alloc, &out, _.sharedId);
        const head = try std.fmt.allocPrint(alloc, ",\"value\":{{\"nodeType\":{d},\"childNodeCount\":{d}", .{ _.nodeType, _.childNodeCount });
        defer { unsafe { alloc.free(head); } }
        try out.appendSlice(head);

        if (_.localName.len > 0) {
            try out.appendSlice(",\"localName\":");
            try appendJsonQuoted(alloc, &out, _.localName);
        }
        if (_.nodeValue.len > 0) {
            try out.appendSlice(",\"nodeValue\":");
            try appendJsonQuoted(alloc, &out, _.nodeValue);
        }
        if (_.attributes.items.len > 0) {
            try out.appendSlice(",\"attributes\":{");
            let i: usize = 0;
            while (i < _.attributes.items.len) {
                if (i > 0) try out.appendByte(',');
                try appendJsonQuoted(alloc, &out, _.attributes.items[i].name);
                try out.appendByte(':');
                try appendJsonQuoted(alloc, &out, _.attributes.items[i].value);
                i += 1;
            }
            try out.appendByte('}');
        }
        try out.appendSlice("}}");
        return out.toOwnedSlice();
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
): ManagedVec<string>! {
    let out = ManagedVec<string>.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < nodes.len) {
        if (maxCount > 0 && out.items.len >= maxCount) break;
        const n = nodes[i];
        if (!n.ignored) {
            const roleOk = roleFilter.len == 0 || eqIgnoreCase(n.role, roleFilter);
            const nameOk = nameFilter.len == 0 || std.mem.eql(u8, n.name, nameFilter);
            if (roleOk && nameOk && n.sharedId.len > 0) {
                try out.push(n.sharedId);
            }
        }
        i += 1;
    }
    return out;
}
