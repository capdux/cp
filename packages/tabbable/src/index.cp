// Source: npm/tabbable@6.5.3 (https://github.com/focus-trap/tabbable, MIT) | Upstream LOC: 733 -> CP LOC: 720 (98.2%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";
import {
    NODE_TYPE_ELEMENT, NODE_TYPE_DOCUMENT_FRAGMENT, CANDIDATE_SELECTORS,
    Visibility, Attr, DomNode, DomTree, isNaturallyFocusableTag, parseInt10,
    isInert, isActiveModalDialog, isInInertFlatTree, isContentEditable,
    hasTabIndex, isFirstSummaryOfDetails, isInsideClosedDetails, matchesCandidateSelector,
} from "./dom.cp";

export {
    NODE_TYPE_ELEMENT, NODE_TYPE_DOCUMENT_FRAGMENT, CANDIDATE_SELECTORS,
    Visibility, Attr, DomNode, DomTree, isNaturallyFocusableTag, parseInt10,
    isInert, isActiveModalDialog, isInInertFlatTree, isContentEditable,
    hasTabIndex, isFirstSummaryOfDetails, isInsideClosedDetails, matchesCandidateSelector,
} from "./dom.cp";

pub enum DisplayCheck {
    Full,
    FullNative,
    LegacyFull,
    NonZeroArea,
    None,
}

pub struct TabbableOptions {
    pub include_container: bool = false,
    pub display_check: DisplayCheck = DisplayCheck.Full,
    pub get_shadow_root: bool = false,
}

pub fn getTabIndex(tree: *const DomTree, node_id: usize): i32 {
    const node = tree.get(node_id);
    if (node.tab_index < 0) {
        const tag = node.tag_name;
        if ((eqIgnoreCase(tag, "AUDIO") || eqIgnoreCase(tag, "VIDEO") ||
            eqIgnoreCase(tag, "DETAILS") || isContentEditable(node)) && !hasTabIndex(node)) {
            return 0;
        }
    }
    return node.tab_index;
}

fn getSortOrderTabIndex(tree: *const DomTree, node_id: usize, is_scope: bool): i32 {
    const ti = getTabIndex(tree, node_id);
    if (ti < 0 && is_scope && !hasTabIndex(tree.get(node_id))) return 0;
    return ti;
}

fn isInput(node: *const DomNode): bool {
    return eqIgnoreCase(node.tag_name, "INPUT");
}

fn isHiddenInput(node: *const DomNode): bool {
    return isInput(node) && eqIgnoreCase(node.input_type, "hidden");
}

fn isRadio(node: *const DomNode): bool {
    return isInput(node) && eqIgnoreCase(node.input_type, "radio");
}

fn isDetailsWithSummary(tree: *const DomTree, node_id: usize): bool {
    const node = tree.get(node_id);
    if (!eqIgnoreCase(node.tag_name, "DETAILS")) return false;
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        if (eqIgnoreCase(tree.get(node.children.items[i]).tag_name, "SUMMARY")) return true;
    }
    return false;
}

fn findCheckedRadioInSubtree(tree: *const DomTree, root_id: usize, name: []const u8, form_id: usize?): usize? {
    const node = tree.get(root_id);
    if (isRadio(node) && std.mem.eql(u8, node.name_attr, name) && node.checked && node.form_id == form_id) {
        return root_id;
    }
    let i: usize = 0;
    while (i < node.children.items.len) : (i += 1) {
        if (found := findCheckedRadioInSubtree(tree, node.children.items[i], name, form_id)) return found;
    }
    return null;
}

fn isTabbableRadio(tree: *const DomTree, node_id: usize): bool {
    const node = tree.get(node_id);
    if (node.name_attr.len == 0) return true;
    const scope_root = node.form_id ?? tree.getRootNode(node_id);
    if (checked_id := findCheckedRadioInSubtree(tree, scope_root, node.name_attr, node.form_id)) {
        return checked_id == node_id;
    }
    return true;
}

fn isNonTabbableRadio(tree: *const DomTree, node_id: usize): bool {
    return isRadio(tree.get(node_id)) && !isTabbableRadio(tree, node_id);
}

fn isZeroArea(node: *const DomNode): bool {
    return node.rect_width == 0.0 && node.rect_height == 0.0;
}

fn isHidden(tree: *const DomTree, node_id: usize, options: TabbableOptions): bool {
    const node = tree.get(node_id);
    if (options.display_check == DisplayCheck.FullNative) {
        if (vis := node.check_visibility_result) return !vis;
    }
    if (node.visibility == Visibility.Hidden || node.visibility == Visibility.Collapse) return true;
    if (isInsideClosedDetails(tree, node_id)) return true;

    if (options.display_check == DisplayCheck.Full ||
        options.display_check == DisplayCheck.FullNative ||
        options.display_check == DisplayCheck.LegacyFull) {
        if (options.get_shadow_root) {
            let cur: usize? = node_id;
            while (cid := cur) {
                const c = tree.get(cid);
                const parent_id = c.parent;
                const root_id = tree.getRootNode(cid);
                if (pid := parent_id) {
                    const p = tree.get(pid);
                    if (p.shadow_root == null && p.undisclosed_shadow) {
                        return isZeroArea(c);
                    }
                }
                if (slot_id := c.assigned_slot) {
                    cur = slot_id;
                } else if (parent_id == null && root_id != cid && tree.get(root_id).shadow_host != null) {
                    cur = tree.get(root_id).shadow_host;
                } else {
                    cur = parent_id;
                }
            }
        }
        if (node.is_connected) return node.client_rect_count == 0;
        if (options.display_check != DisplayCheck.LegacyFull) return true;
    } else if (options.display_check == DisplayCheck.NonZeroArea) {
        return isZeroArea(node);
    }
    return false;
}

fn isInsideDisabledFieldsetAncestor(tree: *const DomTree, fieldset_id: usize): bool {
    let cur = tree.get(fieldset_id).parent;
    while (pid := cur) {
        const p = tree.get(pid);
        if (eqIgnoreCase(p.tag_name, "FIELDSET") && p.disabled) return true;
        cur = p.parent;
    }
    return false;
}

fn isDisabledFromFieldset(tree: *const DomTree, node_id: usize): bool {
    const tag = tree.get(node_id).tag_name;
    if (!eqIgnoreCase(tag, "INPUT") && !eqIgnoreCase(tag, "BUTTON") &&
        !eqIgnoreCase(tag, "SELECT") && !eqIgnoreCase(tag, "TEXTAREA")) {
        return false;
    }
    let cur = tree.get(node_id).parent;
    while (pid := cur) {
        const p = tree.get(pid);
        if (eqIgnoreCase(p.tag_name, "FIELDSET") && p.disabled) {
            let i: usize = 0;
            while (i < p.children.items.len) : (i += 1) {
                const child_id = p.children.items[i];
                if (eqIgnoreCase(tree.get(child_id).tag_name, "LEGEND")) {
                    if (isInsideDisabledFieldsetAncestor(tree, pid)) return true;
                    return !tree.contains(child_id, node_id);
                }
            }
            return true;
        }
        cur = p.parent;
    }
    return false;
}

fn isNodeMatchingSelectorFocusable(tree: *const DomTree, options: TabbableOptions, node_id: usize): bool {
    const node = tree.get(node_id);
    if (node.disabled || isHiddenInput(node) || isHidden(tree, node_id, options) ||
        isDetailsWithSummary(tree, node_id) || isDisabledFromFieldset(tree, node_id)) {
        return false;
    }
    return true;
}

fn isNodeMatchingSelectorTabbable(tree: *const DomTree, options: TabbableOptions, node_id: usize): bool {
    if (isNonTabbableRadio(tree, node_id) || getTabIndex(tree, node_id) < 0 ||
        !isNodeMatchingSelectorFocusable(tree, options, node_id)) {
        return false;
    }
    return true;
}

fn isShadowRootTabbable(tree: *const DomTree, host_id: usize): bool {
    if (raw := tree.get(host_id).getAttr("tabindex")) {
        if (ti := parseInt10(raw)) return ti >= 0;
    }
    return true;
}

struct CandidateEntry {
    is_scope: bool,
    node_id: usize,
    children: []CandidateEntry,

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.is_scope) {
            let i: usize = 0;
            while (i < _.children.len) : (i += 1) _.children[i].deinit(allocator);
            unsafe { allocator.free(_.children); }
        }
    }
}

fn collectLightDomCandidates(
    allocator: std.mem.Allocator,
    tree: *const DomTree,
    node_id: usize,
    include_self: bool,
    tabbable_only: bool,
    options: TabbableOptions,
    out: *std.ArrayList(CandidateEntry),
): !void {
    if (isInert(tree, node_id, false)) return;
    if (include_self) {
        if (matchesCandidateSelector(tree, node_id, !tabbable_only)) {
            const ok = if (tabbable_only)
                isNodeMatchingSelectorTabbable(tree, options, node_id)
            else
                isNodeMatchingSelectorFocusable(tree, options, node_id);
            if (ok) {
                try out.append(allocator, CandidateEntry{ is_scope: false, node_id: node_id, children: &.{} });
            }
        }
    }
    const children = tree.get(node_id).children.items;
    let i: usize = 0;
    while (i < children.len) : (i += 1) {
        try collectLightDomCandidates(allocator, tree, children[i], true, tabbable_only, options, out);
    }
}

fn collectShadowCandidates(
    allocator: std.mem.Allocator,
    tree: *const DomTree,
    roots: []const usize,
    include_container: bool,
    tabbable_only: bool,
    flatten: bool,
    options: TabbableOptions,
): ![]CandidateEntry {
    let result: std.ArrayList(CandidateEntry) = .empty;
    let stack = ManagedVec<usize>.init(allocator);
    let ri: usize = roots.len;
    while (ri > 0) {
        ri -= 1;
        try stack.push(roots[ri]);
    }
    while (stack.items.len > 0) {
        const cur_id = stack.pop().?;
        if (isInert(tree, cur_id, false)) continue;
        const node = tree.get(cur_id);
        if (eqIgnoreCase(node.tag_name, "SLOT")) {
            const slot_content = if (node.assigned_elements.items.len > 0) node.assigned_elements.items else node.children.items;
            const nested = try collectShadowCandidates(allocator, tree, slot_content, true, tabbable_only, flatten, options);
            if (flatten) {
                let ni: usize = 0;
                while (ni < nested.len) : (ni += 1) try result.append(allocator, nested[ni]);
                unsafe { allocator.free(nested); }
            } else {
                try result.append(allocator, CandidateEntry{ is_scope: true, node_id: cur_id, children: nested });
            }
        } else {
            let is_root_elem = false;
            let k: usize = 0;
            while (k < roots.len) : (k += 1) { if (roots[k] == cur_id) { is_root_elem = true; break; } }
            if ((include_container || !is_root_elem) && matchesCandidateSelector(tree, cur_id, !tabbable_only)) {
                const ok = if (tabbable_only)
                    isNodeMatchingSelectorTabbable(tree, options, cur_id)
                else
                    isNodeMatchingSelectorFocusable(tree, options, cur_id);
                if (ok) try result.append(allocator, CandidateEntry{ is_scope: false, node_id: cur_id, children: &.{} });
            }
            const has_shadow = node.shadow_root != null || node.undisclosed_shadow;
            const shadow_ok = has_shadow &&
                (if (sr := node.shadow_root) !isInert(tree, sr, false) else true) &&
                (!tabbable_only || isShadowRootTabbable(tree, cur_id));
            if (shadow_ok) {
                const shadow_children = if (sr := node.shadow_root) tree.get(sr).children.items else node.children.items;
                const nested = try collectShadowCandidates(allocator, tree, shadow_children, true, tabbable_only, flatten, options);
                if (flatten) {
                    let ni: usize = 0;
                    while (ni < nested.len) : (ni += 1) try result.append(allocator, nested[ni]);
                    unsafe { allocator.free(nested); }
                } else {
                    try result.append(allocator, CandidateEntry{ is_scope: true, node_id: cur_id, children: nested });
                }
            } else {
                let ci: usize = node.children.items.len;
                while (ci > 0) {
                    ci -= 1;
                    try stack.push(node.children.items[ci]);
                }
            }
        }
    }
    return try result.toOwnedSlice(allocator);
}

struct OrderedSlot {
    document_order: usize,
    tab_index: i32,
    ids: []usize,
}

fn sortOrderedSlots(items: []OrderedSlot) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const swap = if (prev.tab_index == key.tab_index)
                prev.document_order > key.document_order
            else
                prev.tab_index > key.tab_index;
            if (!swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

fn sortByOrder(allocator: std.mem.Allocator, tree: *const DomTree, entries: []const CandidateEntry): ![]usize {
    let regular: std.ArrayList(usize) = .empty;
    defer regular.deinit(allocator);
    let ordered = ManagedVec<OrderedSlot>.init(allocator);
    defer {
        let oi: usize = 0;
        while (oi < ordered.items.len) : (oi += 1) unsafe { allocator.free(ordered.items[oi].ids); }
        ordered.deinit();
    }

    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        const item = entries[i];
        const ti = getSortOrderTabIndex(tree, item.node_id, item.is_scope);
        if (ti == 0) {
            if (item.is_scope) {
                const sub = try sortByOrder(allocator, tree, item.children);
                defer { unsafe { allocator.free(sub); } }
                try regular.appendSlice(allocator, sub);
            } else {
                try regular.append(allocator, item.node_id);
            }
        } else {
            let sub_ids: []usize = undefined;
            if (item.is_scope) {
                sub_ids = try sortByOrder(allocator, tree, item.children);
            } else {
                sub_ids = try unsafe { allocator.alloc(usize, 1) };
                sub_ids[0] = item.node_id;
            }
            try ordered.push(OrderedSlot{ document_order: i, tab_index: ti, ids: sub_ids });
        }
    }

    sortOrderedSlots(ordered.items);
    let final_list: std.ArrayList(usize) = .empty;
    let oi: usize = 0;
    while (oi < ordered.items.len) : (oi += 1) {
        try final_list.appendSlice(allocator, ordered.items[oi].ids);
    }
    try final_list.appendSlice(allocator, regular.items);
    return try final_list.toOwnedSlice(allocator);
}

pub fn tabbable(allocator: std.mem.Allocator, tree: *const DomTree, container_id: usize, options: TabbableOptions): ![]usize {
    if (options.get_shadow_root) {
        const roots: [1]usize = [ container_id ];
        const entries = try collectShadowCandidates(allocator, tree, &roots, options.include_container, true, false, options);
        defer {
            let i: usize = 0;
            while (i < entries.len) : (i += 1) entries[i].deinit(allocator);
            unsafe { allocator.free(entries); }
        }
        return try sortByOrder(allocator, tree, entries);
    }
    if (isInert(tree, container_id, true)) return try unsafe { allocator.alloc(usize, 0) };
    let entries: std.ArrayList(CandidateEntry) = .empty;
    defer entries.deinit(allocator);
    try collectLightDomCandidates(allocator, tree, container_id, options.include_container, true, options, &entries);
    return try sortByOrder(allocator, tree, entries.items);
}

pub fn focusable(allocator: std.mem.Allocator, tree: *const DomTree, container_id: usize, options: TabbableOptions): ![]usize {
    if (options.get_shadow_root) {
        const roots: [1]usize = [ container_id ];
        const entries = try collectShadowCandidates(allocator, tree, &roots, options.include_container, false, true, options);
        defer { unsafe { allocator.free(entries); } }
        let out = try unsafe { allocator.alloc(usize, entries.len) };
        let i: usize = 0;
        while (i < entries.len) : (i += 1) out[i] = entries[i].node_id;
        return out;
    }
    if (isInert(tree, container_id, true)) return try unsafe { allocator.alloc(usize, 0) };
    let entries: std.ArrayList(CandidateEntry) = .empty;
    defer entries.deinit(allocator);
    try collectLightDomCandidates(allocator, tree, container_id, options.include_container, false, options, &entries);
    let out = try unsafe { allocator.alloc(usize, entries.items.len) };
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) out[i] = entries.items[i].node_id;
    return out;
}

pub fn isTabbable(tree: *const DomTree, node_id: usize, options: TabbableOptions): bool {
    if (!matchesCandidateSelector(tree, node_id, false) || isInInertFlatTree(tree, node_id)) return false;
    return isNodeMatchingSelectorTabbable(tree, options, node_id);
}

pub fn isFocusable(tree: *const DomTree, node_id: usize, options: TabbableOptions): bool {
    if (!matchesCandidateSelector(tree, node_id, true) || isInInertFlatTree(tree, node_id)) return false;
    return isNodeMatchingSelectorFocusable(tree, options, node_id);
}
