const std = @import("std");
import {
    EditorState,
    Transaction,
    stateTr,
    trSetSelection,
    trDeleteSelection,
    trScrollIntoView,
    textSelectionCreate,
    selectionFrom,
    selectionTo,
    selectionEmpty,
    docTextSlice,
} from "prosemirror-state";
import { BrowserInfo } from "./browser";

pub const KeyCaptureResult = struct {
    pub handled: bool,
    pub tr: Transaction?,
    pub preventDefault: bool,

    pub static fn unhandled(): KeyCaptureResult {
        return KeyCaptureResult{ handled: false, tr: null, preventDefault: false };
    }

    pub static fn captured(tr: Transaction): KeyCaptureResult {
        return KeyCaptureResult{ handled: true, tr: tr, preventDefault: true };
    }
};

pub const KeyMods = struct {
    pub ctrl: bool = false,
    pub meta: bool = false,
    pub alt: bool = false,
    pub shift: bool = false,

    pub fn hasMod(browser: BrowserInfo): bool {
        return if (browser.mac || browser.ios) _.meta else _.ctrl;
    }

    pub fn hasAnyNonShift(): bool {
        return _.ctrl || _.meta || _.alt;
    }
};

/// Finds the next word boundary when moving left (`dir < 0`) or right (`dir > 0`).
pub fn findWordBoundary(text: []const u8, pos: usize, dir: i32): usize {
    if (dir < 0) {
        if (pos == 0) return 0;
        let i = pos;
        while (i > 0 && isWordSpace(text[i - 1])) : (i -= 1) {}
        while (i > 0 && !isWordSpace(text[i - 1])) : (i -= 1) {}
        return i;
    } else {
        let i = pos;
        while (i < text.len && isWordSpace(text[i])) : (i += 1) {}
        while (i < text.len && !isWordSpace(text[i])) : (i += 1) {}
        return i;
    }
}

fn isWordSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/// Handles horizontal arrow key navigation (`ArrowLeft` / `ArrowRight`) with
/// Shift selection extension and word/line jump modifiers.
pub fn selectHorizontally(
    state: *const EditorState,
    dir: i32,
    mods: KeyMods,
    browser: BrowserInfo,
    timeMs: u64,
): !KeyCaptureResult {
    const text = docTextSlice(&state.doc);
    const sel = state.selection;
    let nextHead: usize = sel.head;

    if (!mods.shift && !selectionEmpty(sel)) {
        nextHead = if (dir < 0) selectionFrom(sel) else selectionTo(sel);
    } else if (mods.meta && browser.mac) {
        nextHead = if (dir < 0) 0 else text.len;
    } else if ((mods.alt && browser.mac) || (mods.ctrl && !browser.mac)) {
        nextHead = findWordBoundary(text, sel.head, dir);
    } else {
        if (dir < 0) {
            nextHead = if (sel.head > 0) sel.head - 1 else 0;
        } else {
            nextHead = if (sel.head < text.len) sel.head + 1 else text.len;
        }
    }

    const nextAnchor = if (mods.shift) sel.anchor else nextHead;
    if (nextAnchor == sel.anchor && nextHead == sel.head) {
        return KeyCaptureResult.unhandled();
    }

    let tr = stateTr(state, @as(i64, @intCast(timeMs)));
    try trSetSelection(&tr, textSelectionCreate(&tr.doc, nextAnchor, nextHead));
    trScrollIntoView(&tr);
    return KeyCaptureResult.captured(tr);
}

/// Handles vertical arrow key navigation (`ArrowUp` / `ArrowDown`) across lines.
pub fn selectVertically(
    state: *const EditorState,
    dir: i32,
    mods: KeyMods,
    timeMs: u64,
): !KeyCaptureResult {
    const text = docTextSlice(&state.doc);
    const sel = state.selection;
    let nextHead: usize = sel.head;

    if (dir < 0) {
        // Find start of current line, then move to previous line
        let lineStart = sel.head;
        while (lineStart > 0 && text[lineStart - 1] != '\n') : (lineStart -= 1) {}
        if (lineStart == 0) {
            nextHead = 0;
        } else {
            const col = sel.head - lineStart;
            const prevLineEnd = lineStart - 1;
            let prevLineStart = prevLineEnd;
            while (prevLineStart > 0 && text[prevLineStart - 1] != '\n') : (prevLineStart -= 1) {}
            const prevLineLen = prevLineEnd - prevLineStart;
            nextHead = prevLineStart + @min(col, prevLineLen);
        }
    } else {
        let lineStart = sel.head;
        while (lineStart > 0 && text[lineStart - 1] != '\n') : (lineStart -= 1) {}
        const col = sel.head - lineStart;
        let lineEnd = sel.head;
        while (lineEnd < text.len && text[lineEnd] != '\n') : (lineEnd += 1) {}
        if (lineEnd >= text.len) {
            nextHead = text.len;
        } else {
            const nextLineStart = lineEnd + 1;
            let nextLineEnd = nextLineStart;
            while (nextLineEnd < text.len && text[nextLineEnd] != '\n') : (nextLineEnd += 1) {}
            const nextLineLen = nextLineEnd - nextLineStart;
            nextHead = nextLineStart + @min(col, nextLineLen);
        }
    }

    const nextAnchor = if (mods.shift) sel.anchor else nextHead;
    if (nextAnchor == sel.anchor && nextHead == sel.head) {
        return KeyCaptureResult.unhandled();
    }

    let tr = stateTr(state, @as(i64, @intCast(timeMs)));
    try trSetSelection(&tr, textSelectionCreate(&tr.doc, nextAnchor, nextHead));
    trScrollIntoView(&tr);
    return KeyCaptureResult.captured(tr);
}

/// Handles `Backspace` (`dir < 0`) and `Delete` (`dir > 0`) transactions.
pub fn stopNativeHorizontalDelete(
    state: *const EditorState,
    dir: i32,
    mods: KeyMods,
    browser: BrowserInfo,
    timeMs: u64,
): !KeyCaptureResult {
    const text = docTextSlice(&state.doc);
    const sel = state.selection;
    let tr = stateTr(state, @as(i64, @intCast(timeMs)));

    if (!selectionEmpty(sel)) {
        trDeleteSelection(&tr);
        trScrollIntoView(&tr);
        return KeyCaptureResult.captured(tr);
    }

    if (dir < 0) {
        if (sel.head == 0) return KeyCaptureResult.unhandled();
        const delFrom = if ((mods.alt && browser.mac) || (mods.ctrl && !browser.mac))
            findWordBoundary(text, sel.head, -1)
        else
            sel.head - 1;
        try trSetSelection(&tr, textSelectionCreate(&tr.doc, delFrom, sel.head));
        trDeleteSelection(&tr);
        trScrollIntoView(&tr);
        return KeyCaptureResult.captured(tr);
    } else {
        if (sel.head >= text.len) return KeyCaptureResult.unhandled();
        const delTo = if ((mods.alt && browser.mac) || (mods.ctrl && !browser.mac))
            findWordBoundary(text, sel.head, 1)
        else
            sel.head + 1;
        try trSetSelection(&tr, textSelectionCreate(&tr.doc, sel.head, delTo));
        trDeleteSelection(&tr);
        trScrollIntoView(&tr);
        return KeyCaptureResult.captured(tr);
    }
}

/// Main keydown capture dispatcher matching ProseMirror's `captureKeyDown`.
pub fn captureKeyDown(
    state: *const EditorState,
    key: []const u8,
    keyCode: u32,
    mods: KeyMods,
    browser: BrowserInfo,
    timeMs: u64,
): !KeyCaptureResult {
    if (std.mem.eql(u8, key, "ArrowLeft") || keyCode == 37) {
        return selectHorizontally(state, -1, mods, browser, timeMs);
    }
    if (std.mem.eql(u8, key, "ArrowRight") || keyCode == 39) {
        return selectHorizontally(state, 1, mods, browser, timeMs);
    }
    if (std.mem.eql(u8, key, "ArrowUp") || keyCode == 38) {
        return selectVertically(state, -1, mods, timeMs);
    }
    if (std.mem.eql(u8, key, "ArrowDown") || keyCode == 40) {
        return selectVertically(state, 1, mods, timeMs);
    }
    if (std.mem.eql(u8, key, "Backspace") || keyCode == 8) {
        return stopNativeHorizontalDelete(state, -1, mods, browser, timeMs);
    }
    if (std.mem.eql(u8, key, "Delete") || keyCode == 46) {
        return stopNativeHorizontalDelete(state, 1, mods, browser, timeMs);
    }
    if (std.mem.eql(u8, key, "Home") || keyCode == 36) {
        const text = docTextSlice(&state.doc);
        let lineStart = state.selection.head;
        while (lineStart > 0 && text[lineStart - 1] != '\n') : (lineStart -= 1) {}
        const anchor = if (mods.shift) state.selection.anchor else lineStart;
        let tr = stateTr(state, @as(i64, @intCast(timeMs)));
        try trSetSelection(&tr, textSelectionCreate(&tr.doc, anchor, lineStart));
        trScrollIntoView(&tr);
        return KeyCaptureResult.captured(tr);
    }
    if (std.mem.eql(u8, key, "End") || keyCode == 35) {
        const text = docTextSlice(&state.doc);
        let lineEnd = state.selection.head;
        while (lineEnd < text.len && text[lineEnd] != '\n') : (lineEnd += 1) {}
        const anchor = if (mods.shift) state.selection.anchor else lineEnd;
        let tr = stateTr(state, @as(i64, @intCast(timeMs)));
        try trSetSelection(&tr, textSelectionCreate(&tr.doc, anchor, lineEnd));
        trScrollIntoView(&tr);
        return KeyCaptureResult.captured(tr);
    }
    return KeyCaptureResult.unhandled();
}
