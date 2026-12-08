// SVGO Conversion, Modification, Preset-Default & Builtin Plugin Registry
// Ported from svgo@4.1.0 plugins/convert*.js, move*.js, add*.js, prefixIds.js,
// preset-default.js & lib/builtin.js

const std = @import("std");
import { isSpace, eqIgnoreCase } from "cap:ascii";
import { XastDoc, XastAttr, NO_NODE } from "./xast.cp";
import {
    PathItem,
    PathData,
    StringifyPathOptions,
    stringifyPathData,
    formatCompactFloat,
} from "./path_parser.cp";
import { ConvertPathDataParams, runConvertPathData } from "./path_optimizer.cp";
import { ConvertTransformParams, runConvertTransform, runApplyTransforms } from "./transforms.cp";
import {
    ConvertColorsParams,
    CleanupNumericParams,
    CleanupListParams,
    InlineStylesParams,
    runMinifyStyles,
    runInlineStyles,
    runConvertStyleToAttrs,
    runConvertColors,
} from "./style.cp";
import {
    CleanupAttrsParams,
    CleanupIdsParams,
    MergePathsParams,
    SortAttrsParams,
    runCleanupAttrs,
    runCleanupEnableBackground,
    runCleanupIds,
    runCleanupNumericValues,
    runCleanupListOfValues,
    runCollapseGroups,
    runMergePaths,
    runMergeStyles,
    runSortAttrs,
    runSortDefsChildren,
    runReusePaths,
} from "./plugins_cleanup.cp";
import {
    RemoveCommentsParams,
    RemoveDescParams,
    RemoveEditorsNSDataParams,
    RemoveHiddenElemsParams,
    RemoveEmptyTextParams,
    RemoveUnknownsAndDefaultsParams,
    RemoveUselessStrokeAndFillParams,
    RemoveAttrsParams,
    RemoveAttributesBySelectorParams,
    RemoveElementsByAttrParams,
    RemoveXlinkParams,
    RemoveDeprecatedAttrsParams,
    runRemoveDoctype,
    runRemoveXMLProcInst,
    runRemoveComments,
    runRemoveMetadata,
    runRemoveTitle,
    runRemoveDesc,
    runRemoveUselessDefs,
    runRemoveEditorsNSData,
    runRemoveEmptyAttrs,
    runRemoveHiddenElems,
    runRemoveEmptyText,
    runRemoveEmptyContainers,
    runRemoveViewBox,
    runRemoveUnusedNS,
    runRemoveXMLNS,
    runRemoveUnknownsAndDefaults,
    runRemoveNonInheritableGroupAttrs,
    runRemoveUselessStrokeAndFill,
    runRemoveDimensions,
    runRemoveAttrs,
    runRemoveAttributesBySelector,
    runRemoveElementsByAttr,
    runRemoveOffCanvasPaths,
    runRemoveRasterImages,
    runRemoveScripts,
    runRemoveStyleElement,
    runRemoveXlink,
    runRemoveDeprecatedAttrs,
} from "./plugins_remove.cp";
import { isInheritableAttr, isReferencesProp } from "./collections_attrs.cp";
import { isPathElem, isShapeElem } from "./collections_elems.cp";

// ============================================================================
// 1. convertShapeToPath
// ============================================================================

pub struct ConvertShapeToPathParams {
    pub convert_arcs: bool = false,
    pub float_precision: i32 = 3,
}

fn parseAttrFloat(doc: *const XastDoc, nid: usize, name: []const u8, default_val: f64): f64? {
    const val = doc.getAttr(nid, name) orelse return default_val;
    // Skip values with non-numeric units like "%" or "em"
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) {
            return null;
        }
    }
    return std.fmt.parseFloat(f64, val) catch return null;
}

pub fn runConvertShapeToPath(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: ConvertShapeToPathParams,
): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer alloc.free(elems);

    const str_opts = StringifyPathOptions{ float_precision: params.float_precision };

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const name = doc.getNode(nid).name;

        if (std.mem.eql(u8, name, "rect")) {
            if (doc.hasAttr(nid, "rx") || doc.hasAttr(nid, "ry")) continue;
            const x = parseAttrFloat(doc, nid, "x", 0.0) orelse continue;
            const y = parseAttrFloat(doc, nid, "y", 0.0) orelse continue;
            const w = parseAttrFloat(doc, nid, "width", 0.0) orelse continue;
            const h = parseAttrFloat(doc, nid, "height", 0.0) orelse continue;
            if (!doc.hasAttr(nid, "width") || !doc.hasAttr(nid, "height")) continue;

            let p = PathData.init();
            defer p.deinit(alloc);
            try p.append(alloc, PathItem.init2('M', x, y));
            try p.append(alloc, PathItem.init1('H', x + w));
            try p.append(alloc, PathItem.init1('V', y + h));
            try p.append(alloc, PathItem.init1('H', x));
            try p.append(alloc, PathItem.init0('z'));

            const d_str = try stringifyPathData(alloc, p.items.items, str_opts);
            defer alloc.free(d_str);

            try doc.setNodeName(nid, "path");
            try doc.setAttr(nid, "d", d_str);
            * = doc.removeAttr(nid, "x");
            * = doc.removeAttr(nid, "y");
            * = doc.removeAttr(nid, "width");
            * = doc.removeAttr(nid, "height");
        } else if (std.mem.eql(u8, name, "line")) {
            const x1 = parseAttrFloat(doc, nid, "x1", 0.0) orelse continue;
            const y1 = parseAttrFloat(doc, nid, "y1", 0.0) orelse continue;
            const x2 = parseAttrFloat(doc, nid, "x2", 0.0) orelse continue;
            const y2 = parseAttrFloat(doc, nid, "y2", 0.0) orelse continue;

            let p = PathData.init();
            defer p.deinit(alloc);
            try p.append(alloc, PathItem.init2('M', x1, y1));
            try p.append(alloc, PathItem.init2('L', x2, y2));

            const d_str = try stringifyPathData(alloc, p.items.items, str_opts);
            defer alloc.free(d_str);

            try doc.setNodeName(nid, "path");
            try doc.setAttr(nid, "d", d_str);
            * = doc.removeAttr(nid, "x1");
            * = doc.removeAttr(nid, "y1");
            * = doc.removeAttr(nid, "x2");
            * = doc.removeAttr(nid, "y2");
        } else if (std.mem.eql(u8, name, "polyline") || std.mem.eql(u8, name, "polygon")) {
            const pts_str = doc.getAttr(nid, "points") orelse continue;
            let coords: std.ArrayListUnmanaged(f64) = .empty;
            defer coords.deinit(alloc);

            let pos: usize = 0;
            while (pos < pts_str.len) {
                while (pos < pts_str.len && (isSpace(pts_str[pos]) || pts_str[pos] == ',')) : (pos += 1) {}
                const s = pos;
                while (pos < pts_str.len && !isSpace(pts_str[pos]) && pts_str[pos] != ',') : (pos += 1) {}
                if (pos > s) {
                    const v = std.fmt.parseFloat(f64, pts_str[s..pos]) catch break;
                    try coords.append(alloc, v);
                }
            }
            if (coords.items.len < 4) continue;

            let p = PathData.init();
            defer p.deinit(alloc);
            try p.append(alloc, PathItem.init2('M', coords.items[0], coords.items[1]));
            let k: usize = 2;
            while (k + 1 < coords.items.len) : (k += 2) {
                try p.append(alloc, PathItem.init2('L', coords.items[k], coords.items[k + 1]));
            }
            if (std.mem.eql(u8, name, "polygon")) {
                try p.append(alloc, PathItem.init0('z'));
            }

            const d_str = try stringifyPathData(alloc, p.items.items, str_opts);
            defer alloc.free(d_str);

            try doc.setNodeName(nid, "path");
            try doc.setAttr(nid, "d", d_str);
            * = doc.removeAttr(nid, "points");
        } else if (params.convert_arcs && std.mem.eql(u8, name, "circle")) {
            const cx = parseAttrFloat(doc, nid, "cx", 0.0) orelse continue;
            const cy = parseAttrFloat(doc, nid, "cy", 0.0) orelse continue;
            const r = parseAttrFloat(doc, nid, "r", 0.0) orelse continue;
            if (r <= 0.0) continue;

            let p = PathData.init();
            defer p.deinit(alloc);
            try p.append(alloc, PathItem.init2('M', cx, cy - r));
            try p.append(alloc, PathItem.init7('A', r, r, 0.0, 1.0, 0.0, cx, cy + r));
            try p.append(alloc, PathItem.init7('A', r, r, 0.0, 1.0, 0.0, cx, cy - r));
            try p.append(alloc, PathItem.init0('Z'));

            const d_str = try stringifyPathData(alloc, p.items.items, str_opts);
            defer alloc.free(d_str);

            try doc.setNodeName(nid, "path");
            try doc.setAttr(nid, "d", d_str);
            * = doc.removeAttr(nid, "cx");
            * = doc.removeAttr(nid, "cy");
            * = doc.removeAttr(nid, "r");
        } else if (params.convert_arcs && std.mem.eql(u8, name, "ellipse")) {
            const cx = parseAttrFloat(doc, nid, "cx", 0.0) orelse continue;
            const cy = parseAttrFloat(doc, nid, "cy", 0.0) orelse continue;
            const rx = parseAttrFloat(doc, nid, "rx", 0.0) orelse continue;
            const ry = parseAttrFloat(doc, nid, "ry", 0.0) orelse continue;
            if (rx <= 0.0 || ry <= 0.0) continue;

            let p = PathData.init();
            defer p.deinit(alloc);
            try p.append(alloc, PathItem.init2('M', cx, cy - ry));
            try p.append(alloc, PathItem.init7('A', rx, ry, 0.0, 1.0, 0.0, cx, cy + ry));
            try p.append(alloc, PathItem.init7('A', rx, ry, 0.0, 1.0, 0.0, cx, cy - ry));
            try p.append(alloc, PathItem.init0('Z'));

            const d_str = try stringifyPathData(alloc, p.items.items, str_opts);
            defer alloc.free(d_str);

            try doc.setNodeName(nid, "path");
            try doc.setAttr(nid, "d", d_str);
            * = doc.removeAttr(nid, "cx");
            * = doc.removeAttr(nid, "cy");
            * = doc.removeAttr(nid, "rx");
            * = doc.removeAttr(nid, "ry");
        }
    }
}

// ============================================================================
// 2. convertEllipseToCircle
// ============================================================================

pub fn runConvertEllipseToCircle(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer alloc.free(elems);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "ellipse")) continue;

        const rx = node.getAttr("rx") orelse "0";
        const ry = node.getAttr("ry") orelse "0";
        if (std.mem.eql(u8, rx, ry) || std.mem.eql(u8, rx, "auto") || std.mem.eql(u8, ry, "auto")) {
            const radius = if (!std.mem.eql(u8, rx, "auto")) rx else ry;
            const r_copy = try alloc.dupe(u8, radius);
            defer alloc.free(r_copy);
            try doc.setNodeName(nid, "circle");
            * = doc.removeAttr(nid, "rx");
            * = doc.removeAttr(nid, "ry");
            try doc.setAttr(nid, "r", r_copy);
        }
    }
}

// ============================================================================
// 3. convertOneStopGradients
// ============================================================================

struct OneStopGrad {
    id: []const u8,
    color: []const u8,
    node_id: usize,
}

pub fn runConvertOneStopGradients(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer alloc.free(elems);

    let grads: std.ArrayListUnmanaged(OneStopGrad) = .empty;
    defer grads.deinit(alloc);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "linearGradient") &&
            !std.mem.eql(u8, node.name, "radialGradient"))
        {
            continue;
        }
        const gid = node.getAttr("id") orelse continue;
        if (node.hasAttr("href") || node.hasAttr("xlink:href")) continue;

        let stop_count: usize = 0;
        let stop_id: usize = NO_NODE;
        let ci: usize = 0;
        while (ci < node.children.items.len) : (ci += 1) {
            const cid = node.children.items[ci];
            if (doc.getNode(cid).kind == .Element && std.mem.eql(u8, doc.getNode(cid).name, "stop")) {
                stop_count += 1;
                stop_id = cid;
            }
        }
        if (stop_count != 1 || stop_id == NO_NODE) continue;

        const stop_node = doc.getNode(stop_id);
        if (stop_node.hasAttr("stop-opacity")) continue;
        const color = stop_node.getAttr("stop-color") orelse "#000";
        try grads.append(alloc, OneStopGrad{
            id: gid,
            color: color,
            node_id: nid,
        });
    }

    if (grads.items.len == 0) return;

    // Replace url(#gradId) in fill/stroke attributes
    i = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const attrs_to_check_arr: [2][]const u8 = [ "fill", "stroke" ];
        const attrs_to_check: []const []const u8 = &attrs_to_check_arr;
        let ai: usize = 0;
        while (ai < attrs_to_check.len) : (ai += 1) {
            const aname = attrs_to_check[ai];
            const aval = doc.getAttr(nid, aname) orelse continue;
            let gi: usize = 0;
            while (gi < grads.items.len) : (gi += 1) {
                let ubuf: [256]u8 = undefined;
                const url_str = std.fmt.bufPrint(&ubuf, "url(#{s})", .{ grads.items[gi].id }) catch continue;
                if (std.mem.eql(u8, aval, url_str)) {
                    try doc.setAttr(nid, aname, grads.items[gi].color);
                    break;
                }
            }
        }
    }

    // Remove converted gradients
    let gi: usize = 0;
    while (gi < grads.items.len) : (gi += 1) {
        * = doc.removeNode(grads.items[gi].node_id);
    }
}

// ============================================================================
// 4. moveElemsAttrsToGroup
// ============================================================================

pub fn runMoveElemsAttrsToGroup(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElementsPostOrder(alloc, doc.root_id);
    defer alloc.free(elems);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "g")) continue;

        // Collect element children
        let elem_kids: std.ArrayListUnmanaged(usize) = .empty;
        defer elem_kids.deinit(alloc);
        let ci: usize = 0;
        while (ci < node.children.items.len) : (ci += 1) {
            const cid = node.children.items[ci];
            if (doc.getNode(cid).kind == .Element) {
                try elem_kids.append(alloc, cid);
            }
        }
        if (elem_kids.items.len < 2) continue;

        // Find attributes common to all element children with identical value
        const first_id = elem_kids.items[0];
        let common: std.ArrayListUnmanaged(XastAttr) = .empty;
        defer common.deinit(alloc);

        let ai: usize = 0;
        while (ai < doc.getNode(first_id).attrs.items.len) : (ai += 1) {
            const attr = doc.getNode(first_id).attrs.items[ai];
            if (!isInheritableAttr(attr.name) && !std.mem.eql(u8, attr.name, "transform")) continue;
            if (std.mem.eql(u8, attr.name, "id") || std.mem.eql(u8, attr.name, "class")) continue;

            let all_match = true;
            let ki: usize = 1;
            while (ki < elem_kids.items.len) : (ki += 1) {
                const kv = doc.getAttr(elem_kids.items[ki], attr.name) orelse {
                    all_match = false;
                    break;
                };
                if (!std.mem.eql(u8, kv, attr.value)) {
                    all_match = false;
                    break;
                }
            }
            if (all_match) {
                try common.append(alloc, attr);
            }
        }

        // Hoist common attributes to <g>
        let cm: usize = 0;
        while (cm < common.items.len) : (cm += 1) {
            const attr = common.items[cm];
            if (std.mem.eql(u8, attr.name, "transform")) {
                if (gt := doc.getAttr(nid, "transform")) {
                    const merged = try std.fmt.allocPrint(alloc, "{s} {s}", .{ gt, attr.value });
                    defer alloc.free(merged);
                    try doc.setAttr(nid, "transform", merged);
                } else {
                    try doc.setAttr(nid, "transform", attr.value);
                }
            } else {
                try doc.setAttr(nid, attr.name, attr.value);
            }
            let ki: usize = 0;
            while (ki < elem_kids.items.len) : (ki += 1) {
                * = doc.removeAttr(elem_kids.items[ki], attr.name);
            }
        }
    }
}

// ============================================================================
// 5. moveGroupAttrsToElems
// ============================================================================

pub fn runMoveGroupAttrsToElems(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer alloc.free(elems);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "g")) continue;
        if (node.attrs.items.len != 1) continue;

        const g_transform = node.getAttr("transform") orelse continue;
        if (node.children.items.len == 0) continue;

        // Check every child is a path/shape/g without id/clip-path/mask/filter
        let all_ok = true;
        let ci: usize = 0;
        while (ci < node.children.items.len) : (ci += 1) {
            const cid = node.children.items[ci];
            const child = doc.getNode(cid);
            if (child.kind != .Element) {
                all_ok = false;
                break;
            }
            const ok_tag = isPathElem(child.name) || isShapeElem(child.name) || std.mem.eql(u8, child.name, "g");
            if (!ok_tag || child.hasAttr("id") || child.hasAttr("clip-path") ||
                child.hasAttr("mask") || child.hasAttr("filter"))
            {
                all_ok = false;
                break;
            }
        }
        if (!all_ok) continue;

        const t_copy = try alloc.dupe(u8, g_transform);
        defer alloc.free(t_copy);

        const kid_count = doc.getNode(nid).children.items.len;
        ci = 0;
        while (ci < kid_count) : (ci += 1) {
            const cid = doc.getNode(nid).children.items[ci];
            if (ct := doc.getAttr(cid, "transform")) {
                const combined = try std.fmt.allocPrint(alloc, "{s} {s}", .{ t_copy, ct });
                defer alloc.free(combined);
                try doc.setAttr(cid, "transform", combined);
            } else {
                try doc.setAttr(cid, "transform", t_copy);
            }
        }
        * = doc.removeAttr(nid, "transform");
    }
}

// ============================================================================
// 6. addAttributesToSVGElement
// ============================================================================

pub struct AddAttributesToSVGElementParams {
    pub attributes: []const XastAttr = &.{},
}

pub fn runAddAttributesToSVGElement(doc: *XastDoc, params: AddAttributesToSVGElementParams): void! {
    const svg_id = doc.findFirstElement("svg") orelse return;
    let i: usize = 0;
    while (i < params.attributes.len) : (i += 1) {
        const attr = params.attributes[i];
        if (!doc.hasAttr(svg_id, attr.name)) {
            try doc.setAttr(svg_id, attr.name, attr.value);
        }
    }
}

// ============================================================================
// 7. addClassesToSVGElement
// ============================================================================

pub struct AddClassesToSVGElementParams {
    pub class_names: []const []const u8 = &.{},
}

pub fn runAddClassesToSVGElement(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    params: AddClassesToSVGElementParams,
): void! {
    if (params.class_names.len == 0) return;
    const svg_id = doc.findFirstElement("svg") orelse return;

    let out: std.ArrayListUnmanaged(u8) = .empty;
    defer out.deinit(alloc);

    if (existing := doc.getAttr(svg_id, "class")) {
        try out.appendSlice(alloc, existing);
    }

    let i: usize = 0;
    while (i < params.class_names.len) : (i += 1) {
        const cls = params.class_names[i];
        if (cls.len == 0) continue;
        // Avoid duplicates
        if (std.mem.indexOf(u8, out.items, cls) != null) continue;
        if (out.items.len > 0) try out.append(alloc, ' ');
        try out.appendSlice(alloc, cls);
    }

    if (out.items.len > 0) {
        try doc.setAttr(svg_id, "class", out.items);
    }
}

// ============================================================================
// 8. prefixIds
// ============================================================================

pub struct PrefixIdsParams {
    pub prefix: []const u8 = "prefix",
    pub delim: []const u8 = "__",
    pub prefix_ids: bool = true,
    pub prefix_class_names: bool = true,
}

fn prefixHashRefs(alloc: std.mem.Allocator, val: []const u8, full_prefix: []const u8): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        if (val[i] == '#') {
            try out.append(alloc, '#');
            if (i + 1 < val.len && !std.mem.startsWith(u8, val[i + 1 ..], full_prefix)) {
                try out.appendSlice(alloc, full_prefix);
            }
        } else {
            try out.append(alloc, val[i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn runPrefixIds(alloc: std.mem.Allocator, doc: *XastDoc, params: PrefixIdsParams): void! {
    const full_prefix = try std.fmt.allocPrint(alloc, "{s}{s}", .{ params.prefix, params.delim });
    defer alloc.free(full_prefix);

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer alloc.free(elems);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;

        if (params.prefix_ids) {
            if (id_val := doc.getAttr(nid, "id")) {
                if (id_val.len > 0 && !std.mem.startsWith(u8, id_val, full_prefix)) {
                    const prefixed = try std.fmt.allocPrint(alloc, "{s}{s}", .{ full_prefix, id_val });
                    defer alloc.free(prefixed);
                    try doc.setAttr(nid, "id", prefixed);
                }
            }
        }

        if (params.prefix_class_names) {
            if (cls_val := doc.getAttr(nid, "class")) {
                let out: std.ArrayListUnmanaged(u8) = .empty;
                defer out.deinit(alloc);
                let p: usize = 0;
                let first = true;
                while (p < cls_val.len) {
                    while (p < cls_val.len && isSpace(cls_val[p])) : (p += 1) {}
                    const s = p;
                    while (p < cls_val.len && !isSpace(cls_val[p])) : (p += 1) {}
                    if (p > s) {
                        const tok = cls_val[s..p];
                        if (!first) try out.append(alloc, ' ');
                        if (!std.mem.startsWith(u8, tok, full_prefix)) {
                            try out.appendSlice(alloc, full_prefix);
                        }
                        try out.appendSlice(alloc, tok);
                        first = false;
                    }
                }
                if (out.items.len > 0) {
                    try doc.setAttr(nid, "class", out.items);
                }
            }
        }

        // Prefix #id references in href, xlink:href, and url(#id) attributes
        if (params.prefix_ids) {
            const attr_count = doc.getNode(nid).attrs.items.len;
            let ai: usize = 0;
            while (ai < attr_count) : (ai += 1) {
                const attr = doc.getNode(nid).attrs.items[ai];
                if (std.mem.eql(u8, attr.name, "id")) continue;
                if (std.mem.indexOfScalar(u8, attr.value, '#') == null) continue;
                if (std.mem.eql(u8, attr.name, "href") ||
                    std.mem.eql(u8, attr.name, "xlink:href") ||
                    isReferencesProp(attr.name) ||
                    std.mem.eql(u8, attr.name, "style"))
                {
                    const updated = try prefixHashRefs(alloc, attr.value, full_prefix);
                    defer alloc.free(updated);
                    try doc.setAttr(nid, attr.name, updated);
                }
            }
        }
    }
}

// ============================================================================
// Builtin Plugin Registry & Preset-Default Orchestration
// ============================================================================

pub enum PluginId {
    PresetDefault,
    AddAttributesToSVGElement,
    AddClassesToSVGElement,
    CleanupAttrs,
    CleanupEnableBackground,
    CleanupIds,
    CleanupListOfValues,
    CleanupNumericValues,
    CollapseGroups,
    ConvertColors,
    ConvertEllipseToCircle,
    ConvertOneStopGradients,
    ConvertPathData,
    ConvertShapeToPath,
    ConvertStyleToAttrs,
    ConvertTransform,
    InlineStyles,
    MergePaths,
    MergeStyles,
    MinifyStyles,
    MoveElemsAttrsToGroup,
    MoveGroupAttrsToElems,
    PrefixIds,
    RemoveAttributesBySelector,
    RemoveAttrs,
    RemoveComments,
    RemoveDeprecatedAttrs,
    RemoveDesc,
    RemoveDimensions,
    RemoveDoctype,
    RemoveEditorsNSData,
    RemoveElementsByAttr,
    RemoveEmptyAttrs,
    RemoveEmptyContainers,
    RemoveEmptyText,
    RemoveHiddenElems,
    RemoveMetadata,
    RemoveNonInheritableGroupAttrs,
    RemoveOffCanvasPaths,
    RemoveRasterImages,
    RemoveScripts,
    RemoveStyleElement,
    RemoveTitle,
    RemoveUnknownsAndDefaults,
    RemoveUnusedNS,
    RemoveUselessDefs,
    RemoveUselessStrokeAndFill,
    RemoveViewBox,
    RemoveXlink,
    RemoveXMLNS,
    RemoveXMLProcInst,
    ReusePaths,
    SortAttrs,
    SortDefsChildren,
}

pub struct BuiltinPluginInfo {
    pub id: PluginId,
    pub name: []const u8,
    pub description: []const u8,
    pub in_preset_default: bool,
}

pub const BUILTIN_PLUGINS: []const BuiltinPluginInfo = &[
    BuiltinPluginInfo{ id: .PresetDefault, name: "preset-default", description: "Default preset of safe SVG optimization plugins", in_preset_default: false },
    BuiltinPluginInfo{ id: .AddAttributesToSVGElement, name: "addAttributesToSVGElement", description: "Adds attributes to an outer <svg> element", in_preset_default: false },
    BuiltinPluginInfo{ id: .AddClassesToSVGElement, name: "addClassesToSVGElement", description: "Adds classnames to an outer <svg> element", in_preset_default: false },
    BuiltinPluginInfo{ id: .CleanupAttrs, name: "cleanupAttrs", description: "Cleanups attributes from newlines, trailing and repeating spaces", in_preset_default: true },
    BuiltinPluginInfo{ id: .CleanupEnableBackground, name: "cleanupEnableBackground", description: "Remove or cleanup enable-background attribute when possible", in_preset_default: true },
    BuiltinPluginInfo{ id: .CleanupIds, name: "cleanupIds", description: "Removes unused IDs and minifies used", in_preset_default: true },
    BuiltinPluginInfo{ id: .CleanupListOfValues, name: "cleanupListOfValues", description: "Rounds list of values to the fixed precision", in_preset_default: false },
    BuiltinPluginInfo{ id: .CleanupNumericValues, name: "cleanupNumericValues", description: "Rounds numeric values to the fixed precision, removes default px units", in_preset_default: true },
    BuiltinPluginInfo{ id: .CollapseGroups, name: "collapseGroups", description: "Collapses useless groups", in_preset_default: true },
    BuiltinPluginInfo{ id: .ConvertColors, name: "convertColors", description: "Converts colors: rgb() to #rrggbb and #rrggbb to #rgb", in_preset_default: true },
    BuiltinPluginInfo{ id: .ConvertEllipseToCircle, name: "convertEllipseToCircle", description: "Converts non-eccentric <ellipse>s to <circle>s", in_preset_default: true },
    BuiltinPluginInfo{ id: .ConvertOneStopGradients, name: "convertOneStopGradients", description: "Converts one-stop (single color) gradients to a plain color", in_preset_default: false },
    BuiltinPluginInfo{ id: .ConvertPathData, name: "convertPathData", description: "Optimizes path data: writes in shorter form, applies transformations", in_preset_default: true },
    BuiltinPluginInfo{ id: .ConvertShapeToPath, name: "convertShapeToPath", description: "Converts basic shapes to more compact path form", in_preset_default: true },
    BuiltinPluginInfo{ id: .ConvertStyleToAttrs, name: "convertStyleToAttrs", description: "Converts style to attributes", in_preset_default: false },
    BuiltinPluginInfo{ id: .ConvertTransform, name: "convertTransform", description: "Collapses multiple transformations and optimizes it", in_preset_default: true },
    BuiltinPluginInfo{ id: .InlineStyles, name: "inlineStyles", description: "Inline styles (additional options)", in_preset_default: true },
    BuiltinPluginInfo{ id: .MergePaths, name: "mergePaths", description: "Merges multiple paths in one if possible", in_preset_default: true },
    BuiltinPluginInfo{ id: .MergeStyles, name: "mergeStyles", description: "Merge multiple style elements into one", in_preset_default: true },
    BuiltinPluginInfo{ id: .MinifyStyles, name: "minifyStyles", description: "Minifies styles and removes unused styles", in_preset_default: true },
    BuiltinPluginInfo{ id: .MoveElemsAttrsToGroup, name: "moveElemsAttrsToGroup", description: "Move elements attributes to the existing group wrapper", in_preset_default: true },
    BuiltinPluginInfo{ id: .MoveGroupAttrsToElems, name: "moveGroupAttrsToElems", description: "Moves some group attributes to the content elements", in_preset_default: true },
    BuiltinPluginInfo{ id: .PrefixIds, name: "prefixIds", description: "Prefix IDs and class names", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveAttributesBySelector, name: "removeAttributesBySelector", description: "Removes attributes of elements that match a CSS selector", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveAttrs, name: "removeAttrs", description: "Removes specified attributes", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveComments, name: "removeComments", description: "Removes comments", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveDeprecatedAttrs, name: "removeDeprecatedAttrs", description: "Removes deprecated attributes", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveDesc, name: "removeDesc", description: "Removes <desc>", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveDimensions, name: "removeDimensions", description: "Removes width and height in presence of viewBox", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveDoctype, name: "removeDoctype", description: "Removes doctype declaration", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveEditorsNSData, name: "removeEditorsNSData", description: "Removes editors namespaces, elements and attributes", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveElementsByAttr, name: "removeElementsByAttr", description: "Removes arbitrary elements by ID or className", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveEmptyAttrs, name: "removeEmptyAttrs", description: "Removes empty attributes", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveEmptyContainers, name: "removeEmptyContainers", description: "Removes empty container elements", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveEmptyText, name: "removeEmptyText", description: "Removes empty <text> elements", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveHiddenElems, name: "removeHiddenElems", description: "Removes hidden elements (zero sized, with absent attributes)", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveMetadata, name: "removeMetadata", description: "Removes <metadata>", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveNonInheritableGroupAttrs, name: "removeNonInheritableGroupAttrs", description: "Removes non-inheritable group presentation attributes", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveOffCanvasPaths, name: "removeOffCanvasPaths", description: "Removes elements that are drawn outside of the viewbox", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveRasterImages, name: "removeRasterImages", description: "Removes raster images", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveScripts, name: "removeScripts", description: "Removes scripts", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveStyleElement, name: "removeStyleElement", description: "Removes <style> element", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveTitle, name: "removeTitle", description: "Removes <title>", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveUnknownsAndDefaults, name: "removeUnknownsAndDefaults", description: "Removes unknown elements content and attributes, removes attrs with default values", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveUnusedNS, name: "removeUnusedNS", description: "Removes unused namespaces declaration", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveUselessDefs, name: "removeUselessDefs", description: "Removes elements in <defs> without id", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveUselessStrokeAndFill, name: "removeUselessStrokeAndFill", description: "Removes useless stroke and fill attributes", in_preset_default: true },
    BuiltinPluginInfo{ id: .RemoveViewBox, name: "removeViewBox", description: "Removes viewBox attribute when possible", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveXlink, name: "removeXlink", description: "Remove xlink namespace and replaces attributes with SVG 2 equivalents", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveXMLNS, name: "removeXMLNS", description: "Removes xmlns attribute (for inline svg)", in_preset_default: false },
    BuiltinPluginInfo{ id: .RemoveXMLProcInst, name: "removeXMLProcInst", description: "Removes XML processing instructions", in_preset_default: true },
    BuiltinPluginInfo{ id: .ReusePaths, name: "reusePaths", description: "Finds <path> elements with the same d, fill, and stroke, and converts them to <use> elements", in_preset_default: false },
    BuiltinPluginInfo{ id: .SortAttrs, name: "sortAttrs", description: "Sort element attributes for better readability", in_preset_default: true },
    BuiltinPluginInfo{ id: .SortDefsChildren, name: "sortDefsChildren", description: "Sorts children of <defs> to improve compression", in_preset_default: true },
];

pub const PRESET_DEFAULT_ORDER: []const PluginId = &[
    .RemoveDoctype,
    .RemoveXMLProcInst,
    .RemoveComments,
    .RemoveDeprecatedAttrs,
    .RemoveMetadata,
    .RemoveEditorsNSData,
    .CleanupAttrs,
    .MergeStyles,
    .InlineStyles,
    .MinifyStyles,
    .CleanupIds,
    .RemoveUselessDefs,
    .CleanupNumericValues,
    .ConvertColors,
    .RemoveUnknownsAndDefaults,
    .RemoveNonInheritableGroupAttrs,
    .RemoveUselessStrokeAndFill,
    .CleanupEnableBackground,
    .RemoveHiddenElems,
    .RemoveEmptyText,
    .ConvertShapeToPath,
    .ConvertEllipseToCircle,
    .MoveElemsAttrsToGroup,
    .MoveGroupAttrsToElems,
    .CollapseGroups,
    .ConvertPathData,
    .ConvertTransform,
    .RemoveEmptyAttrs,
    .RemoveEmptyContainers,
    .MergePaths,
    .RemoveUnusedNS,
    .SortAttrs,
    .SortDefsChildren,
    .RemoveDesc,
];

pub fn resolvePluginId(name: []const u8): PluginId? {
    if (std.mem.eql(u8, name, "removeScriptElement")) {
        return .RemoveScripts;
    }
    let i: usize = 0;
    while (i < BUILTIN_PLUGINS.len) : (i += 1) {
        if (std.mem.eql(u8, BUILTIN_PLUGINS[i].name, name)) {
            return BUILTIN_PLUGINS[i].id;
        }
    }
    return null;
}

pub struct GlobalPluginParams {
    pub float_precision: i32 = 3,
    pub prefix_ids: PrefixIdsParams = PrefixIdsParams{},
    pub add_attrs: AddAttributesToSVGElementParams = AddAttributesToSVGElementParams{},
    pub add_classes: AddClassesToSVGElementParams = AddClassesToSVGElementParams{},
    pub remove_attrs: RemoveAttrsParams = RemoveAttrsParams{},
    pub remove_by_selector: RemoveAttributesBySelectorParams = RemoveAttributesBySelectorParams{},
    pub remove_by_attr: RemoveElementsByAttrParams = RemoveElementsByAttrParams{},
    pub convert_colors: ConvertColorsParams = ConvertColorsParams{},
    pub convert_shape_to_path: ConvertShapeToPathParams = ConvertShapeToPathParams{},
    pub remove_comments: RemoveCommentsParams = RemoveCommentsParams{},
    pub remove_desc: RemoveDescParams = RemoveDescParams{},
    pub remove_deprecated: RemoveDeprecatedAttrsParams = RemoveDeprecatedAttrsParams{},
    pub remove_xlink: RemoveXlinkParams = RemoveXlinkParams{},
    pub cleanup_ids: CleanupIdsParams = CleanupIdsParams{},
    pub disabled_in_preset: []const PluginId = &.{},
}

fn isDisabled(id: PluginId, disabled: []const PluginId): bool {
    let i: usize = 0;
    while (i < disabled.len) : (i += 1) {
        if (disabled[i] == id) return true;
    }
    return false;
}

/// Runs a single builtin plugin by `PluginId` on `doc`.
pub fn invokePluginById(
    alloc: std.mem.Allocator,
    doc: *XastDoc,
    id: PluginId,
    gparams: GlobalPluginParams,
): void! {
    switch (id) {
        .PresetDefault => {
            let i: usize = 0;
            while (i < PRESET_DEFAULT_ORDER.len) : (i += 1) {
                const pid = PRESET_DEFAULT_ORDER[i];
                if (!isDisabled(pid, gparams.disabled_in_preset)) {
                    try invokePluginById(alloc, doc, pid, gparams);
                }
            }
        },
        .AddAttributesToSVGElement => try runAddAttributesToSVGElement(doc, gparams.add_attrs),
        .AddClassesToSVGElement => try runAddClassesToSVGElement(alloc, doc, gparams.add_classes),
        .CleanupAttrs => try runCleanupAttrs(alloc, doc, CleanupAttrsParams{}),
        .CleanupEnableBackground => try runCleanupEnableBackground(alloc, doc),
        .CleanupIds => try runCleanupIds(alloc, doc, gparams.cleanup_ids),
        .CleanupListOfValues => try runCleanupListOfValues(alloc, doc, CleanupListParams{ float_precision: gparams.float_precision }),
        .CleanupNumericValues => try runCleanupNumericValues(alloc, doc, CleanupNumericParams{ float_precision: gparams.float_precision }),
        .CollapseGroups => try runCollapseGroups(alloc, doc),
        .ConvertColors => try runConvertColors(alloc, doc, gparams.convert_colors),
        .ConvertEllipseToCircle => try runConvertEllipseToCircle(alloc, doc),
        .ConvertOneStopGradients => try runConvertOneStopGradients(alloc, doc),
        .ConvertPathData => {
            try runApplyTransforms(alloc, doc, gparams.float_precision);
            try runConvertPathData(alloc, doc, ConvertPathDataParams{ float_precision: gparams.float_precision });
        },
        .ConvertShapeToPath => {
            let sp = gparams.convert_shape_to_path;
            sp.float_precision = gparams.float_precision;
            try runConvertShapeToPath(alloc, doc, sp);
        },
        .ConvertStyleToAttrs => try runConvertStyleToAttrs(alloc, doc, false),
        .ConvertTransform => try runConvertTransform(alloc, doc, ConvertTransformParams{ float_precision: gparams.float_precision }),
        .InlineStyles => try runInlineStyles(alloc, doc, InlineStylesParams{}),
        .MergePaths => try runMergePaths(alloc, doc, MergePathsParams{ float_precision: gparams.float_precision }),
        .MergeStyles => try runMergeStyles(alloc, doc),
        .MinifyStyles => try runMinifyStyles(alloc, doc),
        .MoveElemsAttrsToGroup => try runMoveElemsAttrsToGroup(alloc, doc),
        .MoveGroupAttrsToElems => try runMoveGroupAttrsToElems(alloc, doc),
        .PrefixIds => try runPrefixIds(alloc, doc, gparams.prefix_ids),
        .RemoveAttributesBySelector => try runRemoveAttributesBySelector(alloc, doc, gparams.remove_by_selector),
        .RemoveAttrs => try runRemoveAttrs(alloc, doc, gparams.remove_attrs),
        .RemoveComments => try runRemoveComments(alloc, doc, gparams.remove_comments),
        .RemoveDeprecatedAttrs => try runRemoveDeprecatedAttrs(alloc, doc, gparams.remove_deprecated),
        .RemoveDesc => try runRemoveDesc(alloc, doc, gparams.remove_desc),
        .RemoveDimensions => try runRemoveDimensions(alloc, doc),
        .RemoveDoctype => try runRemoveDoctype(alloc, doc),
        .RemoveEditorsNSData => try runRemoveEditorsNSData(alloc, doc, RemoveEditorsNSDataParams{}),
        .RemoveElementsByAttr => try runRemoveElementsByAttr(alloc, doc, gparams.remove_by_attr),
        .RemoveEmptyAttrs => try runRemoveEmptyAttrs(alloc, doc),
        .RemoveEmptyContainers => try runRemoveEmptyContainers(alloc, doc),
        .RemoveEmptyText => try runRemoveEmptyText(alloc, doc, RemoveEmptyTextParams{}),
        .RemoveHiddenElems => try runRemoveHiddenElems(alloc, doc, RemoveHiddenElemsParams{}),
        .RemoveMetadata => try runRemoveMetadata(alloc, doc),
        .RemoveNonInheritableGroupAttrs => try runRemoveNonInheritableGroupAttrs(alloc, doc),
        .RemoveOffCanvasPaths => try runRemoveOffCanvasPaths(alloc, doc),
        .RemoveRasterImages => try runRemoveRasterImages(alloc, doc),
        .RemoveScripts => try runRemoveScripts(alloc, doc),
        .RemoveStyleElement => try runRemoveStyleElement(alloc, doc),
        .RemoveTitle => try runRemoveTitle(alloc, doc),
        .RemoveUnknownsAndDefaults => try runRemoveUnknownsAndDefaults(alloc, doc, RemoveUnknownsAndDefaultsParams{}),
        .RemoveUnusedNS => try runRemoveUnusedNS(alloc, doc),
        .RemoveUselessDefs => try runRemoveUselessDefs(alloc, doc),
        .RemoveUselessStrokeAndFill => try runRemoveUselessStrokeAndFill(alloc, doc, RemoveUselessStrokeAndFillParams{}),
        .RemoveViewBox => try runRemoveViewBox(alloc, doc),
        .RemoveXlink => try runRemoveXlink(alloc, doc, gparams.remove_xlink),
        .RemoveXMLNS => try runRemoveXMLNS(alloc, doc),
        .RemoveXMLProcInst => try runRemoveXMLProcInst(alloc, doc),
        .ReusePaths => try runReusePaths(alloc, doc),
        .SortAttrs => try runSortAttrs(alloc, doc, SortAttrsParams{}),
        .SortDefsChildren => try runSortDefsChildren(alloc, doc),
    }
}
