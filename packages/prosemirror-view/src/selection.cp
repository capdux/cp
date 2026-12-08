const std = @import("std");
import {
    EditorState,
    Selection,
    SelectionKind,
    textSelectionCreate,
    nodeSelectionCreate,
    allSelectionCreate,
    selectionFrom,
    selectionTo,
    selectionEmpty,
    selectionEq,
    docTextSlice,
} from "prosemirror-state";
import { DomTree, DOM_NONE } from "./dom";
import { ViewTree } from "./viewdesc";

pub const DOMSelectionRange = struct {
    pub anchorNode: u32,
    pub anchorOffset: usize,
    pub focusNode: u32,
    pub focusOffset: usize,

    pub fn isCollapsed(): bool {
        return _.anchorNode == _.focusNode && _.anchorOffset == _.focusOffset;
    }

    pub fn eq(other: DOMSelectionRange): bool {
        return _.anchorNode == other.anchorNode &&
            _.anchorOffset == other.anchorOffset &&
            _.focusNode == other.focusNode &&
            _.focusOffset == other.focusOffset;
    }
};

pub fn hasFocusAndSelection(dom: *const DomTree): bool {
    if (dom.activeElementId == DOM_NONE) return false;
    if (!dom.contains(dom.rootId, dom.activeElementId)) return false;
    return dom.hasSelection && dom.contains(dom.rootId, dom.anchorNodeId) && dom.contains(dom.rootId, dom.focusNodeId);
}

pub fn currentDOMSelection(dom: *const DomTree): DOMSelectionRange? {
    if (!dom.hasSelection) return null;
    return DOMSelectionRange{
        anchorNode: dom.anchorNodeId,
        anchorOffset: dom.anchorOffset,
        focusNode: dom.focusNodeId,
        focusOffset: dom.focusOffset,
    };
}

/// Converts the current DOM selection into a ProseMirror `Selection`.
pub fn selectionFromDOM(
    dom: *const DomTree,
    viewTree: *const ViewTree,
    state: *const EditorState,
    origin: ([]const u8)?,
): Selection? {
    * = origin;
    if (!dom.hasSelection) return null;
    if (!dom.contains(dom.rootId, dom.anchorNodeId) || !dom.contains(dom.rootId, dom.focusNodeId)) {
        return null;
    }

    const anchorPos = viewTree.posFromDOM(dom, dom.anchorNodeId, dom.anchorOffset, 0);
    const headPos = viewTree.posFromDOM(dom, dom.focusNodeId, dom.focusOffset, 0);
    const maxLen = docTextSlice(&state.doc).len;
    const clampedAnchor = @min(anchorPos, maxLen);
    const clampedHead = @min(headPos, maxLen);

    return textSelectionCreate(&state.doc, clampedAnchor, clampedHead);
}

/// Synchronizes `state.selection` back onto the DOM tree & manages `.ProseMirror-selectednode`.
pub fn selectionToDOM(
    dom: *DomTree,
    viewTree: *const ViewTree,
    state: *const EditorState,
    force: bool,
): !bool {
    const sel = state.selection;
    try syncNodeSelection(dom, viewTree, &sel);

    if (!force && !hasFocusAndSelection(dom)) {
        return false;
    }

    const anchorDom = viewTree.domFromPos(sel.anchor, 0);
    const headDom = viewTree.domFromPos(sel.head, 0);

    if (!force && dom.hasSelection) {
        const sameAnchor = dom.isEquivalentPosition(dom.anchorNodeId, dom.anchorOffset, anchorDom.nodeId, anchorDom.offset);
        const sameFocus = dom.isEquivalentPosition(dom.focusNodeId, dom.focusOffset, headDom.nodeId, headDom.offset);
        if (sameAnchor && sameFocus) {
            return false;
        }
    }

    dom.setSelection(anchorDom.nodeId, anchorDom.offset, headDom.nodeId, headDom.offset);
    return true;
}

/// Applies or clears `.ProseMirror-selectednode` class when selection is a `NodeSelection`.
pub fn syncNodeSelection(dom: *DomTree, viewTree: *const ViewTree, sel: *const Selection): !void {
    // Clear existing selectednode class across all DOM nodes
    let i: u32 = 0;
    while (i < dom.nodes.items.len) : (i += 1) {
        * = dom.removeClass(i, "ProseMirror-selectednode");
    }

    if (sel.kind == .Node) {
        const pos = viewTree.domFromPos(selectionFrom(sel.*), 1);
        if (pos.nodeId < dom.nodes.items.len) {
            try dom.addClass(pos.nodeId, "ProseMirror-selectednode");
        }
    }
}

/// Checks if the DOM selection is in sync with `state.selection`.
pub fn anchorInRightPlace(dom: *const DomTree, viewTree: *const ViewTree, state: *const EditorState): bool {
    if (!dom.hasSelection) return false;
    const expected = viewTree.domFromPos(state.selection.anchor, 0);
    return dom.isEquivalentPosition(dom.anchorNodeId, dom.anchorOffset, expected.nodeId, expected.offset);
}

pub fn selectionBetween(state: *const EditorState, anchor: usize, head: usize, bias: i32): Selection {
    * = bias;
    const maxLen = docTextSlice(&state.doc).len;
    return textSelectionCreate(&state.doc, @min(anchor, maxLen), @min(head, maxLen));
}

pub fn selectAllInState(state: *const EditorState): Selection {
    return allSelectionCreate(&state.doc);
}

pub fn selectNodeAt(state: *const EditorState, pos: usize): Selection {
    return nodeSelectionCreate(&state.doc, pos);
}

pub fn isSelectionSynced(dom: *const DomTree, viewTree: *const ViewTree, state: *const EditorState): bool {
    const domSelOpt = selectionFromDOM(dom, viewTree, state, null);
    if (domSelOpt == null) return false;
    return selectionEq(domSelOpt.?, state.selection);
}

pub fn selectionRangeLen(sel: *const Selection): usize {
    if (selectionEmpty(sel.*)) return 0;
    return selectionTo(sel.*) - selectionFrom(sel.*);
}
