// Pure CP DOM model for html2canvas (Document, Window, Element, Text)
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Bounds } from "../css/layout/bounds.cp";
import { RawCSSDeclaration } from "../css/declaration.cp";
import { asciiEqualsIgnoreCase } from "../css/syntax/tokenizer.cp";

pub const NO_DOM_NODE: u32 = 0xFFFFFFFF;

pub enum DomNodeKind {
    Element,
    Text,
    Comment,
}

pub struct DomAttr {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct DomNode {
    pub id: u32,
    pub kind: DomNodeKind,
    pub tag: []const u8 = "",
    pub text: []const u8 = "",
    pub parent: u32 = NO_DOM_NODE,
    pub children: ManagedVec<u32>,
    pub attrs: ManagedVec<DomAttr>,
    pub styles: RawCSSDeclaration = RawCSSDeclaration {},
    pub bounds: Bounds = Bounds.empty(),
    // Specialized element state (input, textarea, select, ol, li, img, canvas, svg)
    pub input_type: []const u8 = "text",
    pub input_value: []const u8 = "",
    pub checked: bool = false,
    pub ol_start: i32 = 1,
    pub ol_reversed: bool = false,
    pub li_value: i32? = null,
    pub img_src: []const u8 = "",
    pub intrinsic_width: u32 = 0,
    pub intrinsic_height: u32 = 0,
    pub canvas_pixels: []const u8 = "",
    pub svg_markup: []const u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag.len > 0) unsafe { alloc.free(_.tag); }
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        if (_.input_value.len > 0) unsafe { alloc.free(_.input_value); }
        if (_.img_src.len > 0) unsafe { alloc.free(_.img_src); }
        if (_.svg_markup.len > 0) unsafe { alloc.free(_.svg_markup); }
        if (_.canvas_pixels.len > 0) unsafe { alloc.free(_.canvas_pixels); }
        for (a of _.attrs.items) {
            unsafe { alloc.free(a.name); }
            unsafe { alloc.free(a.value); }
        }
        _.attrs.deinit();
        _.children.deinit();
    }

    pub fn getAttribute(name: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (asciiEqualsIgnoreCase(a.name, name)) {
                return a.value;
            }
        }
        return null;
    }

    pub fn hasAttribute(name: []const u8): bool {
        return _.getAttribute(name) != null;
    }

    pub fn isTag(tag_name: []const u8): bool {
        return _.kind == DomNodeKind.Element && asciiEqualsIgnoreCase(_.tag, tag_name);
    }
}

pub struct DomWindow {
    pub inner_width: f64 = 1024.0,
    pub inner_height: f64 = 768.0,
    pub page_x_offset: f64 = 0.0,
    pub page_y_offset: f64 = 0.0,
    pub device_pixel_ratio: f64 = 1.0,
}

pub struct DomDocument {
    pub nodes: ManagedVec<DomNode>,
    pub document_element: u32 = NO_DOM_NODE,
    pub body: u32 = NO_DOM_NODE,
    pub window: DomWindow = DomWindow {},
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): DomDocument {
        return DomDocument {
            nodes: ManagedVec<DomNode>.init(alloc),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        _.nodes.deinit();
    }

    pub fn createElement(*_, tag: []const u8, bounds: Bounds, styles: RawCSSDeclaration): !u32 {
        const id: u32 = _.nodes.items.len as u32;
        const tag_copy = try unsafe { _.alloc.dupe(u8, tag) };
        errdefer { unsafe { _.alloc.free(tag_copy); } }
        try _.nodes.push(DomNode {
            id: id,
            kind: DomNodeKind.Element,
            tag: tag_copy,
            children: ManagedVec<u32>.init(_.alloc),
            attrs: ManagedVec<DomAttr>.init(_.alloc),
            bounds: bounds,
            styles: styles,
        });
        if (asciiEqualsIgnoreCase(tag, "html") && _.document_element == NO_DOM_NODE) {
            _.document_element = id;
        } else if (asciiEqualsIgnoreCase(tag, "body") && _.body == NO_DOM_NODE) {
            _.body = id;
        }
        return id;
    }

    pub fn createTextNode(*_, text: []const u8, bounds: Bounds): !u32 {
        const id: u32 = _.nodes.items.len as u32;
        const text_copy = try unsafe { _.alloc.dupe(u8, text) };
        errdefer { unsafe { _.alloc.free(text_copy); } }
        try _.nodes.push(DomNode {
            id: id,
            kind: DomNodeKind.Text,
            text: text_copy,
            children: ManagedVec<u32>.init(_.alloc),
            attrs: ManagedVec<DomAttr>.init(_.alloc),
            bounds: bounds,
        });
        return id;
    }

    pub fn appendChild(*_, parent_id: u32, child_id: u32): !void {
        if (parent_id >= _.nodes.items.len || child_id >= _.nodes.items.len) return;
        _.nodes.items[child_id].parent = parent_id;
        try _.nodes.items[parent_id].children.push(child_id);
    }

    pub fn setAttribute(*_, node_id: u32, name: []const u8, value: []const u8): !void {
        if (node_id >= _.nodes.items.len) return;
        let node = &_.nodes.items[node_id];
        let i: usize = 0;
        while (i < node.attrs.items.len) {
            if (asciiEqualsIgnoreCase(node.attrs.items[i].name, name)) {
                unsafe { _.alloc.free(node.attrs.items[i].value); }
                node.attrs.items[i].value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        const n_copy = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(n_copy); } }
        const v_copy = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v_copy); } }
        try node.attrs.push(DomAttr { name: n_copy, value: v_copy });
    }

    pub fn setInputState(*_, node_id: u32, input_type: []const u8, value: []const u8, checked: bool): !void {
        if (node_id >= _.nodes.items.len) return;
        let node = &_.nodes.items[node_id];
        node.input_type = input_type;
        if (node.input_value.len > 0) unsafe { _.alloc.free(node.input_value); }
        node.input_value = try unsafe { _.alloc.dupe(u8, value) };
        node.checked = checked;
    }

    pub fn setImageSource(*_, node_id: u32, src: []const u8, width: u32, height: u32): !void {
        if (node_id >= _.nodes.items.len) return;
        let node = &_.nodes.items[node_id];
        if (node.img_src.len > 0) unsafe { _.alloc.free(node.img_src); }
        node.img_src = try unsafe { _.alloc.dupe(u8, src) };
        node.intrinsic_width = width;
        node.intrinsic_height = height;
    }

    pub fn setCanvasPixels(*_, node_id: u32, width: u32, height: u32, pixels: []const u8): !void {
        if (node_id >= _.nodes.items.len) return;
        let node = &_.nodes.items[node_id];
        if (node.canvas_pixels.len > 0) unsafe { _.alloc.free(node.canvas_pixels); }
        node.canvas_pixels = try unsafe { _.alloc.dupe(u8, pixels) };
        node.intrinsic_width = width;
        node.intrinsic_height = height;
    }

    pub fn setSvgMarkup(*_, node_id: u32, markup: []const u8, width: u32, height: u32): !void {
        if (node_id >= _.nodes.items.len) return;
        let node = &_.nodes.items[node_id];
        if (node.svg_markup.len > 0) unsafe { _.alloc.free(node.svg_markup); }
        node.svg_markup = try unsafe { _.alloc.dupe(u8, markup) };
        node.intrinsic_width = width;
        node.intrinsic_height = height;
    }

    pub fn getNode(node_id: u32): DomNode? {
        if (node_id >= _.nodes.items.len) return null;
        return _.nodes.items[node_id];
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }
}
