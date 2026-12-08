const std = @import("std");
import { EditorState, selectionFrom, selectionTo, selectionEmpty } from "prosemirror-state";
import { DomTree, DomPosition, DOM_NONE } from "./dom";
import { ViewTree } from "./viewdesc";
import { BrowserInfo } from "./browser";
import { MutationRecord } from "./domobserver";

pub const DiffOpKind = enum(u8) {
    equal = 0,
    insert = 1,
    delete = 2,
    replace = 3,
};

pub const DiffSegment = struct {
    pub kind: DiffOpKind,
    pub oldStart: usize,
    pub oldEnd: usize,
    pub newStart: usize,
    pub newEnd: usize,

    pub fn oldLen(): usize {
        return _.oldEnd - _.oldStart;
    }

    pub fn newLen(): usize {
        return _.newEnd - _.newStart;
    }
};

pub const DiffScript = struct {
    pub segments: [3]DiffSegment,
    pub count: usize,
    pub identical: bool,

    pub fn activeSegments(): []const DiffSegment {
        return _.segments[0.._.count];
    }
};

/// Decomposes `(oldText, newText)` into up to 3 segments: leading equal prefix,
/// middle change (insert / delete / replace), and trailing equal suffix.
pub fn computeDiffScript(oldText: []const u8, newText: []const u8): DiffScript {
    let script = DiffScript{
        segments: undefined,
        count: 0,
        identical: false,
    };

    if (std.mem.eql(u8, oldText, newText)) {
        script.identical = true;
        if (oldText.len > 0) {
            script.segments[0] = DiffSegment{
                kind: .equal,
                oldStart: 0,
                oldEnd: oldText.len,
                newStart: 0,
                newEnd: newText.len,
            };
            script.count = 1;
        }
        return script;
    }

    let prefix: usize = 0;
    const minLen = @min(oldText.len, newText.len);
    while (prefix < minLen && oldText[prefix] == newText[prefix]) : (prefix += 1) {}

    let oldEnd = oldText.len;
    let newEnd = newText.len;
    while (oldEnd > prefix && newEnd > prefix && oldText[oldEnd - 1] == newText[newEnd - 1]) {
        oldEnd -= 1;
        newEnd -= 1;
    }

    if (prefix > 0) {
        script.segments[script.count] = DiffSegment{
            kind: .equal,
            oldStart: 0,
            oldEnd: prefix,
            newStart: 0,
            newEnd: prefix,
        };
        script.count += 1;
    }

    const midKind: DiffOpKind = if (oldEnd == prefix)
        .insert
    else if (newEnd == prefix)
        .delete
    else
        .replace;
    script.segments[script.count] = DiffSegment{
        kind: midKind,
        oldStart: prefix,
        oldEnd: oldEnd,
        newStart: prefix,
        newEnd: newEnd,
    };
    script.count += 1;

    if (oldEnd < oldText.len) {
        script.segments[script.count] = DiffSegment{
            kind: .equal,
            oldStart: oldEnd,
            oldEnd: oldText.len,
            newStart: newEnd,
            newEnd: newText.len,
        };
        script.count += 1;
    }

    return script;
}

pub const SelectionRestorePlan = struct {
    pub anchorDom: DomPosition,
    pub headDom: DomPosition,
    pub isBackward: bool,
    pub isCollapsed: bool,
    pub needsForcedSync: bool,
    pub needsExtendWorkaround: bool,
};

/// Computes how `state.selection` should be restored to the DOM taking browser
/// quirks (Safari backward selection, IE/Edge extend, empty selection) into account.
pub fn planSelectionRestore(
    dom: *const DomTree,
    vt: *const ViewTree,
    state: *const EditorState,
    browser: BrowserInfo,
    force: bool,
): SelectionRestorePlan {
    const sel = state.selection;
    const anchorDom = vt.domFromPos(sel.anchor, 0);
    const headDom = vt.domFromPos(sel.head, 0);
    const isBackward = sel.anchor > sel.head;
    const isCollapsed = selectionEmpty(sel);

    let alreadySynced = false;
    if (dom.hasSelection) {
        const sameA = dom.isEquivalentPosition(dom.anchorNodeId, dom.anchorOffset, anchorDom.nodeId, anchorDom.offset);
        const sameF = dom.isEquivalentPosition(dom.focusNodeId, dom.focusOffset, headDom.nodeId, headDom.offset);
        alreadySynced = sameA && sameF;
    }

    return SelectionRestorePlan{
        anchorDom: anchorDom,
        headDom: headDom,
        isBackward: isBackward,
        isCollapsed: isCollapsed,
        needsForcedSync: force || !alreadySynced,
        needsExtendWorkaround: isBackward && (browser.safari || browser.ie),
    };
}

/// Detects whether a DOM edit typed over a previously non-empty selection.
pub fn detectTypeOverSelection(
    oldText: []const u8,
    newText: []const u8,
    selFrom: usize,
    selTo: usize,
): bool {
    if (selFrom >= selTo || selTo > oldText.len) return false;
    const removedLen = selTo - selFrom;
    if (newText.len + removedLen < oldText.len) return false;
    if (!std.mem.eql(u8, oldText[0..selFrom], newText[0..@min(selFrom, newText.len)])) {
        return false;
    }
    const suffixLen = oldText.len - selTo;
    if (suffixLen > newText.len) return false;
    return std.mem.eql(u8, oldText[selTo..], newText[(newText.len - suffixLen)..]);
}

pub const DocRange = struct {
    pub from: usize,
    pub to: usize,
};

/// Maps a mutated DOM node range `[minDomId, maxDomId]` back to the enclosing
/// document range `[from, to]`.
pub fn resolveDomChangeRange(
    dom: *const DomTree,
    vt: *const ViewTree,
    minDomId: u32,
    maxDomId: u32,
    docLen: usize,
): DocRange {
    if (minDomId == DOM_NONE) {
        return DocRange{ from: 0, to: docLen };
    }
    const startPos = @min(vt.posFromDOM(dom, minDomId, 0, -1), docLen);
    const endNodeSize = if (n := dom.getNode(maxDomId)) n.nodeSize() else 0;
    const endPos = @min(vt.posFromDOM(dom, maxDomId, endNodeSize, 1), docLen);
    return DocRange{
        from: @min(startPos, endPos),
        to: @max(startPos, endPos),
    };
}

/// Returns true if a DOM mutation occurred inside an ignored widget, trailing `<br>`,
/// or non-editable subtree.
pub fn isIgnorableDomMutation(dom: *const DomTree, rec: MutationRecord): bool {
    if (rec.kind == .selection) return false;
    let cur = rec.targetId;
    while (cur != DOM_NONE && cur < dom.nodes.items.len) {
        const node = dom.nodes.items[cur];
        if (node.hasClass("ProseMirror-widget") || node.hasClass("ProseMirror-trailingBreak")) {
            return true;
        }
        if (ce := node.getAttr("contenteditable")) {
            if (std.mem.eql(u8, ce, "false")) return true;
        }
        cur = node.parentId;
    }
    return false;
}
