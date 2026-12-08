// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
import { NODE_TYPE_ELEMENT, NODE_TYPE_DOCUMENT_FRAGMENT, CANDIDATE_SELECTORS, Visibility, Attr, DomNode, DomTree, isNaturallyFocusableTag, parseInt10, isInert, isActiveModalDialog, isInInertFlatTree, isContentEditable, hasTabIndex, isFirstSummaryOfDetails, isInsideClosedDetails, matchesCandidateSelector } from "./dom.cp";
export enum DisplayCheck {
    Full,
    FullNative,
    LegacyFull,
    NonZeroArea,
    None
}

export class TabbableOptions {
    include_container: bool,
    display_check: DisplayCheck,
    get_shadow_root: bool,
}

export fn getTabIndex(tree: &DomTree, node_id: usize): i32;
export fn getSortOrderTabIndex(tree: &DomTree, node_id: usize, is_scope: bool): i32;
export fn isInput(node: &DomNode): bool;
export fn isHiddenInput(node: &DomNode): bool;
export fn isRadio(node: &DomNode): bool;
export fn isDetailsWithSummary(tree: &DomTree, node_id: usize): bool;
export fn findCheckedRadioInSubtree(tree: &DomTree, root_id: usize, name: &[]u8, form_id: usize?): usize?;
export fn isTabbableRadio(tree: &DomTree, node_id: usize): bool;
export fn isNonTabbableRadio(tree: &DomTree, node_id: usize): bool;
export fn isZeroArea(node: &DomNode): bool;
export fn isHidden(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;
export fn isInsideDisabledFieldsetAncestor(tree: &DomTree, fieldset_id: usize): bool;
export fn isDisabledFromFieldset(tree: &DomTree, node_id: usize): bool;
export fn isNodeMatchingSelectorFocusable(tree: &DomTree, options: TabbableOptions, node_id: usize): bool;
export fn isNodeMatchingSelectorTabbable(tree: &DomTree, options: TabbableOptions, node_id: usize): bool;
export fn isShadowRootTabbable(tree: &DomTree, host_id: usize): bool;
export class CandidateEntry {
    is_scope: bool,
    node_id: usize,
    children: []CandidateEntry,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn collectLightDomCandidates(allocator: std.mem.Allocator, tree: &DomTree, node_id: usize, include_self: bool, tabbable_only: bool, options: TabbableOptions, out: &mut std.ArrayList(CandidateEntry)): !void;
export fn collectShadowCandidates(allocator: std.mem.Allocator, tree: &DomTree, roots: &[]usize, include_container: bool, tabbable_only: bool, flatten: bool, options: TabbableOptions): ![]CandidateEntry;
export class OrderedSlot {
    document_order: usize,
    tab_index: i32,
    ids: []usize,
}

export fn sortOrderedSlots(items: []OrderedSlot);
export fn sortByOrder(allocator: std.mem.Allocator, tree: &DomTree, entries: &[]CandidateEntry): ![]usize;
export fn tabbable(allocator: std.mem.Allocator, tree: &DomTree, container_id: usize, options: TabbableOptions): ![]usize;
export fn focusable(allocator: std.mem.Allocator, tree: &DomTree, container_id: usize, options: TabbableOptions): ![]usize;
export fn isTabbable(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;
export fn isFocusable(tree: &DomTree, node_id: usize, options: TabbableOptions): bool;
