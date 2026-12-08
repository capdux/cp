const std = @import("std");
import {
    EditorState,
    Transaction,
    stateTr,
    trInsertText,
    trReplaceRange,
    trDeleteSelection,
    trSetSelection,
    trScrollIntoView,
    textSelectionCreate,
    docTextSlice,
    selectionFrom,
    selectionTo,
    selectionEmpty,
} from "prosemirror-state";
import { BrowserInfo } from "./browser";
import { findWordBoundary } from "./capturekeys";

pub const BeforeInputType = enum(u8) {
    insert_text = 0,
    insert_line_break = 1,
    insert_paragraph = 2,
    delete_content_backward = 3,
    delete_content_forward = 4,
    delete_word_backward = 5,
    delete_word_forward = 6,
    delete_soft_line_backward = 7,
    delete_soft_line_forward = 8,
    history_undo = 9,
    history_redo = 10,
    insert_from_paste = 11,
    insert_from_drop = 12,
    insert_composition_text = 13,
    other = 14,
};

pub fn parseBeforeInputType(raw: []const u8): BeforeInputType {
    if (std.mem.eql(u8, raw, "insertText")) return .insert_text;
    if (std.mem.eql(u8, raw, "insertLineBreak")) return .insert_line_break;
    if (std.mem.eql(u8, raw, "insertParagraph")) return .insert_paragraph;
    if (std.mem.eql(u8, raw, "deleteContentBackward")) return .delete_content_backward;
    if (std.mem.eql(u8, raw, "deleteContentForward")) return .delete_content_forward;
    if (std.mem.eql(u8, raw, "deleteWordBackward")) return .delete_word_backward;
    if (std.mem.eql(u8, raw, "deleteWordForward")) return .delete_word_forward;
    if (std.mem.eql(u8, raw, "deleteSoftLineBackward")) return .delete_soft_line_backward;
    if (std.mem.eql(u8, raw, "deleteSoftLineForward")) return .delete_soft_line_forward;
    if (std.mem.eql(u8, raw, "historyUndo")) return .history_undo;
    if (std.mem.eql(u8, raw, "historyRedo")) return .history_redo;
    if (std.mem.eql(u8, raw, "insertFromPaste")) return .insert_from_paste;
    if (std.mem.eql(u8, raw, "insertFromDrop")) return .insert_from_drop;
    if (std.mem.eql(u8, raw, "insertCompositionText")) return .insert_composition_text;
    return .other;
}

pub const BeforeInputResult = struct {
    pub handled: bool,
    pub tr: Transaction?,
    pub requestUndo: bool = false,
    pub requestRedo: bool = false,

    pub static fn ignored(): BeforeInputResult {
        return BeforeInputResult{ handled: false, tr: null };
    }

    pub static fn applied(tr: Transaction): BeforeInputResult {
        return BeforeInputResult{ handled: true, tr: tr };
    }
};

/// Translates W3C `beforeinput` `inputType` actions into ProseMirror `Transaction`s.
pub fn handleBeforeInputAction(
    state: *const EditorState,
    inputType: BeforeInputType,
    data: []const u8,
    browser: BrowserInfo,
    timeMs: u64,
): !BeforeInputResult {
    * = browser;
    const text = docTextSlice(&state.doc);
    const sel = state.selection;
    const startPos = selectionFrom(sel);
    const to = selectionTo(sel);

    switch (inputType) {
        .insert_text, .insert_from_paste, .insert_from_drop => {
            if (data.len == 0) return BeforeInputResult.ignored();
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (startPos == to) {
                trInsertText(&tr, data, startPos, to);
            } else {
                trReplaceRange(&tr, startPos, to, data);
            }
            const nextPos = startPos + data.len;
            try trSetSelection(&tr, textSelectionCreate(&tr.doc, nextPos, nextPos));
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .insert_line_break, .insert_paragraph => {
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (startPos == to) {
                trInsertText(&tr, "\n", startPos, to);
            } else {
                trReplaceRange(&tr, startPos, to, "\n");
            }
            const nextPos = startPos + 1;
            try trSetSelection(&tr, textSelectionCreate(&tr.doc, nextPos, nextPos));
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_content_backward => {
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (!selectionEmpty(sel)) {
                trDeleteSelection(&tr);
            } else if (startPos > 0) {
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, startPos - 1, startPos));
                trDeleteSelection(&tr);
            } else {
                return BeforeInputResult.ignored();
            }
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_content_forward => {
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (!selectionEmpty(sel)) {
                trDeleteSelection(&tr);
            } else if (to < text.len) {
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, to, to + 1));
                trDeleteSelection(&tr);
            } else {
                return BeforeInputResult.ignored();
            }
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_word_backward => {
            if (startPos == 0 && selectionEmpty(sel)) return BeforeInputResult.ignored();
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (!selectionEmpty(sel)) {
                trDeleteSelection(&tr);
            } else {
                const start = findWordBoundary(text, startPos, -1);
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, start, startPos));
                trDeleteSelection(&tr);
            }
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_word_forward => {
            if (to >= text.len && selectionEmpty(sel)) return BeforeInputResult.ignored();
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            if (!selectionEmpty(sel)) {
                trDeleteSelection(&tr);
            } else {
                const end = findWordBoundary(text, to, 1);
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, to, end));
                trDeleteSelection(&tr);
            }
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_soft_line_backward => {
            if (startPos == 0 && selectionEmpty(sel)) return BeforeInputResult.ignored();
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            let lineStart = startPos;
            while (lineStart > 0 && text[lineStart - 1] != '\n') : (lineStart -= 1) {}
            try trSetSelection(&tr, textSelectionCreate(&tr.doc, lineStart, to));
            trDeleteSelection(&tr);
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .delete_soft_line_forward => {
            if (to >= text.len && selectionEmpty(sel)) return BeforeInputResult.ignored();
            let tr = stateTr(state, @as(i64, @intCast(timeMs)));
            let lineEnd = to;
            while (lineEnd < text.len && text[lineEnd] != '\n') : (lineEnd += 1) {}
            try trSetSelection(&tr, textSelectionCreate(&tr.doc, startPos, lineEnd));
            trDeleteSelection(&tr);
            trScrollIntoView(&tr);
            return BeforeInputResult.applied(tr);
        },
        .history_undo => {
            return BeforeInputResult{ handled: true, tr: null, requestUndo: true, requestRedo: false };
        },
        .history_redo => {
            return BeforeInputResult{ handled: true, tr: null, requestUndo: false, requestRedo: true };
        },
        else => return BeforeInputResult.ignored(),
    }
}

/// Guards DOM selection visibility during transient DOM mutations / Safari focus transitions.
pub const SelectionGuard = struct {
    pub hidden: bool = false,
    pub hideCount: usize = 0,
    pub restoreCount: usize = 0,
    pub hiddenAtMs: u64 = 0,

    pub fn hide(*_, nowMs: u64) {
        if (_.hidden) return;
        _.hidden = true;
        _.hideCount += 1;
        _.hiddenAtMs = nowMs;
    }

    pub fn restore(*_) {
        if (!_.hidden) return;
        _.hidden = false;
        _.restoreCount += 1;
    }

    pub fn isExpired(nowMs: u64, timeoutMs: u64): bool {
        if (!_.hidden) return false;
        return nowMs >= _.hiddenAtMs + timeoutMs;
    }
};

/// Coordinates drag-and-drop position snapping, move-vs-copy mode, and hover throttling.
pub const DragDropController = struct {
    pub dragging: bool = false,
    pub sourceFrom: usize = 0,
    pub sourceTo: usize = 0,
    pub isMove: bool = true,
    pub lastHoverPos: usize? = null,
    pub lastHoverAtMs: u64 = 0,
    pub hoverThrottleMs: u64 = 50,

    pub fn beginDrag(*_, startPos: usize, to: usize, copyModifier: bool) {
        _.dragging = true;
        _.sourceFrom = startPos;
        _.sourceTo = to;
        _.isMove = !copyModifier;
        _.lastHoverPos = null;
    }

    pub fn updateDragOver(*_, candidatePos: usize, nowMs: u64): bool {
        if (!_.dragging) return false;
        if (_.lastHoverPos != null && _.lastHoverPos.? == candidatePos && nowMs < _.lastHoverAtMs + _.hoverThrottleMs) {
            return false;
        }
        _.lastHoverPos = candidatePos;
        _.lastHoverAtMs = nowMs;
        return true;
    }

    pub fn computeAdjustedInsertPos(rawDropPos: usize): usize {
        if (!_.dragging || !_.isMove) return rawDropPos;
        if (rawDropPos > _.sourceTo) {
            return rawDropPos - (_.sourceTo - _.sourceFrom);
        }
        if (rawDropPos > _.sourceFrom) {
            return _.sourceFrom;
        }
        return rawDropPos;
    }

    pub fn isDroppingInsideSource(rawDropPos: usize): bool {
        return _.dragging && rawDropPos >= _.sourceFrom && rawDropPos <= _.sourceTo;
    }

    pub fn endDrag(*_) {
        _.dragging = false;
        _.lastHoverPos = null;
    }
};
