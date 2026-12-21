// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/ariaSnapshot.ts | Synced: 2026-12-02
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
import {
    AriaRoleNode,
    AriaSnapshot,
    normalizeAriaText,
    appendYamlEscapedQuoted,
    appendYamlValue,
} from "cap:cdp/aria";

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

    let idx: usize = 0;
    while (idx < snap.nodes.items.len) : (idx += 1) {
        const node = snap.nodes.items[idx];
        if (opts.depth >= 0 && node.level > opts.depth) continue;
        let indent_n: usize = if (node.level > 0) (node.level as usize) * 2 else 0;
        let k: usize = 0;
        while (k < indent_n) : (k += 1) {
            out.append(alloc, ' ') catch return PlaywrightError.OutOfMemory;
        }
        out.appendSlice(alloc, "- ") catch return PlaywrightError.OutOfMemory;
        out.appendSlice(alloc, node.role) catch return PlaywrightError.OutOfMemory;
        if (node.name.len > 0) {
            out.append(alloc, ' ') catch return PlaywrightError.OutOfMemory;
            appendYamlEscapedQuoted(alloc, &out, node.name) catch return PlaywrightError.OutOfMemory;
        }
        if (node.checked_mixed) {
            out.appendSlice(alloc, " [checked=mixed]") catch return PlaywrightError.OutOfMemory;
        } else if (node.checked) {
            out.appendSlice(alloc, " [checked]") catch return PlaywrightError.OutOfMemory;
        }
        if (node.disabled) {
            out.appendSlice(alloc, " [disabled]") catch return PlaywrightError.OutOfMemory;
        }
        if (node.expanded) {
            out.appendSlice(alloc, " [expanded]") catch return PlaywrightError.OutOfMemory;
        }
        if (node.heading_level > 0 && (std.mem.eql(u8, node.role, "heading") || std.mem.eql(u8, node.role, "treeitem"))) {
            let lbuf: [32]u8 = undefined;
            const lstr = std.fmt.bufPrint(&lbuf, " [level={d}]", .{node.heading_level}) catch "";
            out.appendSlice(alloc, lstr) catch return PlaywrightError.OutOfMemory;
        }
        if (node.pressed_mixed) {
            out.appendSlice(alloc, " [pressed=mixed]") catch return PlaywrightError.OutOfMemory;
        } else if (node.pressed) {
            out.appendSlice(alloc, " [pressed]") catch return PlaywrightError.OutOfMemory;
        }
        if (node.selected) {
            out.appendSlice(alloc, " [selected]") catch return PlaywrightError.OutOfMemory;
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
        if (opts.boxes && node.backend_dom_node_id > 0 && !std.mem.eql(u8, node.role, "text")) {
            let bbuf: [64]u8 = undefined;
            const bstr = std.fmt.bufPrint(&bbuf, " [box={d},{d},{d},{d}]", .{ node.box_x, node.box_y, node.box_w, node.box_h }) catch "";
            out.appendSlice(alloc, bstr) catch return PlaywrightError.OutOfMemory;
        }

        const within_child_depth = opts.depth < 0 || (node.level + 1 <= opts.depth);
        const has_url_prop = within_child_depth && node.url.len > 0 && std.mem.eql(u8, node.role, "link");
        const has_ph_prop = within_child_depth && node.placeholder.len > 0 && !std.mem.eql(u8, node.placeholder, node.name);

        let has_children = has_url_prop || has_ph_prop;
        if (!has_children) {
            let next_i: usize = idx + 1;
            while (next_i < snap.nodes.items.len) : (next_i += 1) {
                const nxt = snap.nodes.items[next_i];
                if (opts.depth >= 0 && nxt.level > opts.depth) continue;
                if (nxt.level > node.level
                    && !std.mem.eql(u8, nxt.role, "StaticText")
                    && !std.mem.eql(u8, nxt.role, "InlineTextBox"))
                {
                    has_children = true;
                }
                break;
            }
        }
        if (node.value.len > 0 && !has_url_prop && !has_ph_prop) {
            out.appendSlice(alloc, ": ") catch return PlaywrightError.OutOfMemory;
            appendYamlValue(alloc, &out, node.value) catch return PlaywrightError.OutOfMemory;
        } else if (has_children) {
            out.append(alloc, ':') catch return PlaywrightError.OutOfMemory;
        }
        out.append(alloc, '\n') catch return PlaywrightError.OutOfMemory;

        if (has_url_prop) {
            let pi: usize = 0;
            while (pi < indent_n + 2) : (pi += 1) {
                out.append(alloc, ' ') catch return PlaywrightError.OutOfMemory;
            }
            out.appendSlice(alloc, "- /url: ") catch return PlaywrightError.OutOfMemory;
            appendYamlValue(alloc, &out, node.url) catch return PlaywrightError.OutOfMemory;
            out.append(alloc, '\n') catch return PlaywrightError.OutOfMemory;
        }
        if (has_ph_prop) {
            let pi: usize = 0;
            while (pi < indent_n + 2) : (pi += 1) {
                out.append(alloc, ' ') catch return PlaywrightError.OutOfMemory;
            }
            out.appendSlice(alloc, "- /placeholder: ") catch return PlaywrightError.OutOfMemory;
            appendYamlValue(alloc, &out, node.placeholder) catch return PlaywrightError.OutOfMemory;
            out.append(alloc, '\n') catch return PlaywrightError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(alloc) catch return PlaywrightError.OutOfMemory;
}

struct AxProps {
    checked: bool = false,
    checked_mixed: bool = false,
    disabled: bool = false,
    pressed: bool = false,
    pressed_mixed: bool = false,
    selected: bool = false,
    expanded: bool = false,
    has_expanded: bool = false,
    heading_level: i32 = 0,
    url: []const u8 = "",
    placeholder: []const u8 = "",
}

struct ParsedAxNode {
    node_id: []const u8 = "",
    parent_id: []const u8 = "",
    child_ids_json: []const u8 = "",
    role: []const u8 = "",
    name: []const u8 = "",
    value: []const u8 = "",
    has_explicit_aria_name: bool = false,
    ignored: bool = false,
    props: AxProps = .{},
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

fn isTransparentContainer(n: ParsedAxNode): bool {
    if (n.ignored || n.role.len == 0) return true;
    if (std.mem.eql(u8, n.role, "RootWebArea") || std.mem.eql(u8, n.role, "WebArea")) return true;
    if (std.mem.eql(u8, n.role, "InlineTextBox") || std.mem.eql(u8, n.role, "LineBreak")) return true;
    if (std.mem.eql(u8, n.role, "generic") || std.mem.eql(u8, n.role, "none") || std.mem.eql(u8, n.role, "presentation")) {
        const has_any_prop = (n.has_explicit_aria_name && n.name.len > 0) || n.value.len > 0 ||
            n.props.checked || n.props.checked_mixed || n.props.disabled ||
            n.props.pressed || n.props.pressed_mixed || n.props.selected ||
            n.props.has_expanded || n.props.url.len > 0 || n.props.placeholder.len > 0;
        if (!has_any_prop) return true;
    }
    return false;
}

fn parseAxNodeProperties(node_json: []const u8): AxProps {
    let out = AxProps{};
    const props_arr = CdpFrameScanner.extractTopLevelField(node_json, "properties", false) orelse return out;
    if (props_arr.len < 2 || props_arr[0] != '[') return out;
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
                out.checked = true;
            } else if (std.mem.eql(u8, raw_val, "\"mixed\"") || std.mem.eql(u8, raw_val, "mixed")) {
                out.checked_mixed = true;
            }
        } else if (std.mem.eql(u8, pname, "disabled")) {
            if (std.mem.eql(u8, raw_val, "true") || std.mem.eql(u8, raw_val, "\"true\"")) {
                out.disabled = true;
            }
        } else if (std.mem.eql(u8, pname, "pressed")) {
            if (std.mem.eql(u8, raw_val, "true") || std.mem.eql(u8, raw_val, "\"true\"")) {
                out.pressed = true;
            } else if (std.mem.eql(u8, raw_val, "\"mixed\"") || std.mem.eql(u8, raw_val, "mixed")) {
                out.pressed_mixed = true;
            }
        } else if (std.mem.eql(u8, pname, "selected")) {
            if (std.mem.eql(u8, raw_val, "true") || std.mem.eql(u8, raw_val, "\"true\"")) {
                out.selected = true;
            }
        } else if (std.mem.eql(u8, pname, "expanded")) {
            out.has_expanded = true;
            if (std.mem.eql(u8, raw_val, "true") || std.mem.eql(u8, raw_val, "\"true\"")) {
                out.expanded = true;
            }
        } else if (std.mem.eql(u8, pname, "level")) {
            const lvl = std.fmt.parseInt(i32, raw_val, 10) catch 0;
            if (lvl > 0) {
                out.heading_level = lvl;
            }
        } else if (std.mem.eql(u8, pname, "url")) {
            if (u_str := CdpFrameScanner.extractTopLevelField(val_obj, "value", true)) {
                out.url = u_str;
            }
        } else if (std.mem.eql(u8, pname, "placeholder")) {
            if (ph_str := CdpFrameScanner.extractTopLevelField(val_obj, "value", true)) {
                out.placeholder = ph_str;
            }
        }
    }
    return out;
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
    if (std.mem.eql(u8, nodes.items[idx].role, "ListMarker")) return;
    nodes.items[idx].included = true;
    nodes.items[idx].depth = cur_depth;
    order.append(alloc, idx) catch return PlaywrightError.OutOfMemory;

    // Transparent containers (RootWebArea, nameless generic, ignored) do NOT increment depth
    const next_depth: i32 = if (!isTransparentContainer(nodes.items[idx])) cur_depth + 1 else cur_depth;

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
/// Strips RootWebArea & nameless generic containers, folds StaticText/InlineTextBox,
/// normalizes whitespace/invisible characters, and extracts /url & /placeholder properties.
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
        const name_obj_json = CdpFrameScanner.extractTopLevelField(node_json, "name", false) orelse "";
        const has_explicit_aria_name = (std.mem.indexOf(u8, name_obj_json, "\"aria-label\"") != null)
            || (std.mem.indexOf(u8, name_obj_json, "\"aria-labelledby\"") != null);
        const props = parseAxNodeProperties(node_json);

        parsed.append(alloc, ParsedAxNode{
            node_id: summary.node_id,
            parent_id: parent_id,
            child_ids_json: child_ids_json,
            role: summary.role,
            name: summary.name,
            value: summary.value,
            has_explicit_aria_name: has_explicit_aria_name,
            ignored: summary.ignored,
            props: props,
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

    // Build filtered + folded node stream in a temporary list before committing to `snap`
    let staged: std.ArrayList(AriaRoleNode) = .empty;
    defer staged.deinit(alloc);
    let owned_tmp: std.ArrayList([]u8) = .empty;
    defer {
        for (s of owned_tmp.items) unsafe { alloc.free(s); }
        owned_tmp.deinit(alloc);
    }

    for (ord_idx of order.items) {
        const n = parsed.items[ord_idx];
        if (!n.included) continue;
        if (isTransparentContainer(n)) continue;

        if (std.mem.eql(u8, n.role, "StaticText")) {
            const norm_t = normalizeAriaText(alloc, n.name) catch return PlaywrightError.OutOfMemory;
            owned_tmp.append(alloc, norm_t) catch {
                unsafe { alloc.free(norm_t); }
                return PlaywrightError.OutOfMemory;
            };
            if (norm_t.len == 0) continue;

            // Check enclosing parent node in `staged`
            if (staged.items.len > 0) {
                let p_idx: usize = staged.items.len;
                while (p_idx > 0) {
                    p_idx -= 1;
                    if (staged.items[p_idx].level < n.depth) {
                        const parent = staged.items[p_idx];
                        // Deduplicate StaticText already captured in parent's accessible name or value
                        const dup_name = parent.name.len > 0 && (std.mem.eql(u8, parent.name, norm_t) || std.mem.indexOf(u8, parent.name, norm_t) != null);
                        const dup_val = parent.value.len > 0 && (std.mem.eql(u8, parent.value, norm_t) || std.mem.indexOf(u8, parent.value, norm_t) != null);
                        if (dup_name || dup_val) {
                            p_idx = staged.items.len + 1; // sentinel: skip
                        }
                        break;
                    }
                }
                if (p_idx == staged.items.len + 1) continue;

                // Merge consecutive `- text:` siblings at the same depth
                const last_idx = staged.items.len - 1;
                if (staged.items[last_idx].level == n.depth && std.mem.eql(u8, staged.items[last_idx].role, "text")) {
                    const merged = std.fmt.allocPrint(alloc, "{s} {s}", .{ staged.items[last_idx].value, norm_t }) catch return PlaywrightError.OutOfMemory;
                    owned_tmp.append(alloc, merged) catch {
                        unsafe { alloc.free(merged); }
                        return PlaywrightError.OutOfMemory;
                    };
                    staged.items[last_idx].value = merged;
                    continue;
                }
            }

            staged.append(alloc, AriaRoleNode{
                role: "text",
                value: norm_t,
                level: n.depth,
                backend_dom_node_id: n.backend_dom_node_id,
            }) catch return PlaywrightError.OutOfMemory;
            continue;
        }

        const norm_name = normalizeAriaText(alloc, n.name) catch return PlaywrightError.OutOfMemory;
        owned_tmp.append(alloc, norm_name) catch {
            unsafe { alloc.free(norm_name); }
            return PlaywrightError.OutOfMemory;
        };
        const raw_val: []const u8 = if (std.mem.eql(u8, n.role, "checkbox") || std.mem.eql(u8, n.role, "radio")) "" else n.value;
        const norm_val = normalizeAriaText(alloc, raw_val) catch return PlaywrightError.OutOfMemory;
        owned_tmp.append(alloc, norm_val) catch {
            unsafe { alloc.free(norm_val); }
            return PlaywrightError.OutOfMemory;
        };
        const norm_url = normalizeAriaText(alloc, n.props.url) catch return PlaywrightError.OutOfMemory;
        owned_tmp.append(alloc, norm_url) catch {
            unsafe { alloc.free(norm_url); }
            return PlaywrightError.OutOfMemory;
        };
        const norm_ph = normalizeAriaText(alloc, n.props.placeholder) catch return PlaywrightError.OutOfMemory;
        owned_tmp.append(alloc, norm_ph) catch {
            unsafe { alloc.free(norm_ph); }
            return PlaywrightError.OutOfMemory;
        };

        staged.append(alloc, AriaRoleNode{
            role: n.role,
            name: norm_name,
            value: norm_val,
            url: norm_url,
            placeholder: norm_ph,
            level: n.depth,
            checked: n.props.checked,
            checked_mixed: n.props.checked_mixed,
            disabled: n.props.disabled,
            pressed: n.props.pressed,
            pressed_mixed: n.props.pressed_mixed,
            selected: n.props.selected,
            expanded: n.props.expanded,
            has_expanded: n.props.has_expanded,
            heading_level: n.props.heading_level,
            backend_dom_node_id: n.backend_dom_node_id,
        }) catch return PlaywrightError.OutOfMemory;
    }

    // Inline sole `- text: <v>` child into nameless/valueless container parent (e.g., `- paragraph: Hello`)
    let si: usize = 0;
    while (si < staged.items.len) : (si += 1) {
        let cur = staged.items[si];
        const has_prop_child = (cur.url.len > 0 && std.mem.eql(u8, cur.role, "link"))
            || (cur.placeholder.len > 0 && !std.mem.eql(u8, cur.placeholder, cur.name));
        if (cur.name.len == 0 && cur.value.len == 0 && !has_prop_child &&
            !std.mem.eql(u8, cur.role, "text") && si + 1 < staged.items.len)
        {
            const child = staged.items[si + 1];
            const is_sole_text_child = child.level == cur.level + 1
                && std.mem.eql(u8, child.role, "text")
                && (si + 2 >= staged.items.len || staged.items[si + 2].level <= cur.level);
            if (is_sole_text_child) {
                cur.value = child.value;
                snap.addNode(cur) catch return PlaywrightError.OutOfMemory;
                si += 1; // skip inlined text child
                continue;
            }
        }
        snap.addNode(cur) catch return PlaywrightError.OutOfMemory;
    }
}
