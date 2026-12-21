// Element containers & DOM Node Parser (port of dom/element-container.ts, text-container.ts, elements/*, replaced-elements/*, node-parser.ts)
const std = @import("std");
import { Context } from "../core/context.cp";
import { Bounds } from "../css/layout/bounds.cp";
import { TextBounds, layoutTextBounds } from "../css/layout/text.cp";
import { CSSParsedDeclaration } from "../css/declaration.cp";
import { Position, Overflow, DISPLAY_LIST_ITEM } from "../css/property_descriptors.cp";
import { contains } from "../core/bitwise.cp";
import { asciiEqualsIgnoreCase } from "../css/syntax/tokenizer.cp";
import { DomDocument, DomNode, DomNodeKind, NO_DOM_NODE } from "./node.cp";

pub const FLAG_CREATES_STACKING_CONTEXT: u32 = 1 << 1;
pub const FLAG_CREATES_REAL_STACKING_CONTEXT: u32 = 1 << 2;
pub const FLAG_IS_LIST_OWNER: u32 = 1 << 3;
pub const FLAG_DEBUG_RENDER: u32 = 1 << 4;

pub const NO_CONTAINER: u32 = 0xFFFFFFFF;

pub enum ElementKind {
    Generic,
    LI,
    OL,
    Select,
    Textarea,
    Canvas,
    Image,
    IFrame,
    Input,
    SVG,
}

pub struct TextContainer {
    pub text: []const u8,
    pub text_bounds: std.ArrayListUnmanaged(TextBounds),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        let i: usize = 0;
        while (i < _.text_bounds.items.len) {
            _.text_bounds.items[i].deinit(alloc);
            i += 1;
        }
        _.text_bounds.deinit(alloc);
    }
}

pub struct ElementContainer {
    pub id: u32,
    pub dom_id: u32,
    pub kind: ElementKind,
    pub tag: []const u8,
    pub styles: CSSParsedDeclaration,
    pub bounds: Bounds,
    pub flags: u32 = 0,
    pub text_nodes: std.ArrayListUnmanaged(TextContainer) = std.ArrayListUnmanaged(TextContainer).empty,
    pub children: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    // Element-specific fields
    pub li_value: i32 = 0,
    pub has_li_value: bool = false,
    pub ol_start: i32 = 1,
    pub ol_reversed: bool = false,
    pub form_value: []const u8 = "",
    pub input_type: []const u8 = "text",
    pub input_checked: bool = false,
    pub img_src: []const u8 = "",
    pub intrinsic_width: u32 = 0,
    pub intrinsic_height: u32 = 0,
    pub canvas_pixels: []const u8 = "",
    pub svg_markup: []const u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.styles.deinit();
        if (_.tag.len > 0) unsafe { alloc.free(_.tag); }
        if (_.form_value.len > 0) unsafe { alloc.free(_.form_value); }
        if (_.img_src.len > 0) unsafe { alloc.free(_.img_src); }
        if (_.canvas_pixels.len > 0) unsafe { alloc.free(_.canvas_pixels); }
        if (_.svg_markup.len > 0) unsafe { alloc.free(_.svg_markup); }
        let i: usize = 0;
        while (i < _.text_nodes.items.len) {
            _.text_nodes.items[i].deinit(alloc);
            i += 1;
        }
        _.text_nodes.deinit(alloc);
        _.children.deinit(alloc);
    }
}

pub struct ContainerTree {
    pub containers: std.ArrayListUnmanaged(ElementContainer),
    pub root_id: u32 = NO_CONTAINER,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): ContainerTree {
        return ContainerTree {
            containers: std.ArrayListUnmanaged(ElementContainer).empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.containers.items.len) {
            _.containers.items[i].deinit(_.alloc);
            i += 1;
        }
        _.containers.deinit(_.alloc);
    }

    pub fn count(): usize {
        return _.containers.items.len;
    }
}

pub fn classifyElementKind(tag: []const u8): ElementKind {
    if (asciiEqualsIgnoreCase(tag, "li")) return ElementKind.LI;
    if (asciiEqualsIgnoreCase(tag, "ol")) return ElementKind.OL;
    if (asciiEqualsIgnoreCase(tag, "select")) return ElementKind.Select;
    if (asciiEqualsIgnoreCase(tag, "textarea")) return ElementKind.Textarea;
    if (asciiEqualsIgnoreCase(tag, "canvas")) return ElementKind.Canvas;
    if (asciiEqualsIgnoreCase(tag, "img")) return ElementKind.Image;
    if (asciiEqualsIgnoreCase(tag, "iframe")) return ElementKind.IFrame;
    if (asciiEqualsIgnoreCase(tag, "input")) return ElementKind.Input;
    if (asciiEqualsIgnoreCase(tag, "svg")) return ElementKind.SVG;
    return ElementKind.Generic;
}

pub fn isListOwnerTag(tag: []const u8): bool {
    return asciiEqualsIgnoreCase(tag, "ol") ||
        asciiEqualsIgnoreCase(tag, "ul") ||
        asciiEqualsIgnoreCase(tag, "menu");
}

pub fn isReplacedElementKind(kind: ElementKind): bool {
    return kind == ElementKind.Canvas ||
        kind == ElementKind.Image ||
        kind == ElementKind.IFrame ||
        kind == ElementKind.Input ||
        kind == ElementKind.SVG;
}

fn computeElementFlags(styles: CSSParsedDeclaration, tag: []const u8, is_root: bool): u32 {
    let flags: u32 = 0;
    if (is_root || styles.opacity < 1.0 || styles.isTransformed() || styles.isPositionedWithZIndex()) {
        flags |= FLAG_CREATES_REAL_STACKING_CONTEXT;
    }
    if (styles.isPositioned() || styles.isFloating() || styles.isInlineLevel() ||
        styles.overflow_x != Overflow.Visible || styles.overflow_y != Overflow.Visible)
    {
        flags |= FLAG_CREATES_STACKING_CONTEXT;
    }
    if (isListOwnerTag(tag)) {
        flags |= FLAG_IS_LIST_OWNER;
    }
    return flags;
}

fn createContainerFromDom(ctx: *Context, tree: *ContainerTree, dom_node: DomNode, is_root: bool): !u32 {
    let styles = try CSSParsedDeclaration.parse(tree.alloc, dom_node.styles);
    errdefer styles.deinit();

    const kind = classifyElementKind(dom_node.tag);
    const flags = computeElementFlags(styles, dom_node.tag, is_root);
    const id: u32 = tree.containers.items.len as u32;

    const tag_copy = try unsafe { tree.alloc.dupe(u8, dom_node.tag) };
    errdefer { unsafe { tree.alloc.free(tag_copy); } }

    let container = ElementContainer {
        id: id,
        dom_id: dom_node.id,
        kind: kind,
        tag: tag_copy,
        styles: styles,
        bounds: dom_node.bounds,
        flags: flags,
        ol_start: dom_node.ol_start,
        ol_reversed: dom_node.ol_reversed,
        input_type: dom_node.input_type,
        input_checked: dom_node.checked,
        intrinsic_width: dom_node.intrinsic_width,
        intrinsic_height: dom_node.intrinsic_height,
    };
    errdefer container.deinit(tree.alloc);

    if (lv := dom_node.li_value) {
        container.li_value = lv;
        container.has_li_value = true;
    }
    if (dom_node.input_value.len > 0) {
        container.form_value = try unsafe { tree.alloc.dupe(u8, dom_node.input_value) };
    }
    if (dom_node.img_src.len > 0) {
        container.img_src = try unsafe { tree.alloc.dupe(u8, dom_node.img_src) };
        * = try ctx.cache.addImage(dom_node.img_src);
    }
    if (dom_node.canvas_pixels.len > 0) {
        container.canvas_pixels = try unsafe { tree.alloc.dupe(u8, dom_node.canvas_pixels) };
    }
    if (dom_node.svg_markup.len > 0) {
        container.svg_markup = try unsafe { tree.alloc.dupe(u8, dom_node.svg_markup) };
    }

    // Cache background images
    for (bg_img of container.styles.background_image.items) {
        if (bg_img.kind == .Url && bg_img.url.len > 0) {
            * = try ctx.cache.addImage(bg_img.url);
        }
    }

    try tree.containers.append(tree.alloc, container);
    return id;
}

fn parseNodeChildren(ctx: *Context, doc: *const DomDocument, tree: *ContainerTree, dom_id: u32, container_id: u32): !void {
    const dom_node = doc.getNode(dom_id) orelse return;
    for (child_dom_id of dom_node.children.items) {
        const child_node = doc.getNode(child_dom_id) orelse continue;
        if (child_node.kind == DomNodeKind.Text) {
            const trimmed = std.mem.trim(u8, child_node.text, " \t\r\n");
            if (trimmed.len == 0) continue;
            const parent_c = &tree.containers.items[container_id];
            const text_copy = try unsafe { tree.alloc.dupe(u8, child_node.text) };
            errdefer { unsafe { tree.alloc.free(text_copy); } }
            const fs_px = if (parent_c.styles.font_size.number > 0.0) parent_c.styles.font_size.number else 16.0;
            const tb = try layoutTextBounds(
                tree.alloc,
                child_node.text,
                if (child_node.bounds.isEmpty()) parent_c.bounds else child_node.bounds,
                fs_px,
                parent_c.styles.line_height,
                parent_c.styles.letter_spacing,
                parent_c.styles.text_transform,
                parent_c.styles.word_break,
                parent_c.styles.overflow_wrap,
            );
            try tree.containers.items[container_id].text_nodes.append(tree.alloc, TextContainer {
                text: text_copy,
                text_bounds: tb,
            });
        } else if (child_node.kind == DomNodeKind.Element) {
            if (asciiEqualsIgnoreCase(child_node.tag, "script") ||
                asciiEqualsIgnoreCase(child_node.tag, "style") ||
                asciiEqualsIgnoreCase(child_node.tag, "noscript"))
            {
                continue;
            }
            const child_cid = try createContainerFromDom(ctx, tree, child_node, false);
            if (!tree.containers.items[child_cid].styles.isVisible()) {
                continue;
            }
            try tree.containers.items[container_id].children.append(tree.alloc, child_cid);
            if (!isReplacedElementKind(tree.containers.items[child_cid].kind)) {
                try parseNodeChildren(ctx, doc, tree, child_dom_id, child_cid);
            }
        }
    }
}

pub fn parseTree(alloc: std.mem.Allocator, ctx: *Context, doc: *const DomDocument, root_dom_id: u32): !ContainerTree {
    let tree = ContainerTree.init(alloc);
    errdefer tree.deinit();

    const root_node = doc.getNode(root_dom_id) orelse return tree;
    const root_cid = try createContainerFromDom(ctx, &tree, root_node, true);
    tree.root_id = root_cid;
    try parseNodeChildren(ctx, doc, &tree, root_dom_id, root_cid);
    return tree;
}
