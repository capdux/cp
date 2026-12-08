import { eqIgnoreCase } from "cap:ascii";
import { DomNode, DomRect, isDocument, isWindow, ownerDocument } from "./dom.cp";
import { getStyle, parsePx } from "./style.cp";
const std = @import("std");

pub fn offset(node: *const DomNode): DomRect {
    let r = node.rect;
    if (doc := node.owner_doc) {
        r.top = r.top + doc.scroll_top - doc.client_top;
        r.left = r.left + doc.scroll_left - doc.client_left;
    }
    return r;
}

pub fn width(node: *const DomNode, client: bool): f64 {
    if (client) return node.offset_width;
    return offset(node).width;
}

pub fn height(node: *const DomNode, client: bool): f64 {
    if (client) return node.offset_height;
    return offset(node).height;
}

pub fn offsetParent(node: *DomNode): (*DomNode)? {
    let cur = node.parent;
    while (p := cur) {
        if (isDocument(p) or eqIgnoreCase(p.tag_name, "html") or eqIgnoreCase(p.tag_name, "body")) {
            return p;
        }
        const pos = getStyle(p, "position");
        if (pos.len > 0 and !eqIgnoreCase(pos, "static")) return p;
        cur = p.parent;
    }
    return ownerDocument(node);
}

pub fn position(node: *DomNode, custom_offset_parent: (*DomNode)?): DomRect {
    let parent_off = DomRect{};
    let node_off = DomRect{};
    if (eqIgnoreCase(getStyle(node, "position"), "fixed")) {
        node_off = node.rect;
    } else {
        const parent = custom_offset_parent ?? offsetParent(node);
        node_off = offset(node);
        if (p := parent) {
            if (!eqIgnoreCase(p.tag_name, "html")) {
                parent_off = offset(p);
            }
            const bt = parsePx(getStyle(p, "borderTopWidth"));
            const bl = parsePx(getStyle(p, "borderLeftWidth"));
            parent_off.top += bt - scrollTop(p);
            parent_off.left += bl - scrollLeft(p);
        }
    }
    const mt = parsePx(getStyle(node, "marginTop"));
    const ml = parsePx(getStyle(node, "marginLeft"));
    return DomRect{
        .top = node_off.top - parent_off.top - mt,
        .left = node_off.left - parent_off.left - ml,
        .width = node_off.width,
        .height = node_off.height,
    };
}

pub fn scrollTop(node: *const DomNode): f64 { return node.scroll_top; }
pub fn setScrollTop(node: *DomNode, val: f64) { node.scroll_top = val; }
pub fn scrollLeft(node: *const DomNode): f64 { return node.scroll_left; }
pub fn setScrollLeft(node: *DomNode, val: f64) { node.scroll_left = val; }

fn isScrollableOverflow(val: []const u8): bool {
    return std.mem.indexOf(u8, val, "auto") != null or std.mem.indexOf(u8, val, "scroll") != null;
}

pub fn scrollParent(element: *DomNode, first_possible: bool): (*DomNode)? {
    const pos = getStyle(element, "position");
    const exclude_static = eqIgnoreCase(pos, "absolute");
    if (eqIgnoreCase(pos, "fixed")) return ownerDocument(element);
    let cur = element.parent;
    while (p := cur) {
        if (isDocument(p)) break;
        const is_static = exclude_static and eqIgnoreCase(getStyle(p, "position"), "static");
        if (!is_static) {
            const ov = getStyle(p, "overflow");
            const ovy = getStyle(p, "overflow-y");
            const ovx = getStyle(p, "overflow-x");
            if (isScrollableOverflow(ov) or isScrollableOverflow(ovy) or isScrollableOverflow(ovx)) {
                if (first_possible or height(p, false) < p.scroll_height) return p;
            }
        }
        cur = p.parent;
    }
    return ownerDocument(element);
}

fn scrollToParent(selected: *const DomNode, sp: *DomNode): f64 {
    const h = height(sp, false);
    const cur_top = sp.scroll_top;
    const bottom = cur_top + h;
    const sel_off = offset(selected);
    if (sel_off.top < cur_top) {
        sp.scroll_top = sel_off.top;
    } else if (sel_off.top + sel_off.height > bottom) {
        sp.scroll_top = sel_off.top + sel_off.height - h;
    }
    return sp.scroll_top;
}

pub fn scrollTo(selected: *DomNode, scroll_parent_opt: (*DomNode)?): f64 {
    if (s := scroll_parent_opt) return scrollToParent(selected, s);
    if (found := scrollParent(selected, false)) return scrollToParent(selected, found);
    return 0.0;
}

pub fn scrollbarSize(offset_w: f64, client_w: f64): f64 {
    const diff = offset_w - client_w;
    return if (diff > 0.0) diff else 0.0;
}
