// SVGO Removal Plugins (All 28 Builtin Removal Plugins)
// Ported from svgo@4.1.0 plugins/remove*.js

const std = @import("std");
import { ManagedVec } from "cap:col";

import { isSpace, eqIgnoreCase } from "cap:ascii";
import { XastDoc, XastNodeKind, NO_NODE, querySelectorAll } from "./xast.cp";
import {
    isKnownElem,
    isContainerElem,
    isNonRenderingElem,
    isEditorNamespace,
    isElemAllowedChild,
} from "./collections_elems.cp";
import {
    isElemAllowedAttr,
    getDefaultAttrValue,
    isAttrDeprecated,
    isInheritableAttr,
    isPresentationNonInheritableGroupAttr,
    isEventAttr,
} from "./collections_attrs.cp";
import { parsePathData } from "./path_parser.cp";
import { computePathBBox, bboxesIntersect, BBox } from "./path_optimizer.cp";
import { collectStylesheet, computeStyle } from "./style.cp";

// ============================================================================
// 1. removeDoctype
// ============================================================================

pub fn runRemoveDoctype(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const nodes = try doc.collectAllNodes(alloc, doc.root_id);
    defer { unsafe { alloc.free(nodes); } }

    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        const nid = nodes[i];
        if (!doc.isAttached(nid)) continue;
        if (doc.getNode(nid).kind == .Doctype) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 2. removeXMLProcInst
// ============================================================================

pub fn runRemoveXMLProcInst(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const nodes = try doc.collectAllNodes(alloc, doc.root_id);
    defer { unsafe { alloc.free(nodes); } }

    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        const nid = nodes[i];
        if (!doc.isAttached(nid)) continue;
        const n = doc.getNode(nid);
        if (n.kind == .Instruction && std.mem.eql(u8, n.name, "xml")) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 3. removeComments
// ============================================================================

pub struct RemoveCommentsParams {
    pub preserve_bang: bool = true,
    pub preserve_patterns: []const []const u8 = &.{},
}

pub fn runRemoveComments(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveCommentsParams): void! {
    const nodes = try doc.collectAllNodes(alloc, doc.root_id);
    defer { unsafe { alloc.free(nodes); } }

    let i: usize = 0;
    while (i < nodes.len) : (i += 1) {
        const nid = nodes[i];
        if (!doc.isAttached(nid)) continue;
        const n = doc.getNode(nid);
        if (n.kind != .Comment) continue;

        if (params.preserve_bang && n.value.len > 0 && n.value[0] == '!') {
            continue;
        }
        let preserved = false;
        let pi: usize = 0;
        while (pi < params.preserve_patterns.len) : (pi += 1) {
            if (std.mem.indexOf(u8, n.value, params.preserve_patterns[pi]) != null) {
                preserved = true;
                break;
            }
        }
        if (!preserved) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 4. removeMetadata
// ============================================================================

pub fn runRemoveMetadata(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (std.mem.eql(u8, doc.getNode(nid).name, "metadata")) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 5. removeTitle
// ============================================================================

pub fn runRemoveTitle(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (std.mem.eql(u8, doc.getNode(nid).name, "title")) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 6. removeDesc
// ============================================================================

pub struct RemoveDescParams {
    pub remove_any: bool = false,
}

fn isStandardEditorDesc(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "Created with ") ||
        std.mem.startsWith(u8, text, "Created by ") ||
        std.mem.startsWith(u8, text, "Generated by ");
}

pub fn runRemoveDesc(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveDescParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (!std.mem.eql(u8, doc.getNode(nid).name, "desc")) continue;

        if (params.remove_any) {
            * = doc.removeNode(nid);
            continue;
        }
        const txt = try doc.getTextContent(alloc, nid);
        defer { unsafe { alloc.free(txt); } }
        if (txt.len == 0 || isStandardEditorDesc(txt)) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 7. removeUselessDefs
// ============================================================================

fn subtreeHasId(doc: *const XastDoc, node_id: usize): bool {
    const node = doc.getNode(node_id);
    if (node.kind == .Element && node.hasAttr("id")) return true;
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        if (subtreeHasId(doc, node.children.items[i])) return true;
    }
    return false;
}

pub fn runRemoveUselessDefs(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);

        const is_defs = std.mem.eql(u8, node.name, "defs");
        const is_non_rend = isNonRenderingElem(node.name);
        if (!is_defs && !is_non_rend) continue;
        if (node.hasAttr("id")) continue;

        if (is_defs) {
            // Collect only useful children (those with id or <style>)
            let kept = ManagedVec<usize>.init(alloc);

            let ci: usize = 0;
            while (ci < node.children.items.len) : (ci += 1) {
                const cid = node.children.items[ci];
                const child = doc.getNode(cid);
                if (child.kind == .Element &&
                    (std.mem.eql(u8, child.name, "style") || subtreeHasId(doc, cid)))
                {
                    try kept.push(cid);
                }
            }

            if (kept.items.len == 0) {
                * = doc.removeNode(nid);
            } else {
                const mnode = doc.getNodeMut(nid);
                mnode.children.clearRetainingCapacity();
                let k: usize = 0;
                while (k < kept.items.len) : (k += 1) {
                    try doc.appendChild(nid, kept.items[k]);
                }
            }
        } else if (is_non_rend && !subtreeHasId(doc, nid)) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 8. removeEditorsNSData
// ============================================================================

pub struct RemoveEditorsNSDataParams {
    pub additional_namespaces: []const []const u8 = &.{},
}

fn isEditorNsUri(uri: []const u8, extra: []const []const u8): bool {
    if (isEditorNamespace(uri)) return true;
    let i: usize = 0;
    while (i < extra.len) : (i += 1) {
        if (std.mem.eql(u8, extra[i], uri)) return true;
    }
    return false;
}

pub fn runRemoveEditorsNSData(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveEditorsNSDataParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    // 1. Collect prefixes bound to editor namespaces on <svg> (or any element)
    let prefixes = ManagedVec<[]const u8>.init(alloc);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (std.mem.startsWith(u8, attr.name, "xmlns:") &&
                isEditorNsUri(attr.value, params.additional_namespaces))
            {
                const pref = attr.name[6..];
                try prefixes.push(pref);
                * = doc.removeAttr(nid, attr.name);
            } else {
                ai += 1;
            }
        }
    }

    if (prefixes.items.len == 0) return;

    // 2. Remove elements and attributes with editor namespace prefixes
    i = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const name = doc.getNode(nid).name;

        if (colon := std.mem.indexOfScalar(u8, name, ':')) {
            const pref = name[0..colon];
            let matched = false;
            let pi: usize = 0;
            while (pi < prefixes.items.len) : (pi += 1) {
                if (std.mem.eql(u8, prefixes.items[pi], pref)) {
                    matched = true;
                    break;
                }
            }
            if (matched) {
                * = doc.removeNode(nid);
                continue;
            }
        }

        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const attr = doc.getNode(nid).attrs.items[ai];
            let remove_it = false;
            if (colon := std.mem.indexOfScalar(u8, attr.name, ':')) {
                const pref = attr.name[0..colon];
                let pi: usize = 0;
                while (pi < prefixes.items.len) : (pi += 1) {
                    if (std.mem.eql(u8, prefixes.items[pi], pref)) {
                        remove_it = true;
                        break;
                    }
                }
            }
            if (remove_it) {
                * = doc.removeAttr(nid, attr.name);
            } else {
                ai += 1;
            }
        }
    }
}

// ============================================================================
// 9. removeEmptyAttrs
// ============================================================================

pub fn runRemoveEmptyAttrs(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (attr.value.len == 0) {
                * = doc.removeAttr(nid, attr.name);
            } else {
                ai += 1;
            }
        }
    }
}

// ============================================================================
// 10. removeHiddenElems
// ============================================================================

pub struct RemoveHiddenElemsParams {
    pub is_hidden: bool = true,
    pub display_none: bool = true,
    pub opacity_zero: bool = true,
    pub circle_r_zero: bool = true,
    pub ellipse_rx_zero: bool = true,
    pub ellipse_ry_zero: bool = true,
    pub rect_width_zero: bool = true,
    pub rect_height_zero: bool = true,
    pub pattern_width_zero: bool = true,
    pub pattern_height_zero: bool = true,
    pub image_width_zero: bool = true,
    pub image_height_zero: bool = true,
    pub path_empty_d: bool = true,
    pub polyline_empty_points: bool = true,
    pub polygon_empty_points: bool = true,
}

fn isAttrZero(val_opt: ([]const u8)?): bool {
    const val = val_opt orelse return false;
    if (std.mem.eql(u8, val, "0") || std.mem.eql(u8, val, "0px") || std.mem.eql(u8, val, "0.0")) {
        return true;
    }
    const num = std.fmt.parseFloat(f64, val) catch return false;
    return num == 0.0;
}

pub fn runRemoveHiddenElems(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveHiddenElemsParams): void! {
    let sheet = try collectStylesheet(alloc, doc);
    defer sheet.deinit(alloc);

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (std.mem.eql(u8, node.name, "svg") || std.mem.eql(u8, node.name, "defs")) continue;
        // Preserve elements with an id that may be referenced elsewhere
        if (node.hasAttr("id")) continue;

        let cs = try computeStyle(alloc, doc, &sheet, nid);
        defer cs.deinit(alloc);

        let remove = false;

        if (params.display_none) {
            if (dp := cs.get("display")) {
                if (!dp.dynamic && std.mem.eql(u8, dp.value, "none")) {
                    remove = true;
                }
            }
        }
        if (!remove && params.opacity_zero) {
            if (op := cs.get("opacity")) {
                if (!op.dynamic && isAttrZero(op.value)) {
                    remove = true;
                }
            }
        }
        if (!remove && params.is_hidden) {
            if (vis := cs.get("visibility")) {
                if (!vis.dynamic && std.mem.eql(u8, vis.value, "hidden") && node.children.items.len == 0) {
                    remove = true;
                }
            }
        }
        if (!remove && std.mem.eql(u8, node.name, "circle") && params.circle_r_zero) {
            if (node.children.items.len == 0 && isAttrZero(node.getAttr("r"))) remove = true;
        }
        if (!remove && std.mem.eql(u8, node.name, "ellipse")) {
            if (node.children.items.len == 0) {
                if (params.ellipse_rx_zero && isAttrZero(node.getAttr("rx"))) remove = true;
                if (params.ellipse_ry_zero && isAttrZero(node.getAttr("ry"))) remove = true;
            }
        }
        if (!remove && std.mem.eql(u8, node.name, "rect")) {
            if (node.children.items.len == 0) {
                if (params.rect_width_zero && isAttrZero(node.getAttr("width"))) remove = true;
                if (params.rect_height_zero && isAttrZero(node.getAttr("height"))) remove = true;
            }
        }
        if (!remove && std.mem.eql(u8, node.name, "pattern")) {
            if (params.pattern_width_zero && isAttrZero(node.getAttr("width"))) remove = true;
            if (params.pattern_height_zero && isAttrZero(node.getAttr("height"))) remove = true;
        }
        if (!remove && std.mem.eql(u8, node.name, "image")) {
            if (params.image_width_zero && isAttrZero(node.getAttr("width"))) remove = true;
            if (params.image_height_zero && isAttrZero(node.getAttr("height"))) remove = true;
        }
        if (!remove && std.mem.eql(u8, node.name, "path") && params.path_empty_d) {
            if (d := node.getAttr("d")) {
                if (d.len == 0) remove = true;
            } else {
                remove = true;
            }
        }
        if (!remove && std.mem.eql(u8, node.name, "polyline") && params.polyline_empty_points) {
            if (p := node.getAttr("points")) {
                if (p.len == 0) remove = true;
            } else {
                remove = true;
            }
        }
        if (!remove && std.mem.eql(u8, node.name, "polygon") && params.polygon_empty_points) {
            if (p := node.getAttr("points")) {
                if (p.len == 0) remove = true;
            } else {
                remove = true;
            }
        }

        if (remove) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 11. removeEmptyText
// ============================================================================

pub struct RemoveEmptyTextParams {
    pub text: bool = true,
    pub tspan: bool = true,
    pub tref: bool = true,
}

pub fn runRemoveEmptyText(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveEmptyTextParams): void! {
    const elems = try doc.collectElementsPostOrder(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);

        if (params.text && std.mem.eql(u8, node.name, "text") && node.children.items.len == 0) {
            * = doc.removeNode(nid);
        } else if (params.tspan && std.mem.eql(u8, node.name, "tspan") && node.children.items.len == 0) {
            * = doc.removeNode(nid);
        } else if (params.tref && std.mem.eql(u8, node.name, "tref") &&
            !node.hasAttr("xlink:href") && !node.hasAttr("href"))
        {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 12. removeEmptyContainers
// ============================================================================

pub fn runRemoveEmptyContainers(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElementsPostOrder(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);

        if (std.mem.eql(u8, node.name, "svg") || !isContainerElem(node.name)) continue;
        if (node.children.items.len > 0) continue;
        if (std.mem.eql(u8, node.name, "pattern") && node.attrs.items.len > 0) continue;
        if (std.mem.eql(u8, node.name, "mask") && node.hasAttr("id")) continue;
        if (std.mem.eql(u8, node.name, "g") && node.hasAttr("filter")) continue;

        const parent_id = node.parent;
        if (parent_id != NO_NODE && std.mem.eql(u8, doc.getNode(parent_id).name, "switch")) {
            continue;
        }
        * = doc.removeNode(nid);
    }
}

// ============================================================================
// 13. removeViewBox
// ============================================================================

pub fn runRemoveViewBox(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "svg") &&
            !std.mem.eql(u8, node.name, "pattern") &&
            !std.mem.eql(u8, node.name, "symbol"))
        {
            continue;
        }
        // Skip nested <svg>
        if (std.mem.eql(u8, node.name, "svg") && doc.isDescendantOf(nid, "svg")) continue;

        const vb = node.getAttr("viewBox") orelse continue;
        const w = node.getAttr("width") orelse continue;
        const h = node.getAttr("height") orelse continue;

        // Parse 4 numbers from viewBox
        let nums: [4]f64 = [ 0.0, 0.0, 0.0, 0.0 ];
        let n_idx: usize = 0;
        let p: usize = 0;
        while (p < vb.len && n_idx < 4) {
            while (p < vb.len && (isSpace(vb[p]) || vb[p] == ',')) : (p += 1) {}
            const s = p;
            while (p < vb.len && !isSpace(vb[p]) && vb[p] != ',') : (p += 1) {}
            if (p > s) {
                nums[n_idx] = std.fmt.parseFloat(f64, vb[s..p]) catch break;
                n_idx += 1;
            }
        }
        if (n_idx != 4) continue;

        const w_num = std.fmt.parseFloat(f64, w) catch continue;
        const h_num = std.fmt.parseFloat(f64, h) catch continue;

        if (nums[0] == 0.0 && nums[1] == 0.0 && nums[2] == w_num && nums[3] == h_num) {
            * = doc.removeAttr(nid, "viewBox");
        }
    }
}

// ============================================================================
// 14. removeUnusedNS
// ============================================================================

pub fn runRemoveUnusedNS(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const svg_id = doc.findFirstElement("svg") orelse return;
    const elems = try doc.collectElements(alloc, svg_id);
    defer { unsafe { alloc.free(elems); } }

    // Collect all xmlns:<prefix> declarations on <svg>
    let declared = ManagedVec<[]const u8>.init(alloc);

    const svg_node = doc.getNode(svg_id);
    let ai: usize = 0;
    while (ai < svg_node.attrs.items.len) : (ai += 1) {
        const aname = svg_node.attrs.items[ai].name;
        if (std.mem.startsWith(u8, aname, "xmlns:") && aname.len > 6) {
            try declared.push(aname[6..]);
        }
    }
    if (declared.items.len == 0) return;

    let used = try unsafe { alloc.alloc(bool, declared.items.len) };
    defer { unsafe { alloc.free(used); } }
    let u: usize = 0;
    while (u < used.len) : (u += 1) used[u] = false;

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (colon := std.mem.indexOfScalar(u8, node.name, ':')) {
            const pref = node.name[0..colon];
            let k: usize = 0;
            while (k < declared.items.len) : (k += 1) {
                if (std.mem.eql(u8, declared.items[k], pref)) used[k] = true;
            }
        }
        let j: usize = 0;
        while (j < node.attrs.items.len) : (j += 1) {
            const aname = node.attrs.items[j].name;
            if (std.mem.startsWith(u8, aname, "xmlns:")) continue;
            if (colon := std.mem.indexOfScalar(u8, aname, ':')) {
                const pref = aname[0..colon];
                let k: usize = 0;
                while (k < declared.items.len) : (k += 1) {
                    if (std.mem.eql(u8, declared.items[k], pref)) used[k] = true;
                }
            }
        }
    }

    let k: usize = 0;
    while (k < declared.items.len) : (k += 1) {
        if (!used[k]) {
            let buf: [128]u8 = undefined;
            const full_attr = std.fmt.bufPrint(&buf, "xmlns:{s}", .{ declared.items[k] }) catch continue;
            * = doc.removeAttr(svg_id, full_attr);
        }
    }
}

// ============================================================================
// 15. removeXMLNS
// ============================================================================

pub fn runRemoveXMLNS(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (std.mem.eql(u8, doc.getNode(nid).name, "svg")) {
            * = doc.removeAttr(nid, "xmlns");
        }
    }
}

// ============================================================================
// 16. removeUnknownsAndDefaults
// ============================================================================

pub struct RemoveUnknownsAndDefaultsParams {
    pub unknown_content: bool = true,
    pub unknown_attrs: bool = true,
    pub default_attrs: bool = true,
    pub default_markup_declarations: bool = true,
    pub useless_overrides: bool = true,
    pub keep_data_attrs: bool = true,
    pub keep_aria_attrs: bool = true,
    pub keep_role_attr: bool = false,
}

pub fn runRemoveUnknownsAndDefaults(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: RemoveUnknownsAndDefaultsParams,
): void! {
    let sheet = try collectStylesheet(alloc, doc);
    defer sheet.deinit(alloc);

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        // Skip namespaced elements and foreignObject subtrees
        if (std.mem.indexOfScalar(u8, node.name, ':') != null) continue;
        if (doc.isDescendantOf(nid, "foreignObject")) continue;

        // Check unknown content relative to parent
        if (params.unknown_content && node.parent != NO_NODE) {
            const pnode = doc.getNode(node.parent);
            if (pnode.kind == .Element && isKnownElem(pnode.name)) {
                if (!isElemAllowedChild(pnode.name, node.name)) {
                    * = doc.removeNode(nid);
                    continue;
                }
            }
        }

        if (!isKnownElem(node.name)) continue;

        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const attr = doc.getNode(nid).attrs.items[ai];
            const aname = attr.name;
            const aval = attr.value;

            // Keep xmlns, xml:*, data-*, aria-*
            if (std.mem.eql(u8, aname, "xmlns") || std.mem.startsWith(u8, aname, "xmlns:") ||
                std.mem.startsWith(u8, aname, "xml:"))
            {
                ai += 1;
                continue;
            }
            if (params.keep_data_attrs && std.mem.startsWith(u8, aname, "data-")) {
                ai += 1;
                continue;
            }
            if (params.keep_aria_attrs && std.mem.startsWith(u8, aname, "aria-")) {
                ai += 1;
                continue;
            }
            if (std.mem.eql(u8, aname, "role") && params.keep_role_attr) {
                ai += 1;
                continue;
            }
            if (std.mem.indexOfScalar(u8, aname, ':') != null) {
                ai += 1;
                continue;
            }

            // Unknown attribute check
            if (params.unknown_attrs && !isElemAllowedAttr(node.name, aname)) {
                * = doc.removeAttr(nid, aname);
                continue;
            }

            // Default attribute value check
            if (params.default_attrs && !doc.hasAttr(nid, "id")) {
                if (def_val := getDefaultAttrValue(node.name, aname)) {
                    if (std.mem.eql(u8, aval, def_val)) {
                        // Safe to remove if not overridden by an ancestor inheritable attr
                        let inherited_diff = false;
                        if (isInheritableAttr(aname) && node.parent != NO_NODE &&
                            doc.getNode(node.parent).kind == .Element)
                        {
                            let pcs = try computeStyle(alloc, doc, &sheet, node.parent);
                            defer pcs.deinit(alloc);
                            if (pprop := pcs.get(aname)) {
                                if (!std.mem.eql(u8, pprop.value, def_val)) {
                                    inherited_diff = true;
                                }
                            }
                        }
                        if (!inherited_diff) {
                            * = doc.removeAttr(nid, aname);
                            continue;
                        }
                    }
                }
            }

            // Useless override of inherited parent attribute
            if (params.useless_overrides && isInheritableAttr(aname) &&
                !std.mem.eql(u8, aname, "transform") &&
                node.parent != NO_NODE && doc.getNode(node.parent).kind == .Element)
            {
                let pcs = try computeStyle(alloc, doc, &sheet, node.parent);
                defer pcs.deinit(alloc);
                if (pprop := pcs.get(aname)) {
                    if (!pprop.dynamic && std.mem.eql(u8, pprop.value, aval)) {
                        * = doc.removeAttr(nid, aname);
                        continue;
                    }
                }
            }

            ai += 1;
        }
    }
}

// ============================================================================
// 17. removeNonInheritableGroupAttrs
// ============================================================================

pub fn runRemoveNonInheritableGroupAttrs(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (!std.mem.eql(u8, doc.getNode(nid).name, "g")) continue;

        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const aname = doc.getNode(nid).attrs.items[ai].name;
            if (!isInheritableAttr(aname) && !isPresentationNonInheritableGroupAttr(aname) &&
                std.mem.indexOfScalar(u8, aname, ':') == null &&
                !std.mem.eql(u8, aname, "id") && !std.mem.eql(u8, aname, "class") &&
                !std.mem.eql(u8, aname, "style") && !std.mem.eql(u8, aname, "transform") &&
                !std.mem.startsWith(u8, aname, "data-") && !std.mem.startsWith(u8, aname, "aria-"))
            {
                if (isElemAllowedAttr("path", aname) && !isElemAllowedAttr("g", aname)) {
                    * = doc.removeAttr(nid, aname);
                    continue;
                }
            }
            ai += 1;
        }
    }
}

// ============================================================================
// 18. removeUselessStrokeAndFill
// ============================================================================

pub struct RemoveUselessStrokeAndFillParams {
    pub stroke: bool = true,
    pub fill: bool = true,
    pub remove_none: bool = false,
}

pub fn runRemoveUselessStrokeAndFill(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: RemoveUselessStrokeAndFillParams,
): void! {
    if (doc.hasElementNamed("style") || doc.hasElementNamed("script")) return;

    let sheet = try collectStylesheet(alloc, doc);
    defer sheet.deinit(alloc);

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (node.hasAttr("id")) continue;

        let cs = try computeStyle(alloc, doc, &sheet, nid);
        defer cs.deinit(alloc);

        const stroke_prop = cs.get("stroke");
        const stroke_opacity = cs.get("stroke-opacity");
        const stroke_width = cs.get("stroke-width");
        const fill_prop = cs.get("fill");
        const fill_opacity = cs.get("fill-opacity");

        let no_stroke = false;
        if (sp := stroke_prop) {
            if (std.mem.eql(u8, sp.value, "none")) no_stroke = true;
        } else {
            no_stroke = true;
        }
        if (so := stroke_opacity) {
            if (isAttrZero(so.value)) no_stroke = true;
        }
        if (sw := stroke_width) {
            if (isAttrZero(sw.value)) no_stroke = true;
        }

        if (params.stroke && no_stroke) {
            let ai: usize = 0;
            while (ai < doc.getNode(nid).attrs.items.len) {
                const aname = doc.getNode(nid).attrs.items[ai].name;
                if (std.mem.startsWith(u8, aname, "stroke-")) {
                    * = doc.removeAttr(nid, aname);
                } else if (std.mem.eql(u8, aname, "stroke")) {
                    // Only remove stroke="none" if parent didn't set a visible stroke
                    let parent_has_stroke = false;
                    if (node.parent != NO_NODE && doc.getNode(node.parent).kind == .Element) {
                        let pcs = try computeStyle(alloc, doc, &sheet, node.parent);
                        defer pcs.deinit(alloc);
                        if (ps := pcs.get("stroke")) {
                            if (!std.mem.eql(u8, ps.value, "none")) parent_has_stroke = true;
                        }
                    }
                    if (!parent_has_stroke) {
                        * = doc.removeAttr(nid, "stroke");
                    } else {
                        ai += 1;
                    }
                } else {
                    ai += 1;
                }
            }
        }

        let no_fill = false;
        if (fp := fill_prop) {
            if (std.mem.eql(u8, fp.value, "none")) no_fill = true;
        }
        if (fo := fill_opacity) {
            if (isAttrZero(fo.value)) no_fill = true;
        }

        if (params.fill && no_fill) {
            * = doc.removeAttr(nid, "fill-opacity");
            * = doc.removeAttr(nid, "fill-rule");
        }

        if (params.remove_none && no_stroke && no_fill && node.children.items.len == 0) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 19. removeDimensions
// ============================================================================

pub fn runRemoveDimensions(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "svg")) continue;

        if (node.hasAttr("viewBox")) {
            * = doc.removeAttr(nid, "width");
            * = doc.removeAttr(nid, "height");
        } else {
            const w_opt = node.getAttr("width");
            const h_opt = node.getAttr("height");
            if (w := w_opt) {
                if (h := h_opt) {
                    const wn = std.fmt.parseFloat(f64, w) catch continue;
                    const hn = std.fmt.parseFloat(f64, h) catch continue;
                    if (wn > 0.0 && hn > 0.0) {
                        const vb = try std.fmt.allocPrint(alloc, "0 0 {s} {s}", .{ w, h });
                        defer { unsafe { alloc.free(vb); } }
                        try doc.setAttr(nid, "viewBox", vb);
                        * = doc.removeAttr(nid, "width");
                        * = doc.removeAttr(nid, "height");
                    }
                }
            }
        }
    }
}

// ============================================================================
// 20. removeAttrs
// ============================================================================

pub struct RemoveAttrsParams {
    pub attrs: []const []const u8 = &.{},
    pub elem_separator: u8 = ':',
    pub preserve_current_color: bool = false,
}

fn matchSimplePattern(pat: []const u8, val: []const u8): bool {
    if (std.mem.eql(u8, pat, "*") || std.mem.eql(u8, pat, ".*")) return true;
    return std.mem.eql(u8, pat, val);
}

pub fn runRemoveAttrs(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveAttrsParams): void! {
    if (params.attrs.len == 0) return;

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const ename = doc.getNode(nid).name;

        let pi: usize = 0;
        while (pi < params.attrs.len) : (pi += 1) {
            const spec = params.attrs[pi];
            // Parse elem:attr:val or attr
            let elem_pat: []const u8 = "*";
            let attr_pat: []const u8 = spec;
            let val_pat: []const u8 = "*";

            if (c1 := std.mem.indexOfScalar(u8, spec, params.elem_separator)) {
                elem_pat = spec[0..c1];
                const rest = spec[c1 + 1 ..];
                if (c2 := std.mem.indexOfScalar(u8, rest, params.elem_separator)) {
                    attr_pat = rest[0..c2];
                    val_pat = rest[c2 + 1 ..];
                } else {
                    attr_pat = rest;
                }
            }

            if (!matchSimplePattern(elem_pat, ename)) continue;

            let ai: usize = 0;
            while (ai < doc.getNode(nid).attrs.items.len) {
                const attr = doc.getNode(nid).attrs.items[ai];
                if (params.preserve_current_color &&
                    (std.mem.eql(u8, attr.name, "fill") || std.mem.eql(u8, attr.name, "stroke")) &&
                    eqIgnoreCase(attr.value, "currentColor"))
                {
                    ai += 1;
                    continue;
                }
                if (matchSimplePattern(attr_pat, attr.name) && matchSimplePattern(val_pat, attr.value)) {
                    * = doc.removeAttr(nid, attr.name);
                } else {
                    ai += 1;
                }
            }
        }
    }
}

// ============================================================================
// 21. removeAttributesBySelector
// ============================================================================

pub struct SelectorAttrRule {
    pub selector: []const u8,
    pub attributes: []const []const u8,
}

pub struct RemoveAttributesBySelectorParams {
    pub rules: []const SelectorAttrRule = &.{},
}

pub fn runRemoveAttributesBySelector(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: RemoveAttributesBySelectorParams,
): void! {
    let ri: usize = 0;
    while (ri < params.rules.len) : (ri += 1) {
        const rule = params.rules[ri];
        const matched = try querySelectorAll(alloc, doc, doc.root_id, rule.selector);
        defer { unsafe { alloc.free(matched); } }

        let mi: usize = 0;
        while (mi < matched.len) : (mi += 1) {
            const nid = matched[mi];
            let ai: usize = 0;
            while (ai < rule.attributes.len) : (ai += 1) {
                * = doc.removeAttr(nid, rule.attributes[ai]);
            }
        }
    }
}

// ============================================================================
// 22. removeElementsByAttr
// ============================================================================

pub struct RemoveElementsByAttrParams {
    pub ids: []const []const u8 = &.{},
    pub classes: []const []const u8 = &.{},
}

pub fn runRemoveElementsByAttr(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: RemoveElementsByAttrParams,
): void! {
    if (params.ids.len == 0 && params.classes.len == 0) return;

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        let remove = false;

        if (id_val := node.getAttr("id")) {
            let k: usize = 0;
            while (k < params.ids.len) : (k += 1) {
                if (std.mem.eql(u8, id_val, params.ids[k])) {
                    remove = true;
                    break;
                }
            }
        }
        if (!remove) {
            if (cls_val := node.getAttr("class")) {
                let k: usize = 0;
                while (k < params.classes.len) : (k += 1) {
                    const target = params.classes[k];
                    let p: usize = 0;
                    while (p < cls_val.len) {
                        while (p < cls_val.len && isSpace(cls_val[p])) : (p += 1) {}
                        const s = p;
                        while (p < cls_val.len && !isSpace(cls_val[p])) : (p += 1) {}
                        if (p > s && std.mem.eql(u8, cls_val[s..p], target)) {
                            remove = true;
                            break;
                        }
                    }
                    if (remove) break;
                }
            }
        }
        if (remove) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 23. removeOffCanvasPaths
// ============================================================================

pub fn runRemoveOffCanvasPaths(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const svg_id = doc.findFirstElement("svg") orelse return;
    const svg = doc.getNode(svg_id);

    // Determine canvas bounding box from viewBox or width/height
    let canvas = BBox.empty();
    if (vb := svg.getAttr("viewBox")) {
        let nums: [4]f64 = [ 0.0, 0.0, 0.0, 0.0 ];
        let n_idx: usize = 0;
        let p: usize = 0;
        while (p < vb.len && n_idx < 4) {
            while (p < vb.len && (isSpace(vb[p]) || vb[p] == ',')) : (p += 1) {}
            const s = p;
            while (p < vb.len && !isSpace(vb[p]) && vb[p] != ',') : (p += 1) {}
            if (p > s) {
                nums[n_idx] = std.fmt.parseFloat(f64, vb[s..p]) catch break;
                n_idx += 1;
            }
        }
        if (n_idx == 4) {
            canvas.addPoint(nums[0], nums[1]);
            canvas.addPoint(nums[0] + nums[2], nums[1] + nums[3]);
        }
    } else if (w := svg.getAttr("width")) {
        if (h := svg.getAttr("height")) {
            const wn = std.fmt.parseFloat(f64, w) catch 0.0;
            const hn = std.fmt.parseFloat(f64, h) catch 0.0;
            if (wn > 0.0 && hn > 0.0) {
                canvas.addPoint(0.0, 0.0);
                canvas.addPoint(wn, hn);
            }
        }
    }
    if (!canvas.valid) return;

    const elems = try doc.collectElements(alloc, svg_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "path")) continue;
        if (node.hasAttr("transform") || doc.isDescendantOf(nid, "defs")) continue;
        const d_val = node.getAttr("d") orelse continue;

        let parsed = try parsePathData(alloc, d_val);
        defer parsed.deinit(alloc);
        if (parsed.len() == 0) continue;

        const bbox = try computePathBBox(alloc, parsed.items.items);
        if (bbox.valid && !bboxesIntersect(canvas, bbox)) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 24. removeRasterImages
// ============================================================================

fn isRasterHref(href: []const u8): bool {
    return std.mem.indexOf(u8, href, "data:image/jpeg") != null ||
        std.mem.indexOf(u8, href, "data:image/jpg") != null ||
        std.mem.indexOf(u8, href, "data:image/png") != null ||
        std.mem.indexOf(u8, href, "data:image/gif") != null ||
        std.mem.endsWith(u8, href, ".jpg") ||
        std.mem.endsWith(u8, href, ".jpeg") ||
        std.mem.endsWith(u8, href, ".png") ||
        std.mem.endsWith(u8, href, ".gif");
}

pub fn runRemoveRasterImages(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "image")) continue;

        const href = node.getAttr("xlink:href") orelse node.getAttr("href") orelse continue;
        if (isRasterHref(href)) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 25. removeScripts (and deprecated alias removeScriptElement)
// ============================================================================

pub fn runRemoveScripts(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);

        if (std.mem.eql(u8, node.name, "script")) {
            * = doc.removeNode(nid);
            continue;
        }

        // Remove all event handler attributes (onclick, onload, etc.)
        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (isEventAttr(attr.name)) {
                * = doc.removeAttr(nid, attr.name);
            } else if ((std.mem.eql(u8, attr.name, "href") || std.mem.eql(u8, attr.name, "xlink:href")) &&
                std.mem.startsWith(u8, attr.value, "javascript:"))
            {
                * = doc.removeAttr(nid, attr.name);
            } else {
                ai += 1;
            }
        }
    }
}

pub fn runRemoveScriptElement(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    try runRemoveScripts(alloc, doc);
}

// ============================================================================
// 26. removeStyleElement
// ============================================================================

pub fn runRemoveStyleElement(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (std.mem.eql(u8, doc.getNode(nid).name, "style")) {
            * = doc.removeNode(nid);
        }
    }
}

// ============================================================================
// 27. removeXlink
// ============================================================================

pub struct RemoveXlinkParams {
    pub include_legacy: bool = false,
}

pub fn runRemoveXlink(alloc: std.mem.Allocator, doc: *XastDoc, params: RemoveXlinkParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    const legacy_elems_arr: [6][]const u8 = [ "cursor", "feImage", "filter", "font-face-uri", "glyphRef", "tref" ];
    const legacy_elems: []const []const u8 = &legacy_elems_arr;

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;

        // Remove xmlns:xlink declaration
        if (ns := doc.getAttr(nid, "xmlns:xlink")) {
            if (std.mem.eql(u8, ns, "http://www.w3.org/1999/xlink")) {
                * = doc.removeAttr(nid, "xmlns:xlink");
            }
        }

        // Convert xlink:href -> href
        if (xh := doc.getAttr(nid, "xlink:href")) {
            const ename = doc.getNode(nid).name;
            let is_legacy = false;
            let li: usize = 0;
            while (li < legacy_elems.len) : (li += 1) {
                if (std.mem.eql(u8, ename, legacy_elems[li])) {
                    is_legacy = true;
                    break;
                }
            }
            if (!is_legacy || params.include_legacy) {
                const copy = try unsafe { alloc.dupe(u8, xh) };
                defer { unsafe { alloc.free(copy); } }
                if (!doc.hasAttr(nid, "href")) {
                    try doc.setAttr(nid, "href", copy);
                }
                * = doc.removeAttr(nid, "xlink:href");
            }
        }

        // Convert xlink:show -> target on <a>
        if (xshow := doc.getAttr(nid, "xlink:show")) {
            const is_a = std.mem.eql(u8, doc.getNode(nid).name, "a");
            if (is_a && !doc.hasAttr(nid, "target")) {
                if (std.mem.eql(u8, xshow, "new")) {
                    try doc.setAttr(nid, "target", "_blank");
                } else if (std.mem.eql(u8, xshow, "replace")) {
                    try doc.setAttr(nid, "target", "_self");
                }
            }
            * = doc.removeAttr(nid, "xlink:show");
        }

        // Remove xlink:title, xlink:type, xlink:role, xlink:arcrole, xlink:actuate
        * = doc.removeAttr(nid, "xlink:title");
        * = doc.removeAttr(nid, "xlink:type");
        * = doc.removeAttr(nid, "xlink:role");
        * = doc.removeAttr(nid, "xlink:arcrole");
        * = doc.removeAttr(nid, "xlink:actuate");
    }
}

// ============================================================================
// 28. removeDeprecatedAttrs
// ============================================================================

pub struct RemoveDeprecatedAttrsParams {
    pub remove_unsafe: bool = false,
}

pub fn runRemoveDeprecatedAttrs(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: RemoveDeprecatedAttrsParams,
): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const ename = doc.getNode(nid).name;

        let ai: usize = 0;
        while (ai < doc.getNode(nid).attrs.items.len) {
            const aname = doc.getNode(nid).attrs.items[ai].name;
            if (isAttrDeprecated(ename, aname, params.remove_unsafe)) {
                * = doc.removeAttr(nid, aname);
            } else {
                ai += 1;
            }
        }
    }
}
