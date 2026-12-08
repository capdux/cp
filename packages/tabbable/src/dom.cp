const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub const NODE_TYPE_ELEMENT: u8 = 1;
pub const NODE_TYPE_DOCUMENT_FRAGMENT: u8 = 11;

pub const CANDIDATE_SELECTORS: [14][]const u8 = [
    "input:not([inert]):not([inert] *)",
    "select:not([inert]):not([inert] *)",
    "textarea:not([inert]):not([inert] *)",
    "a[href]:not([inert]):not([inert] *)",
    "area[href]:not([inert]):not([inert] *)",
    "button:not([inert]):not([inert] *)",
    "[tabindex]:not(slot):not([inert]):not([inert] *)",
    "audio[controls]:not([inert]):not([inert] *)",
    "video[controls]:not([inert]):not([inert] *)",
    "[contenteditable=\"\"]:not([inert]):not([inert] *)",
    "[contenteditable=\"true\" i]:not([inert]):not([inert] *)",
    "[contenteditable=\"plaintext-only\" i]:not([inert]):not([inert] *)",
    "details>summary:first-of-type:not([inert]):not([inert] *)",
    "details:not([inert]):not([inert] *)",
];

pub enum Visibility {
    Visible,
    Hidden,
    Collapse,
}

pub struct Attr {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct DomNode {
    pub id: usize,
    pub tag_name: []const u8,
    pub node_type: u8 = NODE_TYPE_ELEMENT,
    pub parent: usize? = null,
    pub children: std.ArrayList(usize) = .empty,
    pub attrs: std.ArrayList(Attr) = .empty,
    pub tab_index: i32 = -1,
    pub tab_index_explicit: bool = false,
    pub disabled: bool = false,
    pub open: bool = false,
    pub is_modal: bool = false,
    pub checked: bool = false,
    pub input_type: []const u8 = "",
    pub name_attr: []const u8 = "",
    pub form_id: usize? = null,
    pub is_connected: bool = true,
    pub visibility: Visibility = Visibility.Visible,
    pub client_rect_count: usize = 1,
    pub rect_width: f64 = 100.0,
    pub rect_height: f64 = 20.0,
    pub check_visibility_result: bool? = null,
    pub shadow_root: usize? = null,
    pub shadow_host: usize? = null,
    pub undisclosed_shadow: bool = false,
    pub assigned_slot: usize? = null,
    pub assigned_elements: std.ArrayList(usize) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.children.deinit(allocator);
        _.attrs.deinit(allocator);
        _.assigned_elements.deinit(allocator);
    }

    pub fn hasAttr(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.attrs.items.len) : (i += 1) {
            if (eqIgnoreCase(_.attrs.items[i].name, name)) return true;
        }
        return false;
    }

    pub fn getAttr(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attrs.items.len) : (i += 1) {
            if (eqIgnoreCase(_.attrs.items[i].name, name)) return _.attrs.items[i].value;
        }
        return null;
    }

    pub fn setAttr(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.attrs.items.len) : (i += 1) {
            if (eqIgnoreCase(_.attrs.items[i].name, name)) {
                _.attrs.items[i].value = value;
                return;
            }
        }
        try _.attrs.append(allocator, Attr{ name: name, value: value });
    }
}

pub struct DomTree {
    pub nodes: std.ArrayList(DomNode) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].deinit(allocator);
        }
        _.nodes.deinit(allocator);
    }

    pub fn createElement(*_, allocator: std.mem.Allocator, tag_name: []const u8): !usize {
        const id = _.nodes.items.len;
        let default_ti: i32 = -1;
        if (isNaturallyFocusableTag(tag_name)) default_ti = 0;
        try _.nodes.append(allocator, DomNode{
            id: id,
            tag_name: tag_name,
            tab_index: default_ti,
        });
        return id;
    }

    pub fn createShadowRoot(*_, allocator: std.mem.Allocator, host_id: usize): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, DomNode{
            id: id,
            tag_name: "#shadow-root",
            node_type: NODE_TYPE_DOCUMENT_FRAGMENT,
            shadow_host: host_id,
        });
        _.nodes.items[host_id].shadow_root = id;
        return id;
    }

    pub fn appendChild(*_, allocator: std.mem.Allocator, parent_id: usize, child_id: usize): !void {
        _.nodes.items[child_id].parent = parent_id;
        try _.nodes.items[parent_id].children.append(allocator, child_id);
    }

    pub fn assignToSlot(*_, allocator: std.mem.Allocator, slot_id: usize, elem_id: usize): !void {
        _.nodes.items[elem_id].assigned_slot = slot_id;
        try _.nodes.items[slot_id].assigned_elements.append(allocator, elem_id);
    }

    pub fn setTabIndex(*_, allocator: std.mem.Allocator, node_id: usize, value: []const u8): !void {
        try _.nodes.items[node_id].setAttr(allocator, "tabindex", value);
        if (parsed := parseInt10(value)) {
            _.nodes.items[node_id].tab_index = parsed;
            _.nodes.items[node_id].tab_index_explicit = true;
        }
    }

    pub fn get(node_id: usize): *const DomNode {
        const items = _.nodes.items;
        return &items[node_id];
    }

    pub fn getMut(*_, node_id: usize): *DomNode {
        return &_.nodes.items[node_id];
    }

    pub fn contains(ancestor_id: usize, descendant_id: usize): bool {
        let cur: usize? = descendant_id;
        while (cid := cur) {
            if (cid == ancestor_id) return true;
            cur = _.nodes.items[cid].parent;
        }
        return false;
    }

    pub fn getRootNode(node_id: usize): usize {
        let cur = node_id;
        while (p := _.nodes.items[cur].parent) {
            cur = p;
        }
        return cur;
    }
}

pub fn isNaturallyFocusableTag(tag: []const u8): bool {
    return eqIgnoreCase(tag, "INPUT") || eqIgnoreCase(tag, "SELECT") ||
        eqIgnoreCase(tag, "TEXTAREA") || eqIgnoreCase(tag, "BUTTON");
}

pub fn parseInt10(raw: []const u8): i32? {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return null;
    let i: usize = 0;
    let neg = false;
    if (trimmed[0] == '-') {
        neg = true;
        i = 1;
    } else if (trimmed[0] == '+') {
        i = 1;
    }
    if (i >= trimmed.len || trimmed[i] < '0' || trimmed[i] > '9') return null;
    let val: i64 = 0;
    while (i < trimmed.len && trimmed[i] >= '0' && trimmed[i] <= '9') : (i += 1) {
        val = val * 10 + (trimmed[i] - '0');
        if (val > 2147483647) break;
    }
    return @intCast(if (neg) -val else val);
}

pub fn isInert(tree: *const DomTree, node_id: usize, look_up: bool): bool {
    const node = tree.get(node_id);
    if (node.hasAttr("inert")) return true;
    if (!look_up) return false;
    let cur = node.parent;
    while (pid := cur) {
        const p = tree.get(pid);
        if (p.hasAttr("inert")) return true;
        cur = p.parent;
    }
    return false;
}

pub fn isActiveModalDialog(node: *const DomNode): bool {
    return eqIgnoreCase(node.tag_name, "DIALOG") && node.open && node.is_modal;
}

pub fn isInInertFlatTree(tree: *const DomTree, node_id: usize): bool {
    let cur: usize? = node_id;
    while (cid := cur) {
        const node = tree.get(cid);
        if (isInert(tree, cid, false)) return true;
        if (isActiveModalDialog(node)) return false;
        const next_id = node.assigned_slot ?? node.parent;
        if (nid := next_id) {
            const next_node = tree.get(nid);
            if (next_node.node_type == NODE_TYPE_DOCUMENT_FRAGMENT && next_node.shadow_host != null) {
                cur = next_node.shadow_host;
            } else {
                cur = nid;
            }
        } else {
            cur = null;
        }
    }
    return false;
}

pub fn isContentEditable(node: *const DomNode): bool {
    if (val := node.getAttr("contenteditable")) {
        return val.len == 0 || eqIgnoreCase(val, "true") || eqIgnoreCase(val, "plaintext-only");
    }
    return false;
}

pub fn hasTabIndex(node: *const DomNode): bool {
    if (val := node.getAttr("tabindex")) {
        return parseInt10(val) != null;
    }
    return false;
}

pub fn isFirstSummaryOfDetails(tree: *const DomTree, node_id: usize): bool {
    const node = tree.get(node_id);
    if (!eqIgnoreCase(node.tag_name, "SUMMARY")) return false;
    const pid = node.parent ?? return false;
    const parent = tree.get(pid);
    if (!eqIgnoreCase(parent.tag_name, "DETAILS")) return false;
    let i: usize = 0;
    while (i < parent.children.items.len) : (i += 1) {
        const cid = parent.children.items[i];
        if (eqIgnoreCase(tree.get(cid).tag_name, "SUMMARY")) return cid == node_id;
    }
    return false;
}

pub fn isInsideClosedDetails(tree: *const DomTree, node_id: usize): bool {
    let cur: usize? = if (isFirstSummaryOfDetails(tree, node_id)) tree.get(node_id).parent else node_id;
    if (cid := cur) cur = tree.get(cid).parent;
    while (pid := cur) {
        const p = tree.get(pid);
        if (eqIgnoreCase(p.tag_name, "DETAILS") && !p.open) return true;
        cur = p.parent;
    }
    return false;
}

pub fn matchesCandidateSelector(tree: *const DomTree, node_id: usize, include_iframe: bool): bool {
    if (isInert(tree, node_id, true)) return false;
    const node = tree.get(node_id);
    const tag = node.tag_name;
    if (eqIgnoreCase(tag, "INPUT") || eqIgnoreCase(tag, "SELECT") ||
        eqIgnoreCase(tag, "TEXTAREA") || eqIgnoreCase(tag, "BUTTON") || eqIgnoreCase(tag, "DETAILS")) {
        return true;
    }
    if ((eqIgnoreCase(tag, "A") || eqIgnoreCase(tag, "AREA")) && node.hasAttr("href")) return true;
    if ((eqIgnoreCase(tag, "AUDIO") || eqIgnoreCase(tag, "VIDEO")) && node.hasAttr("controls")) return true;
    if (node.hasAttr("tabindex") && !eqIgnoreCase(tag, "SLOT")) return true;
    if (isContentEditable(node)) return true;
    if (isFirstSummaryOfDetails(tree, node_id)) return true;
    if (include_iframe && eqIgnoreCase(tag, "IFRAME")) return true;
    return false;
}
