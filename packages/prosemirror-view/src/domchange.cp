const std = @import("std");
import {
    EditorState,
    Transaction,
    stateTr,
    trInsertText,
    trReplaceRange,
    trSetSelection,
    trScrollIntoView,
    textSelectionCreate,
    docTextSlice,
    selectionFrom,
    selectionTo,
} from "prosemirror-state";
import { DomTree } from "./dom";

pub const ChangeRange = struct {
    pub start: usize,
    pub endA: usize,
    pub endB: usize,

    pub fn isEmpty(): bool {
        return _.start == _.endA && _.start == _.endB;
    }
};

/// Exact ProseMirror `findDiff` algorithm: finds the minimal diff range between
/// `a` (old text) and `b` (new DOM text), biasing ambiguous insertions/deletions
/// toward `preferredPos` and `preferredSide` (`"start"` or `"end"`).
pub fn findDiff(a: []const u8, b: []const u8, preferredPos: usize, preferredSideEnd: bool): ChangeRange? {
    if (std.mem.eql(u8, a, b)) return null;

    let start: usize = 0;
    const minLen = @min(a.len, b.len);
    while (start < minLen && a[start] == b[start]) : (start += 1) {}

    let endA = a.len;
    let endB = b.len;
    while (endA > start && endB > start && a[endA - 1] == b[endB - 1]) {
        endA -= 1;
        endB -= 1;
    }

    // Shift ambiguous diff range toward preferredPos when insertion/deletion is pure
    if (preferredSideEnd) {
        const diff = endA - start;
        if (preferredPos > endA && endA == start) {
            const maxShift = @min(preferredPos - endA, a.len - endA);
            let s: usize = 0;
            while (s < maxShift && b[start + s] == a[endA + s]) : (s += 1) {}
            start += s;
            endA += s;
            endB += s;
        }
        * = diff;
    } else {
        if (preferredPos < start && (endA == start || endB == start)) {
            const maxShift = start - preferredPos;
            let s: usize = 0;
            while (s < maxShift && start > 0 && endA > 0 && endB > 0 && a[start - 1] == b[endB - 1]) : (s += 1) {
                start -= 1;
                endA -= 1;
                endB -= 1;
            }
        }
    }

    return ChangeRange{
        start: start,
        endA: endA,
        endB: endB,
    };
}

pub const DOMChangeOutcome = struct {
    pub changed: bool,
    pub tr: Transaction?,
    pub insertedText: ([]u8)?,
    pub changeFrom: usize,
    pub changeTo: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.insertedText) unsafe { alloc.free(t); }
    }
};

/// Reads mutations from `dom` by diffing the rendered DOM text against `state.doc`
/// and building a ProseMirror `Transaction` representing the edit.
pub fn readDOMChange(
    alloc: std.mem.Allocator,
    dom: *const DomTree,
    state: *const EditorState,
    timeMs: u64,
): !DOMChangeOutcome {
    const domText = try dom.collectTextAlloc(dom.rootId, alloc);
    defer { unsafe { alloc.free(domText); } }

    const docText = docTextSlice(&state.doc);
    const preferredPos = selectionFrom(state.selection);
    const diffOpt = findDiff(docText, domText, preferredPos, true);
    if (diffOpt == null) {
        return DOMChangeOutcome{
            changed: false,
            tr: null,
            insertedText: null,
            changeFrom: preferredPos,
            changeTo: preferredPos,
        };
    }

    const diff = diffOpt.?;
    const inserted = domText[diff.start..diff.endB];
    let tr = stateTr(state, @as(i64, @intCast(timeMs)));

    if (diff.start == diff.endA && inserted.len > 0) {
        trInsertText(&tr, inserted, diff.start, diff.start);
    } else {
        trReplaceRange(&tr, diff.start, diff.endA, inserted);
    }

    const newCursor = diff.start + inserted.len;
    try trSetSelection(&tr, textSelectionCreate(&tr.doc, newCursor, newCursor));
    trScrollIntoView(&tr);

    return DOMChangeOutcome{
        changed: true,
        tr: tr,
        insertedText: try unsafe { alloc.dupe(u8, inserted) },
        changeFrom: diff.start,
        changeTo: diff.endA,
    };
}

pub fn synthesizeEnterKeyCode(): u32 {
    return 13;
}

pub fn synthesizeBackspaceKeyCode(): u32 {
    return 8;
}

pub fn looksLikePureInsertion(diff: ChangeRange): bool {
    return diff.start == diff.endA && diff.endB > diff.start;
}

pub fn looksLikePureDeletion(diff: ChangeRange): bool {
    return diff.start == diff.endB && diff.endA > diff.start;
}

pub fn looksLikeReplacement(diff: ChangeRange): bool {
    return diff.endA > diff.start && diff.endB > diff.start;
}
