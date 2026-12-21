// SVGO Cleanup & Structural Optimization Plugins
// Ported from svgo@4.1.0 plugins/cleanup*.js, collapseGroups.js, mergePaths.js,
// mergeStyles.js, sortAttrs.js, sortDefsChildren.js, reusePaths.js

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isSpace, eqIgnoreCase } from "cap:ascii";
import { XastDoc, XastAttr, XastNodeKind, NO_NODE } from "./xast.cp";
import { isInheritableAttr, isReferencesProp } from "./collections_attrs.cp";
import { isAnimationElem, isPathElem, isShapeElem } from "./collections_elems.cp";
import {
    parsePathData,
    stringifyPathData,
    convertPathToAbsolute,
    StringifyPathOptions,
    PathItem,
    PathData,
} from "./path_parser.cp";
import { pathsIntersect } from "./path_optimizer.cp";
import {
    CleanupNumericParams,
    CleanupListParams,
    cleanupNumericValue,
    cleanupListOfValuesString,
} from "./style.cp";

// ============================================================================
// 1. cleanupAttrs
// ============================================================================

pub struct CleanupAttrsParams {
    pub newlines: bool = true,
    pub trim: bool = true,
    pub spaces: bool = true,
}

pub fn runCleanupAttrs(alloc: std.mem.Allocator, doc: *XastDoc, params: CleanupAttrsParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let buf = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const attr_count = doc.getNode(nid).attrs.items.len;
        let ai: usize = 0;
        while (ai < attr_count) : (ai += 1) {
            const attr = doc.getNode(nid).attrs.items[ai];
            buf.clearRetainingCapacity();

            let k: usize = 0;
            let prev_space = false;
            while (k < attr.value.len) : (k += 1) {
                let c = attr.value[k];
                if (params.newlines && (c == '\n' || c == '\r')) {
                    c = ' ';
                }
                if (params.spaces && (c == ' ' || c == '\t')) {
                    if (!prev_space) {
                        try buf.appendByte(' ');
                        prev_space = true;
                    }
                } else {
                    try buf.appendByte(c);
                    prev_space = false;
                }
            }

            let res = buf.items;
            if (params.trim) {
                let a: usize = 0;
                while (a < res.len && isSpace(res[a])) : (a += 1) {}
                let b: usize = res.len;
                while (b > a && isSpace(res[b - 1])) : (b -= 1) {}
                res = res[a..b];
            }

            if (!std.mem.eql(u8, res, attr.value)) {
                try doc.setAttr(nid, attr.name, res);
            }
        }
    }
}

// ============================================================================
// 2. cleanupEnableBackground
// ============================================================================

pub fn runCleanupEnableBackground(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    // Check if document contains any <filter> element
    const has_filter = doc.hasElementNamed("filter");

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        const eb = node.getAttr("enable-background") orelse continue;

        if (!has_filter) {
            * = doc.removeAttr(nid, "enable-background");
            continue;
        }

        const is_target = std.mem.eql(u8, node.name, "svg") ||
            std.mem.eql(u8, node.name, "mask") ||
            std.mem.eql(u8, node.name, "pattern");
        if (!is_target) continue;

        // Parse "new 0 0 <w> <h>"
        if (std.mem.startsWith(u8, eb, "new ")) {
            const w_opt = node.getAttr("width");
            const h_opt = node.getAttr("height");
            if (w := w_opt) {
                if (h := h_opt) {
                    let expected_buf: [128]u8 = undefined;
                    const expected = std.fmt.bufPrint(&expected_buf, "new 0 0 {s} {s}", .{ w, h }) catch "";
                    if (expected.len > 0 && std.mem.eql(u8, eb, expected)) {
                        if (std.mem.eql(u8, node.name, "svg")) {
                            * = doc.removeAttr(nid, "enable-background");
                        } else {
                            try doc.setAttr(nid, "enable-background", "new");
                        }
                    }
                }
            }
        }
    }
}

// ============================================================================
// 3. cleanupIds
// ============================================================================

pub struct CleanupIdsParams {
    pub remove: bool = true,
    pub minify: bool = true,
    pub preserve: []const []const u8 = &.{},
    pub preserve_prefixes: []const []const u8 = &.{},
    pub force: bool = false,
}

const ID_ALPHABET: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

fn generateShortId(alloc: std.mem.Allocator, index: usize): []u8! {
    let out = OwnedBytes.init(alloc);

    let n = index;
    while (true) {
        const ch = ID_ALPHABET[n % ID_ALPHABET.len];
        try out.appendByte(ch);
        if (n < ID_ALPHABET.len) break;
        n = n / ID_ALPHABET.len - 1;
    }

    // Reverse in-place
    let l: usize = 0;
    let r: usize = out.items.len;
    while (l + 1 < r) {
        r -= 1;
        const tmp = out.items[l];
        out.items[l] = out.items[r];
        out.items[r] = tmp;
        l += 1;
    }

    return out.toOwnedSlice();
}

fn isIdPreserved(id: []const u8, params: CleanupIdsParams): bool {
    let i: usize = 0;
    while (i < params.preserve.len) : (i += 1) {
        if (std.mem.eql(u8, params.preserve[i], id)) return true;
    }
    i = 0;
    while (i < params.preserve_prefixes.len) : (i += 1) {
        if (std.mem.startsWith(u8, id, params.preserve_prefixes[i])) return true;
    }
    return false;
}

fn extractHashRef(val: []const u8): ([]const u8)? {
    // Handles "#foo" or "url(#foo)" or "url('#foo')" or 'url("#foo")'
    if (val.len > 1 && val[0] == '#') {
        return val[1..];
    }
    if (idx := std.mem.indexOf(u8, val, "url(")) {
        let p = idx + 4;
        while (p < val.len && (isSpace(val[p]) || val[p] == '"' || val[p] == '\'')) : (p += 1) {}
        if (p < val.len && val[p] == '#') {
            p += 1;
            const start = p;
            while (p < val.len && val[p] != ')' && val[p] != '"' && val[p] != '\'' && !isSpace(val[p])) : (p += 1) {}
            if (p > start) return val[start..p];
        }
    }
    return null;
}

fn replaceIdInAttrValue(
    alloc: std.mem.Allocator,
    val: []const u8,
    old_id: []const u8,
    new_id: []const u8,
): []u8! {
    let needle_buf: [256]u8 = undefined;
    const hash_old = std.fmt.bufPrint(&needle_buf, "#{s}", .{ old_id }) catch return try unsafe { alloc.dupe(u8, val) };
    let rep_buf: [256]u8 = undefined;
    const hash_new = std.fmt.bufPrint(&rep_buf, "#{s}", .{ new_id }) catch return try unsafe { alloc.dupe(u8, val) };

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < val.len) {
        if (i + hash_old.len <= val.len && std.mem.eql(u8, val[i .. i + hash_old.len], hash_old)) {
            const after_idx = i + hash_old.len;
            const boundary_ok = (after_idx == val.len) ||
                val[after_idx] == ')' || val[after_idx] == '"' ||
                val[after_idx] == '\'' || isSpace(val[after_idx]);
            if (boundary_ok) {
                try out.appendSlice(alloc, hash_new);
                i = after_idx;
                continue;
            }
        }
        try out.append(alloc, val[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

struct IdEntry {
    node_id: usize,
    old_id: []const u8,
    new_id: []const u8 = "",
    referenced: bool = false,
}

pub fn runCleanupIds(alloc: std.mem.Allocator, doc: *XastDoc, params: CleanupIdsParams): void! {
    if (!params.force && (doc.hasElementNamed("script") || doc.hasElementNamed("style"))) {
        return;
    }

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    // 1. Collect all elements with `id`
    let entries: std.ArrayListUnmanaged(IdEntry) = .empty;
    defer entries.deinit(alloc);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (id_val := doc.getAttr(nid, "id")) {
            if (id_val.len == 0) {
                * = doc.removeAttr(nid, "id");
                continue;
            }
            try entries.append(alloc, IdEntry{
                node_id: nid,
                old_id: id_val,
                new_id: "",
                referenced: false,
            });
        }
    }

    if (entries.items.len == 0) return;

    // 2. Scan all attributes for references (#id, url(#id))
    i = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        let ai: usize = 0;
        while (ai < node.attrs.items.len) : (ai += 1) {
            const attr = node.attrs.items[ai];
            if (std.mem.eql(u8, attr.name, "id")) continue;
            const is_ref_attr = std.mem.eql(u8, attr.name, "href") ||
                std.mem.eql(u8, attr.name, "xlink:href") ||
                isReferencesProp(attr.name) ||
                std.mem.eql(u8, attr.name, "style");
            if (!is_ref_attr) continue;

            if (ref_id := extractHashRef(attr.value)) {
                let ei: usize = 0;
                while (ei < entries.items.len) : (ei += 1) {
                    if (std.mem.eql(u8, entries.items[ei].old_id, ref_id)) {
                        entries.items[ei].referenced = true;
                    }
                }
            }
        }
    }

    // 3. Remove unreferenced IDs or assign minified short IDs
    let gen_counter: usize = 0;
    let allocated_ids = ManagedVec<[]u8>.init(alloc);
    defer {
        let k: usize = 0;
        while (k < allocated_ids.items.len) : (k += 1) {
            unsafe { alloc.free(allocated_ids.items[k]); }
        }
        allocated_ids.deinit();
    }

    let ei: usize = 0;
    while (ei < entries.items.len) : (ei += 1) {
        let e = &entries.items[ei];
        if (isIdPreserved(e.old_id, params)) continue;

        if (!e.referenced) {
            if (params.remove) {
                * = doc.removeAttr(e.node_id, "id");
            }
            continue;
        }

        if (params.minify) {
            let candidate = try generateShortId(alloc, gen_counter);
            gen_counter += 1;
            while (isIdPreserved(candidate, params)) {
                unsafe { alloc.free(candidate); }
                candidate = try generateShortId(alloc, gen_counter);
                gen_counter += 1;
            }
            try allocated_ids.push(candidate);
            e.new_id = candidate;
            try doc.setAttr(e.node_id, "id", candidate);
        }
    }

    // 4. Rewrite all references to minified IDs
    if (!params.minify) return;
    i = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const attr_count = doc.getNode(nid).attrs.items.len;
        let ai: usize = 0;
        while (ai < attr_count) : (ai += 1) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (std.mem.eql(u8, attr.name, "id")) continue;
            if (std.mem.indexOfScalar(u8, attr.value, '#') == null) continue;

            let updated = try unsafe { alloc.dupe(u8, attr.value) };
            let changed = false;
            let k: usize = 0;
            while (k < entries.items.len) : (k += 1) {
                if (entries.items[k].new_id.len == 0) continue;
                const next_val = try replaceIdInAttrValue(alloc, updated, entries.items[k].old_id, entries.items[k].new_id);
                if (!std.mem.eql(u8, next_val, updated)) {
                    changed = true;
                }
                unsafe { alloc.free(updated); }
                updated = next_val;
            }
            if (changed) {
                try doc.setAttr(nid, attr.name, updated);
            }
            unsafe { alloc.free(updated); }
        }
    }
}

// ============================================================================
// 4. cleanupNumericValues & 5. cleanupListOfValues
// ============================================================================

pub fn runCleanupNumericValues(alloc: std.mem.Allocator, doc: *XastDoc, params: CleanupNumericParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;

        if (vb := doc.getAttr(nid, "viewBox")) {
            const list_params = CleanupListParams{
                float_precision: params.float_precision,
                leading_zero: params.leading_zero,
                default_px: params.default_px,
                convert_to_px: params.convert_to_px,
            };
            const clean_vb = try cleanupListOfValuesString(alloc, vb, list_params);
            defer { unsafe { alloc.free(clean_vb); } }
            if (!std.mem.eql(u8, clean_vb, vb)) {
                try doc.setAttr(nid, "viewBox", clean_vb);
            }
        }

        const attr_count = doc.getNode(nid).attrs.items.len;
        let ai: usize = 0;
        while (ai < attr_count) : (ai += 1) {
            const attr = doc.getNode(nid).attrs.items[ai];
            if (std.mem.eql(u8, attr.name, "version") ||
                std.mem.eql(u8, attr.name, "id") ||
                std.mem.eql(u8, attr.name, "d") ||
                std.mem.eql(u8, attr.name, "viewBox") ||
                std.mem.eql(u8, attr.name, "points") ||
                std.mem.eql(u8, attr.name, "transform"))
            {
                continue;
            }
            const cleaned = try cleanupNumericValue(alloc, attr.value, params);
            defer { unsafe { alloc.free(cleaned); } }
            if (!std.mem.eql(u8, cleaned, attr.value)) {
                try doc.setAttr(nid, attr.name, cleaned);
            }
        }
    }
}

pub fn runCleanupListOfValues(alloc: std.mem.Allocator, doc: *XastDoc, params: CleanupListParams): void! {
    const list_attrs_arr: [8][]const u8 = [
        "points",
        "enable-background",
        "viewBox",
        "stroke-dasharray",
        "dx",
        "dy",
        "x",
        "y",
    ];
    const list_attrs: []const []const u8 = &list_attrs_arr;

    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        let ai: usize = 0;
        while (ai < list_attrs.len) : (ai += 1) {
            const aname = list_attrs[ai];
            if (val := doc.getAttr(nid, aname)) {
                const cleaned = try cleanupListOfValuesString(alloc, val, params);
                defer { unsafe { alloc.free(cleaned); } }
                if (!std.mem.eql(u8, cleaned, val)) {
                    try doc.setAttr(nid, aname, cleaned);
                }
            }
        }
    }
}

// ============================================================================
// 6. collapseGroups
// ============================================================================

fn hasAnimatedAttr(doc: *const XastDoc, node_id: usize, attr_name: []const u8): bool {
    const node = doc.getNode(node_id);
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        const cid = node.children.items[i];
        const child = doc.getNode(cid);
        if (child.kind == .Element && isAnimationElem(child.name)) {
            if (an := child.getAttr("attributeName")) {
                if (std.mem.eql(u8, an, attr_name)) return true;
            }
        }
    }
    return false;
}

pub fn runCollapseGroups(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    // Post-order traversal so inner groups collapse before outer groups
    const elems = try doc.collectElementsPostOrder(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "g")) continue;

        const parent_id = node.parent;
        if (parent_id == NO_NODE) continue;
        const parent = doc.getNode(parent_id);
        if (parent.kind == .Element && std.mem.eql(u8, parent.name, "switch")) continue;

        // Case 1: Group has attributes and exactly one element child — try moving attrs down
        if (node.attrs.items.len > 0 && node.children.items.len == 1) {
            const child_id = node.children.items[0];
            const child = doc.getNode(child_id);
            if (child.kind == .Element &&
                !node.hasAttr("filter") &&
                !node.hasAttr("clip-path") &&
                !node.hasAttr("mask") &&
                !node.hasAttr("class") &&
                !node.hasAttr("style") &&
                !(node.hasAttr("id") && child.hasAttr("id")))
            {
                let can_move_all = true;
                let ai: usize = 0;
                while (ai < node.attrs.items.len) : (ai += 1) {
                    const attr = node.attrs.items[ai];
                    if (hasAnimatedAttr(doc, child_id, attr.name)) {
                        can_move_all = false;
                        break;
                    }
                    if (std.mem.eql(u8, attr.name, "transform")) {
                        // Can combine transform if child has no clip-path/mask/filter
                        if (child.hasAttr("clip-path") || child.hasAttr("mask") || child.hasAttr("filter")) {
                            can_move_all = false;
                            break;
                        }
                    } else if (std.mem.eql(u8, attr.name, "id")) {
                        if (child.hasAttr("id")) {
                            can_move_all = false;
                            break;
                        }
                    } else if (child.hasAttr(attr.name)) {
                        // Child overrides this inheritable attribute — safe to drop from g if inheritable
                        if (!isInheritableAttr(attr.name)) {
                            can_move_all = false;
                            break;
                        }
                    }
                }

                if (can_move_all) {
                    // Snapshot attributes before mutating
                    const attr_count = doc.getNode(nid).attrs.items.len;
                    let saved = try unsafe { alloc.alloc(XastAttr, attr_count) };
                    defer { unsafe { alloc.free(saved); } }
                    ai = 0;
                    while (ai < attr_count) : (ai += 1) {
                        saved[ai] = doc.getNode(nid).attrs.items[ai];
                    }

                    ai = 0;
                    while (ai < saved.len) : (ai += 1) {
                        const attr = saved[ai];
                        if (std.mem.eql(u8, attr.name, "transform")) {
                            if (child_t := doc.getAttr(child_id, "transform")) {
                                const combined = try std.fmt.allocPrint(alloc, "{s} {s}", .{ attr.value, child_t });
                                defer { unsafe { alloc.free(combined); } }
                                try doc.setAttr(child_id, "transform", combined);
                            } else {
                                try doc.setAttr(child_id, "transform", attr.value);
                            }
                        } else if (!doc.hasAttr(child_id, attr.name)) {
                            try doc.setAttr(child_id, attr.name, attr.value);
                        }
                        * = doc.removeAttr(nid, attr.name);
                    }
                }
            }
        }

        // Case 2: Group now has no attributes — unwrap it!
        if (doc.getNode(nid).attrs.items.len == 0) {
            // Do not unwrap if any child is an animation element
            let has_anim = false;
            let ci: usize = 0;
            while (ci < doc.getNode(nid).children.items.len) : (ci += 1) {
                const cid = doc.getNode(nid).children.items[ci];
                if (doc.getNode(cid).kind == .Element && isAnimationElem(doc.getNode(cid).name)) {
                    has_anim = true;
                    break;
                }
            }
            if (!has_anim) {
                try doc.replaceNodeWithChildren(nid);
            }
        }
    }
}

// ============================================================================
// 7. mergePaths
// ============================================================================

pub struct MergePathsParams {
    pub force: bool = false,
    pub float_precision: i32 = 3,
    pub no_space_after_flags: bool = false,
}

fn attrsMatchExceptD(doc: *const XastDoc, a_id: usize, b_id: usize): bool {
    const a = doc.getNode(a_id);
    const b = doc.getNode(b_id);
    if (a.attrs.items.len != b.attrs.items.len) return false;
    let i: usize = 0;
    while (i < a.attrs.items.len) : (i += 1) {
        const attr = a.attrs.items[i];
        if (std.mem.eql(u8, attr.name, "d")) continue;
        if (std.mem.eql(u8, attr.name, "id")) return false;
        const bval = b.getAttr(attr.name) orelse return false;
        if (!std.mem.eql(u8, attr.value, bval)) return false;
    }
    return true;
}

pub fn runMergePaths(alloc: std.mem.Allocator, doc: *XastDoc, params: MergePathsParams): void! {
    const parents = try doc.collectAllNodes(alloc, doc.root_id);
    defer { unsafe { alloc.free(parents); } }

    const str_opts = StringifyPathOptions{
        float_precision: params.float_precision,
        no_space_after_flags: params.no_space_after_flags,
    };

    let pi: usize = 0;
    while (pi < parents.len) : (pi += 1) {
        const pid = parents[pi];
        if (!doc.isAttached(pid)) continue;

        let idx: usize = 0;
        while (idx + 1 < doc.getNode(pid).children.items.len) {
            const prev_id = doc.getNode(pid).children.items[idx];
            const curr_id = doc.getNode(pid).children.items[idx + 1];

            const prev_n = doc.getNode(prev_id);
            const curr_n = doc.getNode(curr_id);

            if (prev_n.kind != .Element || curr_n.kind != .Element ||
                !std.mem.eql(u8, prev_n.name, "path") || !std.mem.eql(u8, curr_n.name, "path") ||
                prev_n.children.items.len > 0 || curr_n.children.items.len > 0)
            {
                idx += 1;
                continue;
            }

            if (prev_n.hasAttr("marker-start") || prev_n.hasAttr("marker-mid") ||
                prev_n.hasAttr("marker-end") || prev_n.hasAttr("clip-path") ||
                prev_n.hasAttr("mask") || prev_n.hasAttr("filter"))
            {
                idx += 1;
                continue;
            }

            if (!attrsMatchExceptD(doc, prev_id, curr_id)) {
                idx += 1;
                continue;
            }

            const d1_str = prev_n.getAttr("d") orelse {
                idx += 1;
                continue;
            };
            const d2_str = curr_n.getAttr("d") orelse {
                idx += 1;
                continue;
            };

            let p1 = try parsePathData(alloc, d1_str);
            defer p1.deinit(alloc);
            let p2 = try parsePathData(alloc, d2_str);
            defer p2.deinit(alloc);

            if (p1.len() == 0 || p2.len() == 0) {
                idx += 1;
                continue;
            }

            if (!params.force) {
                const hit = try pathsIntersect(alloc, p1.items.items, p2.items.items);
                if (hit) {
                    idx += 1;
                    continue;
                }
            }

            // Ensure second path starts with absolute M so merging is coordinate-safe
            let p2_abs = try convertPathToAbsolute(alloc, p2.items.items);
            defer p2_abs.deinit(alloc);

            let merged = try p1.clone(alloc);
            defer merged.deinit(alloc);
            try merged.items.appendSlice(alloc, p2_abs.items.items);

            const merged_d = try stringifyPathData(alloc, merged.items.items, str_opts);
            defer { unsafe { alloc.free(merged_d); } }

            try doc.setAttr(prev_id, "d", merged_d);
            * = doc.detachChild(curr_id, pid);
            // Keep idx unchanged so we can also merge the next sibling into prev_id
        }
    }
}

// ============================================================================
// 8. mergeStyles
// ============================================================================

pub fn runMergeStyles(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let first_style_id: usize = NO_NODE;
    let combined_css = OwnedBytes.init(alloc);

    let to_remove = ManagedVec<usize>.init(alloc);

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "style")) continue;
        if (doc.isDescendantOf(nid, "foreignObject")) continue;
        if (t := node.getAttr("type")) {
            if (t.len > 0 && !eqIgnoreCase(t, "text/css")) continue;
        }

        const css = try doc.getTextContent(alloc, nid);
        defer { unsafe { alloc.free(css); } }

        if (css.len == 0) {
            try to_remove.push(nid);
            continue;
        }

        if (media := node.getAttr("media")) {
            try combined_css.appendSlice("@media ");
            try combined_css.appendSlice(media);
            try combined_css.appendByte('{');
            try combined_css.appendSlice(css);
            try combined_css.appendByte('}');
        } else {
            try combined_css.appendSlice(css);
        }

        if (first_style_id == NO_NODE) {
            first_style_id = nid;
            * = doc.removeAttr(nid, "media");
        } else {
            try to_remove.push(nid);
        }
    }

    if (first_style_id != NO_NODE && to_remove.items.len > 0) {
        const mnode = doc.getNodeMut(first_style_id);
        mnode.children.clearRetainingCapacity();
        const tid = try doc.createText(combined_css.items);
        try doc.appendChild(first_style_id, tid);
    }

    let r: usize = 0;
    while (r < to_remove.items.len) : (r += 1) {
        * = doc.removeNode(to_remove.items[r]);
    }
}

// ============================================================================
// 9. sortAttrs
// ============================================================================

pub enum XmlnsOrder {
    Front,
    Alphabetical,
}

pub const DEFAULT_SORT_ATTRS_ORDER: []const []const u8 = &[
    "id",
    "width",
    "height",
    "x",
    "x1",
    "x2",
    "y",
    "y1",
    "y2",
    "cx",
    "cy",
    "r",
    "fill",
    "stroke",
    "marker",
    "d",
    "points",
];

pub struct SortAttrsParams {
    pub order: []const []const u8 = DEFAULT_SORT_ATTRS_ORDER,
    pub xmlns_order: XmlnsOrder = .Front,
}

fn attrOrderPriority(name: []const u8, order: []const []const u8): usize {
    let i: usize = 0;
    while (i < order.len) : (i += 1) {
        const key = order[i];
        if (std.mem.eql(u8, name, key)) return i;
        if (name.len > key.len && std.mem.startsWith(u8, name, key) && name[key.len] == '-') {
            return i;
        }
    }
    return order.len;
}

fn attrLessThan(a: XastAttr, b: XastAttr, params: SortAttrsParams): bool {
    if (params.xmlns_order == .Front) {
        const a_xmlns = std.mem.eql(u8, a.name, "xmlns");
        const b_xmlns = std.mem.eql(u8, b.name, "xmlns");
        if (a_xmlns != b_xmlns) return a_xmlns;

        const a_xmlns_pref = std.mem.startsWith(u8, a.name, "xmlns:");
        const b_xmlns_pref = std.mem.startsWith(u8, b.name, "xmlns:");
        if (a_xmlns_pref != b_xmlns_pref) return a_xmlns_pref;
    }

    const a_has_ns = std.mem.indexOfScalar(u8, a.name, ':') != null;
    const b_has_ns = std.mem.indexOfScalar(u8, b.name, ':') != null;
    if (a_has_ns != b_has_ns) return a_has_ns;

    const pa = attrOrderPriority(a.name, params.order);
    const pb = attrOrderPriority(b.name, params.order);
    if (pa != pb) return pa < pb;

    return std.mem.order(u8, a.name, b.name) == .lt;
}

pub fn runSortAttrs(alloc: std.mem.Allocator, doc: *XastDoc, params: SortAttrsParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        let attrs = doc.getNodeMut(nid).attrs.items;
        if (attrs.len < 2) continue;

        // Insertion sort (stable, tiny N)
        let j: usize = 1;
        while (j < attrs.len) : (j += 1) {
            const key = attrs[j];
            let k = j;
            while (k > 0 && attrLessThan(key, attrs[k - 1], params)) : (k -= 1) {
                attrs[k] = attrs[k - 1];
            }
            attrs[k] = key;
        }
    }
}

// ============================================================================
// 10. sortDefsChildren
// ============================================================================

struct DefsFreq {
    name: []const u8,
    count: usize,
}

fn getFreq(freqs: []const DefsFreq, name: []const u8): usize {
    let i: usize = 0;
    while (i < freqs.len) : (i += 1) {
        if (std.mem.eql(u8, freqs[i].name, name)) return freqs[i].count;
    }
    return 0;
}

pub fn runSortDefsChildren(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        if (!std.mem.eql(u8, doc.getNode(nid).name, "defs")) continue;

        let kids = doc.getNodeMut(nid).children.items;
        if (kids.len < 2) continue;

        // Count element tag frequencies
        let freqs = ManagedVec<DefsFreq>.init(alloc);

        let ci: usize = 0;
        while (ci < kids.len) : (ci += 1) {
            const kn = doc.getNode(kids[ci]);
            if (kn.kind != .Element) continue;
            let found = false;
            let fi: usize = 0;
            while (fi < freqs.items.len) : (fi += 1) {
                if (std.mem.eql(u8, freqs.items[fi].name, kn.name)) {
                    freqs.items[fi].count += 1;
                    found = true;
                    break;
                }
            }
            if (!found) {
                try freqs.push(DefsFreq{ name: kn.name, count: 1 });
            }
        }

        // Stable insertion sort: higher frequency first, then longer name, then reverse alpha
        let j: usize = 1;
        while (j < kids.len) : (j += 1) {
            const key_id = kids[j];
            let k = j;
            while (k > 0 && defsChildLess(doc, freqs.items, key_id, kids[k - 1])) : (k -= 1) {
                kids[k] = kids[k - 1];
            }
            kids[k] = key_id;
        }
    }
}

fn defsChildLess(doc: *const XastDoc, freqs: []const DefsFreq, a_id: usize, b_id: usize): bool {
    const a = doc.getNode(a_id);
    const b = doc.getNode(b_id);
    if (a.kind != .Element || b.kind != .Element) return false;
    const fa = getFreq(freqs, a.name);
    const fb = getFreq(freqs, b.name);
    if (fa != fb) return fa > fb;
    if (a.name.len != b.name.len) return a.name.len > b.name.len;
    return std.mem.order(u8, a.name, b.name) == .gt;
}

// ============================================================================
// 11. reusePaths
// ============================================================================

struct PathGroup {
    key: []u8,
    node_ids: std.ArrayListUnmanaged(usize) = .empty,
}

pub fn runReusePaths(alloc: std.mem.Allocator, doc: *XastDoc): void! {
    const svg_id = doc.findFirstElement("svg") orelse return;
    const elems = try doc.collectElements(alloc, svg_id);
    defer { unsafe { alloc.free(elems); } }

    let groups: std.ArrayListUnmanaged(PathGroup) = .empty;
    defer {
        let g: usize = 0;
        while (g < groups.items.len) : (g += 1) {
            unsafe { alloc.free(groups.items[g].key); }
            groups.items[g].node_ids.deinit(alloc);
        }
        groups.deinit(alloc);
    }

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!std.mem.eql(u8, node.name, "path")) continue;
        if (doc.isDescendantOf(nid, "defs")) continue;
        const d_val = node.getAttr("d") orelse continue;
        if (d_val.len == 0) continue;

        const stroke_val = node.getAttr("stroke") orelse "";
        const fill_val = node.getAttr("fill") orelse "";
        const key = try std.fmt.allocPrint(alloc, "{s}\x00{s}\x00{s}", .{ d_val, stroke_val, fill_val });

        let found_idx: usize? = null;
        let g: usize = 0;
        while (g < groups.items.len) : (g += 1) {
            if (std.mem.eql(u8, groups.items[g].key, key)) {
                found_idx = g;
                break;
            }
        }
        if (fi := found_idx) {
            unsafe { alloc.free(key); }
            try groups.items[fi].node_ids.append(alloc, nid);
        } else {
            let nl = ManagedVec<usize>.init(alloc);
            try nl.push(nid);
            try groups.append(alloc, PathGroup{ key: key, node_ids: nl });
        }
    }

    // Find or create <defs> inside <svg>
    let defs_id: usize = NO_NODE;
    let reusable_count: usize = 0;
    let g: usize = 0;
    while (g < groups.items.len) : (g += 1) {
        if (groups.items[g].node_ids.items.len > 1) reusable_count += 1;
    }
    if (reusable_count == 0) return;

    if (existing_defs := doc.findFirstElementIn(svg_id, "defs")) {
        defs_id = existing_defs;
    } else {
        defs_id = try doc.createElement("defs");
        try doc.insertChildAt(svg_id, 0, defs_id);
    }

    // Ensure xmlns:xlink if needed or use SVG2 href
    let id_seq: usize = 0;
    g = 0;
    while (g < groups.items.len) : (g += 1) {
        const grp = &groups.items[g];
        if (grp.node_ids.items.len < 2) continue;

        const first_id = grp.node_ids.items[0];
        const d_val = doc.getAttr(first_id, "d") orelse continue;
        const stroke_val = doc.getAttr(first_id, "stroke");
        const fill_val = doc.getAttr(first_id, "fill");

        id_seq += 1;
        let id_buf: [32]u8 = undefined;
        const reuse_id = std.fmt.bufPrint(&id_buf, "reuse-{d}", .{ id_seq }) catch "reuse-1";

        const def_path = try doc.createElement("path");
        try doc.setAttr(def_path, "id", reuse_id);
        try doc.setAttr(def_path, "d", d_val);
        if (sv := stroke_val) try doc.setAttr(def_path, "stroke", sv);
        if (fv := fill_val) try doc.setAttr(def_path, "fill", fv);
        try doc.appendChild(defs_id, def_path);

        let href_buf: [40]u8 = undefined;
        const href_val = std.fmt.bufPrint(&href_buf, "#{s}", .{ reuse_id }) catch "#reuse-1";

        let m: usize = 0;
        while (m < grp.node_ids.items.len) : (m += 1) {
            const pid = grp.node_ids.items[m];
            try doc.setNodeName(pid, "use");
            * = doc.removeAttr(pid, "d");
            * = doc.removeAttr(pid, "stroke");
            * = doc.removeAttr(pid, "fill");
            try doc.setAttr(pid, "href", href_val);
        }
    }
}
