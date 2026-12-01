// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/ariaSnapshot.ts | Synced: 2026-12-01
// ============================================================================
// packages/playwright/src/aria.cp — Re-exports shared cap:cdp/aria Engine
// + CDP AXTree JSON array & subtree parser helpers for Page & Locator.
// ============================================================================

const std = @import("std");
import {
    CdpFrameScanner,
    AccessibilityDomain,
    AXNodeSummary,
} from "cap:cdp";
import { PlaywrightError } from "./network";

export { AriaRoleNode, AriaSnapshot } from "cap:cdp/aria";
import { AriaRoleNode, AriaSnapshot } from "cap:cdp/aria";

pub struct AriaSnapshotOptions {
    pub mode: []const u8 = "default",
    pub depth: i32 = -1,
    pub boxes: bool = false,
}

pub struct AriaRefMapping {
    pub ref_idx: usize = 0,
    pub backend_dom_node_id: i64 = 0,
}

pub fn formatAriaSnapshotWithOptions(
    alloc: std.mem.Allocator,
    snap: *const AriaSnapshot,
    opts: AriaSnapshotOptions,
    refs_out: (*std.ArrayList(AriaRefMapping))?,
): ([]u8)!PlaywrightError {
    const is_ai = std.mem.eql(u8, opts.mode, "ai");
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let next_ref: usize = 1;

    for (node of snap.nodes.items) {
        if (opts.depth >= 0 && node.level > opts.depth) continue;
        let indent_n: usize = if (node.level > 0) (node.level as usize) * 2 else 0;
        let k: usize = 0;
        while (k < indent_n) : (k += 1) {
            out.append(alloc, ' ') catch return PlaywrightError.OutOfMemory;
        }
        out.appendSlice(alloc, "- ") catch return PlaywrightError.OutOfMemory;
        out.appendSlice(alloc, node.role) catch return PlaywrightError.OutOfMemory;
        if (node.name.len > 0) {
            out.appendSlice(alloc, " \"") catch return PlaywrightError.OutOfMemory;
            out.appendSlice(alloc, node.name) catch return PlaywrightError.OutOfMemory;
            out.append(alloc, '"') catch return PlaywrightError.OutOfMemory;
        }
        if (node.checked) {
            out.appendSlice(alloc, " [checked]") catch return PlaywrightError.OutOfMemory;
        }
        if (node.disabled) {
            out.appendSlice(alloc, " [disabled]") catch return PlaywrightError.OutOfMemory;
        }
        if (is_ai && node.backend_dom_node_id > 0) {
            let rbuf: [32]u8 = undefined;
            const rstr = std.fmt.bufPrint(&rbuf, " [ref=e{d}]", .{next_ref}) catch "";
            out.appendSlice(alloc, rstr) catch return PlaywrightError.OutOfMemory;
            if (ro := refs_out) {
                ro.append(alloc, AriaRefMapping{
                    ref_idx: next_ref,
                    backend_dom_node_id: node.backend_dom_node_id,
                }) catch return PlaywrightError.OutOfMemory;
            }
            next_ref += 1;
        }
        out.append(alloc, '\n') catch return PlaywrightError.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
}

struct ParsedAxNode {
    node_id: []const u8 = "",
    parent_id: []const u8 = "",
    child_ids_json: []const u8 = "",
    role: []const u8 = "",
    name: []const u8 = "",
    value: []const u8 = "",
    ignored: bool = false,
    checked: bool = false,
    disabled: bool = false,
    backend_dom_node_id: i64 = 0,
    included: bool = false,
    depth: i32 = 0,
}

fn findAxNodeIndexById(nodes: []const ParsedAxNode, node_id: []const u8): usize? {
    if (node_id.len == 0) return null;
    let idx: usize = 0;
    while (idx < nodes.len) : (idx += 1) {
        if (std.mem.eql(u8, nodes[idx].node_id, node_id)) return idx;
    }
    return null;
}

fn parseAxNodeProperties(node_json: []const u8, checked_out: *bool, disabled_out: *bool) {
    const props_arr = CdpFrameScanner.extractTopLevelField(node_json, "properties", false) orelse return;
    if (props_arr.len < 2 || props_arr[0] != '[') return;
    let i: usize = 1;
    while (i < props_arr.len) {
        while (i < props_arr.len && props_arr[i] != '{' && props_arr[i] != ']') : (i += 1) {}
        if (i >= props_arr.len || props_arr[i] == ']') break;
        const obj_start = i;
        let depth: usize = 0;
        let in_str = false;
        let esc = false;
        while (i < props_arr.len) : (i += 1) {
            const ch = props_arr[i];
            if (in_str) {
                if (esc) {
                    esc = false;
                } else if (ch == '\\') {
                    esc = true;
                } else if (ch == '"') {
                    in_str = false;
                }
            } else {
                if (ch == '"') {
                    in_str = true;
                } else if (ch == '{') {
                    depth += 1;
                } else if (ch == '}') {
                    if (depth > 0) depth -= 1;
                    if (depth == 0) {
                        i += 1;
                        break;
                    }
                }
            }
        }
        const prop_obj = props_arr[obj_start..i];
        const pname = CdpFrameScanner.extractTopLevelField(prop_obj, "name", true) orelse continue;
        const val_obj = CdpFrameScanner.extractTopLevelField(prop_obj, "value", false) orelse continue;
        const raw_val = CdpFrameScanner.extractTopLevelField(val_obj, "value", false) orelse continue;
        if (std.mem.eql(u8, pname, "checked")) {
            if (std.mem.eql(u8, raw_val, "true") || std.mem.eql(u8, raw_val, "\"true\"")) {
                checked_out.* = true;
            }
        } else if (std.mem.eql(u8, pname, "disabled")) {
            if (std.mem.eql(u8, raw_val, "true")) {
                disabled_out.* = true;
            }
        }
    }
}

fn markSubtreeRecursive(
    alloc: std.mem.Allocator,
    nodes: *std.ArrayList(ParsedAxNode),
    order: *std.ArrayList(usize),
    idx: usize,
    cur_depth: i32,
    guard: usize,
): void!PlaywrightError {
    if (idx >= nodes.items.len || guard > 256) return;
    if (nodes.items[idx].included) return;
    nodes.items[idx].included = true;
    nodes.items[idx].depth = cur_depth;
    order.append(alloc, idx) catch return PlaywrightError.OutOfMemory;

    const next_depth: i32 = if (!nodes.items[idx].ignored && nodes.items[idx].role.len > 0) cur_depth + 1 else cur_depth;

    // 1. Traverse explicit childIds JSON array: ["12", "13", ...]
    const cids = nodes.items[idx].child_ids_json;
    if (cids.len >= 2 && cids[0] == '[') {
        let i: usize = 1;
        while (i < cids.len) {
            while (i < cids.len && cids[i] != '"' && cids[i] != ']') : (i += 1) {}
            if (i >= cids.len || cids[i] == ']') break;
            i += 1;
            const s_start = i;
            while (i < cids.len && cids[i] != '"') : (i += 1) {
                if (cids[i] == '\\' && i + 1 < cids.len) i += 1;
            }
            const cid = cids[s_start..i];
            if (i < cids.len && cids[i] == '"') i += 1;
            if (child_idx := findAxNodeIndexById(nodes.items, cid)) {
                markSubtreeRecursive(alloc, nodes, order, child_idx, next_depth, guard + 1)?;
            }
        }
    }

    // 2. Also follow parentId links in case childIds was omitted
    const self_id = nodes.items[idx].node_id;
    if (self_id.len > 0) {
        let j: usize = 0;
        while (j < nodes.items.len) : (j += 1) {
            if (!nodes.items[j].included && nodes.items[j].parent_id.len > 0 && std.mem.eql(u8, nodes.items[j].parent_id, self_id)) {
                markSubtreeRecursive(alloc, nodes, order, j, next_depth, guard + 1)?;
            }
        }
    }
}

/// Parse CDP `Accessibility.getFullAXTree` / `getPartialAXTree` `nodes` JSON field
/// (`[{...}, ...]` or single `{...}`) into `AriaSnapshot`.
/// When `root_backend_id != 0`, only the subtree rooted at that `backendDOMNodeId` is emitted.
pub fn parseCdpAxNodesIntoSnapshot(
    alloc: std.mem.Allocator,
    snap: *AriaSnapshot,
    nodes_arr: []const u8,
    root_backend_id: i64,
): void!PlaywrightError {
    if (nodes_arr.len < 2) return;

    // Single AXNode object fallback
    if (nodes_arr[0] == '{') {
        snap.addFromCdpAxNodeJson(nodes_arr) catch return PlaywrightError.OutOfMemory;
        return;
    }

    if (nodes_arr[0] != '[') return;

    let parsed: std.ArrayList(ParsedAxNode) = .empty;
    defer parsed.deinit(alloc);

    let i: usize = 1;
    while (i < nodes_arr.len) {
        while (i < nodes_arr.len && nodes_arr[i] != '{' && nodes_arr[i] != ']') : (i += 1) {}
        if (i >= nodes_arr.len || nodes_arr[i] == ']') break;
        const obj_start = i;
        let depth: usize = 0;
        let in_str = false;
        let esc = false;
        while (i < nodes_arr.len) : (i += 1) {
            const ch = nodes_arr[i];
            if (in_str) {
                if (esc) {
                    esc = false;
                } else if (ch == '\\') {
                    esc = true;
                } else if (ch == '"') {
                    in_str = false;
                }
            } else {
                if (ch == '"') {
                    in_str = true;
                } else if (ch == '{') {
                    depth += 1;
                } else if (ch == '}') {
                    if (depth > 0) depth -= 1;
                    if (depth == 0) {
                        i += 1;
                        break;
                    }
                }
            }
        }
        const node_json = nodes_arr[obj_start..i];
        const summary: AXNodeSummary = AccessibilityDomain.parseAXNodeSummary(node_json);
        const parent_id = CdpFrameScanner.extractTopLevelField(node_json, "parentId", true) orelse "";
        const child_ids_json = CdpFrameScanner.extractTopLevelField(node_json, "childIds", false) orelse "";

        let is_checked = false;
        let is_disabled = false;
        parseAxNodeProperties(node_json, &is_checked, &is_disabled);

        parsed.append(alloc, ParsedAxNode{
            node_id: summary.node_id,
            parent_id: parent_id,
            child_ids_json: child_ids_json,
            role: summary.role,
            name: summary.name,
            value: summary.value,
            ignored: summary.ignored,
            checked: is_checked,
            disabled: is_disabled,
            backend_dom_node_id: summary.backend_dom_node_id,
            included: false,
            depth: 0,
        }) catch return PlaywrightError.OutOfMemory;
    }

    if (parsed.items.len == 0) return;

    let order: std.ArrayList(usize) = .empty;
    defer order.deinit(alloc);

    if (root_backend_id != 0) {
        let root_idx: usize? = null;
        let idx: usize = 0;
        while (idx < parsed.items.len) : (idx += 1) {
            if (parsed.items[idx].backend_dom_node_id == root_backend_id) {
                root_idx = idx;
                break;
            }
        }
        if (ridx := root_idx) {
            markSubtreeRecursive(alloc, &parsed, &order, ridx, 0, 0)?;
        } else {
            return;
        }
    } else {
        // Full tree: mark from roots (nodes with no parentId or unresolved parentId)
        let idx: usize = 0;
        while (idx < parsed.items.len) : (idx += 1) {
            const n = parsed.items[idx];
            if (n.parent_id.len == 0 || findAxNodeIndexById(parsed.items, n.parent_id) == null) {
                markSubtreeRecursive(alloc, &parsed, &order, idx, 0, 0)?;
            }
        }
        // Fallback: include any remaining disconnected nodes
        idx = 0;
        while (idx < parsed.items.len) : (idx += 1) {
            if (!parsed.items[idx].included) {
                markSubtreeRecursive(alloc, &parsed, &order, idx, 0, 0)?;
            }
        }
    }

    for (ord_idx of order.items) {
        const n = parsed.items[ord_idx];
        if (!n.included) continue;
        if (n.ignored) continue;
        if (n.role.len == 0) continue;
        snap.addNode(AriaRoleNode{
            role: n.role,
            name: n.name,
            value: n.value,
            level: n.depth,
            checked: n.checked,
            disabled: n.disabled,
            backend_dom_node_id: n.backend_dom_node_id,
        }) catch return PlaywrightError.OutOfMemory;
    }
}
