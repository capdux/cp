import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");

pub const ELEMENT_NODE: u8 = 1;
pub const TEXT_NODE: u8 = 3;
pub const DOCUMENT_NODE: u8 = 9;
pub const WINDOW_NODE: u8 = 100;

pub const CAN_USE_DOM: bool = true;

pub struct DomRect {
    pub top: f64 = 0.0,
    pub left: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,
}

pub struct KvEntry {
    pub key: []u8,
    pub value: []u8,
}

pub const DomEventFn = *const fn (ctx: ?*anyopaque, target: *DomNode, event_type: []const u8) void;

pub struct DomEventListener {
    pub event_type: []const u8,
    pub handler: DomEventFn,
    pub ctx: (*anyopaque)? = null,
    pub capture: bool = false,
}

pub struct DomNode {
    pub allocator: std.mem.Allocator,
    pub node_type: u8 = ELEMENT_NODE,
    pub tag_name: []u8,
    pub id: []u8,
    pub class_name: []u8,
    pub text_content: []u8,
    pub parent: (*DomNode)? = null,
    pub owner_doc: (*DomNode)? = null,
    pub active_el: (*DomNode)? = null,
    pub children: std.ArrayListUnmanaged(*DomNode),
    pub attrs: std.ArrayListUnmanaged(KvEntry),
    pub styles: std.ArrayListUnmanaged(KvEntry),
    pub listeners: std.ArrayListUnmanaged(DomEventListener),
    pub rect: DomRect = DomRect{},
    pub scroll_top: f64 = 0.0,
    pub scroll_left: f64 = 0.0,
    pub scroll_height: f64 = 0.0,
    pub client_top: f64 = 0.0,
    pub client_left: f64 = 0.0,
    pub offset_width: f64 = 0.0,
    pub offset_height: f64 = 0.0,

    pub static fn createElement(allocator: std.mem.Allocator, tag: []const u8, doc: (*DomNode)?): !*DomNode {
        let node = try unsafe { allocator.create(DomNode) };
        node.* = DomNode{
            .allocator = allocator,
            .node_type = ELEMENT_NODE,
            .tag_name = try unsafe { allocator.dupe(u8, tag) },
            .id = try unsafe { allocator.dupe(u8, "") },
            .class_name = try unsafe { allocator.dupe(u8, "") },
            .text_content = try unsafe { allocator.dupe(u8, "") },
            .owner_doc = doc,
            .children = .empty,
            .attrs = .empty,
            .styles = .empty,
            .listeners = .empty,
        };
        return node;
    }

    pub static fn createText(allocator: std.mem.Allocator, content: []const u8, doc: (*DomNode)?): !*DomNode {
        let node = try DomNode.createElement(allocator, "#text", doc);
        node.node_type = TEXT_NODE;
        unsafe { allocator.free(node.text_content); }
        node.text_content = try unsafe { allocator.dupe(u8, content) };
        return node;
    }

    pub static fn createDocument(allocator: std.mem.Allocator): !*DomNode {
        let node = try DomNode.createElement(allocator, "#document", null);
        node.node_type = DOCUMENT_NODE;
        return node;
    }

    pub static fn createWindow(allocator: std.mem.Allocator): !*DomNode {
        let node = try DomNode.createElement(allocator, "#window", null);
        node.node_type = WINDOW_NODE;
        return node;
    }

    pub fn appendChild(*_, child: *DomNode): !void {
        child.parent = _;
        if (child.owner_doc == null) {
            child.owner_doc = if (_.node_type == DOCUMENT_NODE) _ else _.owner_doc;
        }
        try _.children.append(_.allocator, child);
    }

    pub fn setId(*_, new_id: []const u8): !void {
        unsafe { _.allocator.free(_.id); }
        _.id = try unsafe { _.allocator.dupe(u8, new_id) };
    }

    pub fn destroy(*_) {
        unsafe { _.allocator.free(_.tag_name); }
        unsafe { _.allocator.free(_.id); }
        unsafe { _.allocator.free(_.class_name); }
        unsafe { _.allocator.free(_.text_content); }
        for (a in _.attrs.items) {
            unsafe { _.allocator.free(a.key); }
            unsafe { _.allocator.free(a.value); }
        }
        _.attrs.deinit(_.allocator);
        for (s in _.styles.items) {
            unsafe { _.allocator.free(s.key); }
            unsafe { _.allocator.free(s.value); }
        }
        _.styles.deinit(_.allocator);
        _.children.deinit(_.allocator);
        _.listeners.deinit(_.allocator);
        unsafe { _.allocator.destroy(_); }
    }
}

pub fn isDocument(node: *const DomNode): bool {
    return node.node_type == DOCUMENT_NODE;
}

pub fn isWindow(node: *const DomNode): bool {
    return node.node_type == WINDOW_NODE;
}

pub fn isInput(node: *const DomNode): bool {
    return eqIgnoreCase(node.tag_name, "input") or eqIgnoreCase(node.tag_name, "select") or
        eqIgnoreCase(node.tag_name, "textarea") or eqIgnoreCase(node.tag_name, "button");
}

pub fn isVisible(node: *const DomNode): bool {
    return node.offset_width > 0.0 or node.offset_height > 0.0 or node.rect.width > 0.0 or node.rect.height > 0.0;
}

pub fn ownerDocument(node: *DomNode): (*DomNode)? {
    if (node.node_type == DOCUMENT_NODE) return node;
    return node.owner_doc;
}

pub fn ownerWindow(node: *DomNode): (*DomNode)? {
    const doc = ownerDocument(node) ?? return null;
    return doc.parent;
}

pub fn activeElement(doc: *DomNode): (*DomNode)? {
    return doc.active_el;
}
