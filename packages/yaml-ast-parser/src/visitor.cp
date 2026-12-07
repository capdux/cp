// AST traversal, source-offset lookup, deep clone, structural equality, and merge-key expansion
// for yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { YAMLNode, Kind, newScalar, newMapping, newMap, newSeq, newAnchorRef, newIncludeRef } from "./ast.cp";

pub struct NodeLocation {
    node: *YAMLNode,
    depth: usize,
}

// Find the deepest AST node whose [start_position, end_position] range contains `offset`.
pub fn findNodeAtOffset(root: *YAMLNode, offset: i64): (*YAMLNode)? {
    if (root.start_position >= 0 && root.end_position >= 0) {
        if (offset < root.start_position || offset > root.end_position) {
            return null;
        }
    }

    if (root.kind == .MAP) {
        for (m of root.mappings.items) {
            if (found := findNodeAtOffset(m, offset)) return found;
        }
        return root;
    }
    if (root.kind == .MAPPING) {
        if (k := root.key) {
            if (found := findNodeAtOffset(k, offset)) return found;
        }
        if (v := root.map_value) {
            if (found := findNodeAtOffset(v, offset)) return found;
        }
        return root;
    }
    if (root.kind == .SEQ) {
        for (item of root.items.items) {
            if (found := findNodeAtOffset(item, offset)) return found;
        }
        return root;
    }
    return root;
}

// Collect all nodes in pre-order matching a given Kind.
pub fn findAllByKind(allocator: std.mem.Allocator, root: *YAMLNode, target_kind: Kind): ![]*YAMLNode {
    let out = std.ArrayList(*YAMLNode).empty;
    errdefer out.deinit(allocator);
    try collectByKindRec(allocator, root, target_kind, &out);
    return out.toOwnedSlice(allocator);
}

fn collectByKindRec(allocator: std.mem.Allocator, node: *YAMLNode, target_kind: Kind, out: *std.ArrayList(*YAMLNode)): !void {
    if (node.kind == target_kind) {
        try out.append(allocator, node);
    }
    if (node.kind == .MAP) {
        for (m of node.mappings.items) try collectByKindRec(allocator, m, target_kind, out);
    } else if (node.kind == .MAPPING) {
        if (k := node.key) try collectByKindRec(allocator, k, target_kind, out);
        if (v := node.map_value) try collectByKindRec(allocator, v, target_kind, out);
    } else if (node.kind == .SEQ) {
        for (it of node.items.items) try collectByKindRec(allocator, it, target_kind, out);
    }
}

// Collect all nodes in pre-order with their depth in the AST.
pub fn flattenAst(allocator: std.mem.Allocator, root: *YAMLNode): ![]NodeLocation {
    let out = std.ArrayList(NodeLocation).empty;
    errdefer out.deinit(allocator);
    try flattenRec(allocator, root, 0, &out);
    return out.toOwnedSlice(allocator);
}

fn flattenRec(allocator: std.mem.Allocator, node: *YAMLNode, depth: usize, out: *std.ArrayList(NodeLocation)): !void {
    try out.append(allocator, NodeLocation{ node: node, depth: depth });
    if (node.kind == .MAP) {
        for (m of node.mappings.items) try flattenRec(allocator, m, depth + 1, out);
    } else if (node.kind == .MAPPING) {
        if (k := node.key) try flattenRec(allocator, k, depth + 1, out);
        if (v := node.map_value) try flattenRec(allocator, v, depth + 1, out);
    } else if (node.kind == .SEQ) {
        for (it of node.items.items) try flattenRec(allocator, it, depth + 1, out);
    }
}

// Count total nodes in an AST subtree.
pub fn countNodes(node: &YAMLNode): usize {
    let total: usize = 1;
    if (node.kind == .MAP) {
        for (m of node.mappings.items) total += countNodes(m);
    } else if (node.kind == .MAPPING) {
        if (k := node.key) total += countNodes(k);
        if (v := node.map_value) total += countNodes(v);
    } else if (node.kind == .SEQ) {
        for (it of node.items.items) total += countNodes(it);
    }
    return total;
}

// Lookup a nested value by dot-separated or slice path of keys (e.g. ["server", "port"]).
pub fn getByPath(root: *YAMLNode, path: []const []const u8): (*YAMLNode)? {
    let cur: *YAMLNode = root;
    for (seg of path) {
        if (cur.kind == .ANCHOR_REF) {
            if (rv := cur.ref_value) {
                cur = rv;
            } else {
                return null;
            }
        }
        if (cur.kind == .MAP) {
            const next = cur.getValueByKey(seg) orelse return null;
            cur = next;
        } else if (cur.kind == .SEQ) {
            const idx = std.fmt.parseInt(usize, seg, 10) catch return null;
            if (idx >= cur.items.items.len) return null;
            cur = cur.items.items[idx];
        } else {
            return null;
        }
    }
    return cur;
}

// Deep clone an AST node (preserving source offsets, quotes, tags, anchors).
pub fn cloneNode(allocator: std.mem.Allocator, src: &YAMLNode): !*YAMLNode {
    if (src.kind == .SCALAR) {
        let sc = try newScalar(allocator, src.value);
        sc.start_position = src.start_position;
        sc.end_position = src.end_position;
        sc.raw_value = src.raw_value;
        sc.double_quoted = src.double_quoted;
        sc.single_quoted = src.single_quoted;
        sc.plain_scalar = src.plain_scalar;
        sc.anchor_id = src.anchor_id;
        sc.tag = src.tag;
        return sc;
    }
    if (src.kind == .INCLUDE_REF) {
        let inc = try newIncludeRef(allocator, src.value, src.start_position, src.end_position);
        inc.anchor_id = src.anchor_id;
        inc.tag = src.tag;
        return inc;
    }
    if (src.kind == .ANCHOR_REF) {
        let aref = try newAnchorRef(allocator, src.references_anchor, src.start_position, src.end_position, src.ref_value);
        aref.tag = src.tag;
        return aref;
    }
    if (src.kind == .MAPPING) {
        const k_src = src.key orelse return error.InvalidMapping;
        let kc = try cloneNode(allocator, k_src);
        errdefer kc.destroy();
        let vc: (*YAMLNode)? = null;
        if (v_src := src.map_value) {
            vc = try cloneNode(allocator, v_src);
        }
        errdefer if (vc != null) vc.?.destroy();
        let mp = try newMapping(allocator, kc, vc);
        mp.start_position = src.start_position;
        mp.end_position = src.end_position;
        mp.anchor_id = src.anchor_id;
        mp.tag = src.tag;
        return mp;
    }
    if (src.kind == .SEQ) {
        let seq = try newSeq(allocator);
        errdefer seq.destroy();
        seq.start_position = src.start_position;
        seq.end_position = src.end_position;
        seq.anchor_id = src.anchor_id;
        seq.tag = src.tag;
        for (it of src.items.items) {
            const ic = try cloneNode(allocator, it);
            try seq.addItem(ic);
        }
        return seq;
    }
    let map = try newMap(allocator);
    errdefer map.destroy();
    map.start_position = src.start_position;
    map.end_position = src.end_position;
    map.anchor_id = src.anchor_id;
    map.tag = src.tag;
    for (m of src.mappings.items) {
        const mc = try cloneNode(allocator, m);
        try map.addMapping(mc);
    }
    return map;
}

// Structural equality comparison between two AST nodes.
pub fn astEquals(a: &YAMLNode, b: &YAMLNode): bool {
    if (a.kind != b.kind) return false;
    if (a.kind == .SCALAR || a.kind == .INCLUDE_REF) {
        return std.mem.eql(u8, a.value, b.value);
    }
    if (a.kind == .ANCHOR_REF) {
        return std.mem.eql(u8, a.references_anchor, b.references_anchor);
    }
    if (a.kind == .SEQ) {
        if (a.items.items.len != b.items.items.len) return false;
        for (i of 0..a.items.items.len) {
            if (!astEquals(a.items.items[i], b.items.items[i])) return false;
        }
        return true;
    }
    if (a.kind == .MAPPING) {
        if ((a.key == null) != (b.key == null)) return false;
        if (a.key != null && !astEquals(a.key.?, b.key.?)) return false;
        if ((a.map_value == null) != (b.map_value == null)) return false;
        if (a.map_value != null && !astEquals(a.map_value.?, b.map_value.?)) return false;
        return true;
    }
    if (a.kind == .MAP) {
        if (a.mappings.items.len != b.mappings.items.len) return false;
        for (i of 0..a.mappings.items.len) {
            if (!astEquals(a.mappings.items[i], b.mappings.items[i])) return false;
        }
        return true;
    }
    return true;
}

// Validate that all AST node source offsets are within [0, input_len] and start <= end.
pub fn validateAstOffsets(node: &YAMLNode, input_len: usize): bool {
    const max_pos = i64(input_len);
    if (node.start_position >= 0 && node.end_position >= 0) {
        if (node.start_position > node.end_position) return false;
        if (node.end_position > max_pos) return false;
    }
    if (node.kind == .MAP) {
        for (m of node.mappings.items) {
            if (!validateAstOffsets(m, input_len)) return false;
        }
    } else if (node.kind == .MAPPING) {
        if (k := node.key) {
            if (!validateAstOffsets(k, input_len)) return false;
        }
        if (v := node.map_value) {
            if (!validateAstOffsets(v, input_len)) return false;
        }
    } else if (node.kind == .SEQ) {
        for (it of node.items.items) {
            if (!validateAstOffsets(it, input_len)) return false;
        }
    }
    return true;
}

// Expand YAML merge keys (`<<: *anchor` or `<<: [*a, *b]`) into a new cloned MAP node.
pub fn expandMergeKeys(allocator: std.mem.Allocator, map_node: &YAMLNode): !*YAMLNode {
    if (map_node.kind != .MAP) return cloneNode(allocator, map_node);
    let result = try newMap(allocator);
    errdefer result.destroy();
    result.start_position = map_node.start_position;
    result.end_position = map_node.end_position;

    // First copy explicit non-merge keys
    for (m of map_node.mappings.items) {
        const k = m.key orelse continue;
        if (k.kind == .SCALAR && std.mem.eql(u8, k.value, "<<")) continue;
        const mc = try cloneNode(allocator, m);
        try result.addMapping(mc);
    }

    // Then fill in missing keys from merge targets
    for (m of map_node.mappings.items) {
        const k = m.key orelse continue;
        if (k.kind != .SCALAR || !std.mem.eql(u8, k.value, "<<")) continue;
        const val = m.map_value orelse continue;
        if (val.kind == .ANCHOR_REF) {
            if (target := val.ref_value) {
                try mergeMapInto(allocator, result, target);
            }
        } else if (val.kind == .MAP) {
            try mergeMapInto(allocator, result, val);
        } else if (val.kind == .SEQ) {
            for (item of val.items.items) {
                if (item.kind == .ANCHOR_REF) {
                    if (target := item.ref_value) try mergeMapInto(allocator, result, target);
                } else if (item.kind == .MAP) {
                    try mergeMapInto(allocator, result, item);
                }
            }
        }
    }
    return result;
}

fn mergeMapInto(allocator: std.mem.Allocator, dest: *YAMLNode, src: &YAMLNode): !void {
    if (src.kind != .MAP) return;
    for (m of src.mappings.items) {
        const k = m.key orelse continue;
        if (k.kind == .SCALAR && dest.getMapping(k.value) != null) continue;
        const mc = try cloneNode(allocator, m);
        try dest.addMapping(mc);
    }
}
