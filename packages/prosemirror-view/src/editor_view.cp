const std = @import("std");
import {
    EditorState,
    Transaction,
    Selection,
    applyState,
    stateTr,
    trSetSelection,
    trInsertText,
    trReplaceRange,
    trDeleteSelection,
    trScrollIntoView,
    trScrolledIntoView,
    trDocChanged,
    textSelectionCreate,
    docTextSlice,
    selectionFrom,
    selectionTo,
    selectionEmpty,
} from "prosemirror-state";
import { BrowserInfo } from "./browser";
import { DomTree, DomPosition, DOM_NONE } from "./dom";
import { Decoration, DecorationSet } from "./decoration";
import { ViewTree } from "./viewdesc";
import * as domcoords from "./domcoords";
import {
    Coords,
    PosAtCoordsResult,
    ScrollMargin,
    ScrollDelta,
    TextblockDir,
    scrollRectIntoView,
} from "./domcoords";
import {
    selectionFromDOM,
    selectionToDOM,
    hasFocusAndSelection,
} from "./selection";
import {
    SerializedClipboard,
    serializeForClipboard,
    parseFromClipboard,
} from "./clipboard";
import { KeyMods, captureKeyDown } from "./capturekeys";
import { DOMObserver, MutationRecord } from "./domobserver";
import { readDOMChange } from "./domchange";
import { InputState, DOMEvent } from "./input";

pub const DispatchTransactionFn = *const fn (*EditorView, *Transaction) void;
pub const HandleKeyDownFn = *const fn (*EditorView, *DOMEvent) bool;
pub const HandleTextInputFn = *const fn (*EditorView, usize, usize, []const u8) bool;
pub const HandleClickFn = *const fn (*EditorView, usize, *DOMEvent) bool;
pub const HandlePasteFn = *const fn (*EditorView, *DOMEvent, []const u8) bool;
pub const HandleDropFn = *const fn (*EditorView, *DOMEvent, []const u8, bool) bool;
pub const EditableFn = *const fn (*const EditorState) bool;

pub const EditorProps = struct {
    pub editable: EditableFn? = null,
    pub editableStatic: bool = true,
    pub scrollThreshold: ScrollMargin = ScrollMargin.uniform(0.0),
    pub scrollMargin: ScrollMargin = ScrollMargin.uniform(5.0),
    pub dispatchTransaction: DispatchTransactionFn? = null,
    pub handleKeyDown: HandleKeyDownFn? = null,
    pub handleTextInput: HandleTextInputFn? = null,
    pub handleClick: HandleClickFn? = null,
    pub handleDoubleClick: HandleClickFn? = null,
    pub handleTripleClick: HandleClickFn? = null,
    pub handlePaste: HandlePasteFn? = null,
    pub handleDrop: HandleDropFn? = null,
    pub browser: BrowserInfo = BrowserInfo.defaultHost(),
};

pub const EditorView = struct {
    pub alloc: std.mem.Allocator,
    pub state: EditorState,
    pub props: EditorProps,
    pub dom: DomTree,
    pub viewTree: ViewTree,
    pub decorations: DecorationSet,
    pub observer: DOMObserver,
    pub input: InputState,
    pub focused: bool,
    pub destroyed: bool,
    pub dispatchCount: usize,
    pub updateStateCount: usize,
    pub lastScrollDelta: ScrollDelta,
    pub lastClipboard: SerializedClipboard?,

    pub static fn init(alloc: std.mem.Allocator, state: EditorState, props: EditorProps): !EditorView {
        let dom = try DomTree.init(alloc);
        errdefer dom.deinit();
        let viewTree = try ViewTree.init(alloc, &dom);
        errdefer viewTree.deinit();
        let decos = DecorationSet.empty(alloc);
        errdefer decos.deinit();

        try viewTree.syncFromDoc(&dom, &state.doc, &decos);

        let observer = DOMObserver.init(alloc);
        observer.start();

        let view = EditorView{
            alloc: alloc,
            state: state,
            props: props,
            dom: dom,
            viewTree: viewTree,
            decorations: decos,
            observer: observer,
            input: InputState{},
            focused: false,
            destroyed: false,
            dispatchCount: 0,
            updateStateCount: 0,
            lastScrollDelta: ScrollDelta{},
            lastClipboard: null,
        };
        return view;
    }

    pub fn deinit(*_) {
        _.destroy();
    }

    pub fn destroy(*_) {
        if (_.destroyed) return;
        _.destroyed = true;
        _.observer.stop();
        _.observer.deinit();
        _.input.deinit(_.alloc);
        if (cb := _.lastClipboard) {
            let mutCb = cb;
            mutCb.deinit(_.alloc);
            _.lastClipboard = null;
        }
        _.decorations.deinit();
        _.viewTree.deinit();
        _.dom.deinit();
    }

    pub fn isEditable(): bool {
        if (fnEd := _.props.editable) {
            return fnEd(&_.state);
        }
        return _.props.editableStatic;
    }

    pub fn hasFocus(): bool {
        return _.focused && hasFocusAndSelection(&_.dom);
    }

    pub fn focus(*_) {
        _.focused = true;
        _.dom.activeElementId = _.dom.rootId;
        * = selectionToDOM(&_.dom, &_.viewTree, &_.state, true) catch false;
    }

    pub fn blur(*_) {
        _.focused = false;
        _.dom.activeElementId = DOM_NONE;
    }

    pub fn composing(): bool {
        return _.input.composing;
    }

    pub fn setProps(*_, nextProps: EditorProps): !void {
        _.props = nextProps;
        if (root := _.dom.getNodeMut(_.dom.rootId)) {
            root.contentEditable = _.isEditable();
        }
        try _.viewTree.syncFromDoc(&_.dom, &_.state.doc, &_.decorations);
    }

    pub fn setDecorations(*_, nextDecos: DecorationSet): !void {
        _.decorations.deinit();
        _.decorations = nextDecos;
        try _.viewTree.syncFromDoc(&_.dom, &_.state.doc, &_.decorations);
    }

    pub fn updateState(*_, nextState: EditorState): !void {
        _.state = nextState;
        _.updateStateCount += 1;
        _.observer.stop();
        try _.viewTree.syncFromDoc(&_.dom, &_.state.doc, &_.decorations);
        * = try selectionToDOM(&_.dom, &_.viewTree, &_.state, _.focused);
        _.observer.start();
    }

    pub fn dispatch(*_, tr: *Transaction): !void {
        _.dispatchCount += 1;
        if (customDispatch := _.props.dispatchTransaction) {
            customDispatch(_, tr);
            return;
        }
        const nextState = try applyState(&_.state, tr);
        try _.updateState(nextState);
        if (trScrolledIntoView(tr)) {
            _.scrollToSelection();
        }
    }

    pub fn scrollToSelection(*_) {
        const rect = _.coordsAtPos(_.state.selection.head, 1);
        _.lastScrollDelta = scrollRectIntoView(
            &_.dom,
            rect,
            _.props.scrollThreshold,
            _.props.scrollMargin,
        );
    }

    pub fn domAtPos(pos: usize, side: i32): DomPosition {
        return _.viewTree.domFromPos(pos, side);
    }

    pub fn posAtDOM(nodeId: u32, offset: usize, bias: i32): usize {
        return _.viewTree.posFromDOM(&_.dom, nodeId, offset, bias);
    }

    pub fn coordsAtPos(pos: usize, side: i32): Coords {
        return domcoords.coordsAtPos(&_.dom, &_.viewTree, pos, side);
    }

    pub fn posAtCoords(left: f64, top: f64): PosAtCoordsResult? {
        return domcoords.posAtCoords(&_.dom, &_.viewTree, left, top);
    }

    pub fn endOfTextblock(dir: TextblockDir): bool {
        return domcoords.endOfTextblock(&_.dom, &_.viewTree, &_.state, dir);
    }

    pub fn readSelectionFromDOM(*_): !bool {
        const selOpt = selectionFromDOM(&_.dom, &_.viewTree, &_.state, "dom");
        if (selOpt == null) return false;
        let tr = stateTr(&_.state, 0);
        try trSetSelection(&tr, selOpt.?);
        try _.dispatch(&tr);
        return true;
    }

    pub fn flushDOMMutations(*_, timeMs: u64): !bool {
        const summary = _.observer.flush();
        if (!summary.hadMutations && !summary.hadSelectionChange) return false;
        if (summary.hadMutations) {
            let outcome = try readDOMChange(_.alloc, &_.dom, &_.state, timeMs);
            defer outcome.deinit(_.alloc);
            if (outcome.changed) {
                if (tr := outcome.tr) {
                    let mutTr = tr;
                    try _.dispatch(&mutTr);
                    return true;
                }
            }
        }
        if (summary.hadSelectionChange) {
            return try _.readSelectionFromDOM();
        }
        return false;
    }

    pub fn registerMutation(*_, rec: MutationRecord): !void {
        try _.observer.registerMutation(rec);
    }

    /// Dispatches a synthetic or real DOM event through ProseMirror's full input pipeline.
    pub fn handleEvent(*_, ev: *DOMEvent): !bool {
        switch (ev.kind) {
            .focus => {
                _.focus();
                _.input.lastFocus = ev.timeStamp;
                return true;
            },
            .blur => {
                _.blur();
                return true;
            },
            .compositionstart => {
                _.input.startComposition(ev.targetDomId);
                return true;
            },
            .compositionupdate => {
                _.input.updateComposition();
                return true;
            },
            .compositionend => {
                _.input.endComposition(ev.timeStamp);
                if (ev.text.len > 0) {
                    try _.insertTextAtSelection(ev.text, ev.timeStamp);
                }
                return true;
            },
            .keydown => {
                _.input.keydownCount += 1;
                _.input.shiftKey = ev.shiftKey;
                _.input.lastKeyCode = ev.keyCode;
                _.input.lastKeyCodeTime = ev.timeStamp;
                if (hkd := _.props.handleKeyDown) {
                    if (hkd(_, ev)) {
                        ev.preventDefault();
                        return true;
                    }
                }
                if (_.input.composing) return false;
                const mods = KeyMods{
                    ctrl: ev.ctrlKey,
                    meta: ev.metaKey,
                    alt: ev.altKey,
                    shift: ev.shiftKey,
                };
                const cap = try captureKeyDown(&_.state, ev.key, ev.keyCode, mods, _.props.browser, ev.timeStamp);
                if (cap.handled) {
                    ev.preventDefault();
                    if (tr := cap.tr) {
                        let mutTr = tr;
                        try _.dispatch(&mutTr);
                    }
                    return true;
                }
                return false;
            },
            .keypress, .beforeinput => {
                if (!_.isEditable()) return false;
                if (ev.text.len > 0) {
                    const startPos = selectionFrom(_.state.selection);
                    const to = selectionTo(_.state.selection);
                    if (hti := _.props.handleTextInput) {
                        if (hti(_, startPos, to, ev.text)) {
                            ev.preventDefault();
                            return true;
                        }
                    }
                    try _.insertTextAtSelection(ev.text, ev.timeStamp);
                    ev.preventDefault();
                    return true;
                }
                return false;
            },
            .mousedown => {
                _.input.mouseDownActive = true;
                const clickType = _.input.recordClick(ev.clientX, ev.clientY, ev.timeStamp);
                const posRes = _.posAtCoords(ev.clientX, ev.clientY);
                const pos = if (pr := posRes) pr.pos else 0;

                if (clickType == 3) {
                    if (htc := _.props.handleTripleClick) {
                        if (htc(_, pos, ev)) return true;
                    }
                } else if (clickType == 2) {
                    if (hdc := _.props.handleDoubleClick) {
                        if (hdc(_, pos, ev)) return true;
                    }
                } else {
                    if (hc := _.props.handleClick) {
                        if (hc(_, pos, ev)) return true;
                    }
                }

                let tr = stateTr(&_.state, @as(i64, @intCast(ev.timeStamp)));
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, pos, pos));
                try _.dispatch(&tr);
                _.input.recordSelectionOrigin("pointer", ev.timeStamp);
                return true;
            },
            .mouseup => {
                _.input.mouseDownActive = false;
                return true;
            },
            .copy => {
                _.input.copyCount += 1;
                if (old := _.lastClipboard) {
                    let mutOld = old;
                    mutOld.deinit(_.alloc);
                }
                _.lastClipboard = try serializeForClipboard(_.alloc, &_.state, 0, 0);
                ev.preventDefault();
                return true;
            },
            .cut => {
                _.input.cutCount += 1;
                if (old := _.lastClipboard) {
                    let mutOld = old;
                    mutOld.deinit(_.alloc);
                }
                _.lastClipboard = try serializeForClipboard(_.alloc, &_.state, 0, 0);
                if (_.isEditable() && !selectionEmpty(_.state.selection)) {
                    let tr = stateTr(&_.state, @as(i64, @intCast(ev.timeStamp)));
                    trDeleteSelection(&tr);
                    trScrollIntoView(&tr);
                    try _.dispatch(&tr);
                }
                ev.preventDefault();
                return true;
            },
            .paste => {
                if (!_.isEditable()) return false;
                _.input.pasteCount += 1;
                let parsed = try parseFromClipboard(_.alloc, ev.text, ev.html, _.input.shiftKeyPastePlain);
                defer parsed.deinit(_.alloc);
                if (hp := _.props.handlePaste) {
                    if (hp(_, ev, parsed.text)) {
                        ev.preventDefault();
                        return true;
                    }
                }
                try _.insertTextAtSelection(parsed.text, ev.timeStamp);
                ev.preventDefault();
                return true;
            },
            .dragstart => {
                const full = docTextSlice(&_.state.doc);
                const startPos = @min(selectionFrom(_.state.selection), full.len);
                const to = @min(selectionTo(_.state.selection), full.len);
                if (to > startPos) {
                    try _.input.startDrag(_.alloc, startPos, to, full[startPos..to], !ev.ctrlKey);
                    return true;
                }
                return false;
            },
            .drop => {
                if (!_.isEditable()) return false;
                _.input.dropCount += 1;
                const targetRes = _.posAtCoords(ev.clientX, ev.clientY);
                const dropPos = if (trp := targetRes) trp.pos else docTextSlice(&_.state.doc).len;
                const dropText = if (_.input.dragging.active && _.input.dragging.sliceText != null)
                    _.input.dragging.sliceText.?
                else
                    ev.text;
                const moved = _.input.dragging.active && _.input.dragging.isMove;
                if (hd := _.props.handleDrop) {
                    if (hd(_, ev, dropText, moved)) {
                        _.input.clearDrag(_.alloc);
                        ev.preventDefault();
                        return true;
                    }
                }
                let tr = stateTr(&_.state, @as(i64, @intCast(ev.timeStamp)));
                let insertPos = dropPos;
                if (moved) {
                    const df = _.input.dragging.from;
                    const dt = _.input.dragging.to;
                    trReplaceRange(&tr, df, dt, "");
                    if (insertPos > dt) {
                        insertPos -= (dt - df);
                    } else if (insertPos > df) {
                        insertPos = df;
                    }
                }
                trInsertText(&tr, dropText, insertPos, insertPos);
                try trSetSelection(&tr, textSelectionCreate(&tr.doc, insertPos, insertPos + dropText.len));
                trScrollIntoView(&tr);
                try _.dispatch(&tr);
                _.input.clearDrag(_.alloc);
                ev.preventDefault();
                return true;
            },
            else => return false,
        }
    }

    pub fn insertTextAtSelection(*_, text: []const u8, timeMs: u64): !void {
        const startPos = selectionFrom(_.state.selection);
        const to = selectionTo(_.state.selection);
        let tr = stateTr(&_.state, @as(i64, @intCast(timeMs)));
        if (startPos == to) {
            trInsertText(&tr, text, startPos, to);
        } else {
            trReplaceRange(&tr, startPos, to, text);
        }
        const nextPos = startPos + text.len;
        try trSetSelection(&tr, textSelectionCreate(&tr.doc, nextPos, nextPos));
        trScrollIntoView(&tr);
        try _.dispatch(&tr);
    }

    pub fn docText(): []const u8 {
        return docTextSlice(&_.state.doc);
    }
};
