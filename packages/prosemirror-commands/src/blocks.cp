const std = @import("std");
import {
    Mark,
    MarkSet,
    Selection,
    SelectionKind,
    EditorState,
    Transaction,
    markSetHas,
    markSetAdd,
    markSetRemove,
    docFromText,
    textSelectionCreate,
    allSelectionCreate,
    nodeSelectionCreate,
    selectionFrom,
    selectionTo,
    selectionEmpty,
    stateTr,
    trSetSelection,
    trScrollIntoView,
    trInsertText,
    trDeleteSelection,
    applyState,
} from "prosemirror-state";

pub const MAX_BLOCKS: usize = 32;
pub const MAX_BLOCK_TEXT: usize = 128;

pub struct BlockNode {
    nodeType: string = "paragraph",
    attrs: string = "",
    wrapperType: string? = null,
    depth: usize = 1,
    isCode: bool = false,
    isAtom: bool = false,
    isIsolating: bool = false,
    marks: MarkSet = MarkSet {},
    text: [MAX_BLOCK_TEXT]u8 = [0; MAX_BLOCK_TEXT],
    len: usize = 0,
}

pub fn blockCreate(nodeType: string, text: string, isCode: bool): BlockNode {
    let b = BlockNode { nodeType: nodeType, isCode: isCode };
    const n = if (text.len > MAX_BLOCK_TEXT) MAX_BLOCK_TEXT else text.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { b.text[i] = text[i]; }
    b.len = n;
    return b;
}

pub fn blockText(b: *const BlockNode): string {
    return b.text[0..b.len];
}

pub fn blockSetText(b: *BlockNode, text: string) {
    const n = if (text.len > MAX_BLOCK_TEXT) MAX_BLOCK_TEXT else text.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { b.text[i] = text[i]; }
    b.len = n;
}

pub fn blockAppendText(b: *BlockNode, extra: string) {
    let i: usize = 0;
    while (i < extra.len && b.len < MAX_BLOCK_TEXT) : (i += 1) {
        b.text[b.len] = extra[i];
        b.len += 1;
    }
}

pub fn blockInsertAt(b: *BlockNode, offset: usize, ins: string) {
    const off = if (offset > b.len) b.len else offset;
    let buf: [MAX_BLOCK_TEXT]u8 = [0; MAX_BLOCK_TEXT];
    let pos: usize = 0;
    let i: usize = 0;
    while (i < off && pos < MAX_BLOCK_TEXT) : (i += 1) { buf[pos] = b.text[i]; pos += 1; }
    i = 0;
    while (i < ins.len && pos < MAX_BLOCK_TEXT) : (i += 1) { buf[pos] = ins[i]; pos += 1; }
    i = off;
    while (i < b.len && pos < MAX_BLOCK_TEXT) : (i += 1) { buf[pos] = b.text[i]; pos += 1; }
    b.text = buf;
    b.len = pos;
}

pub fn blockDeleteRange(b: *BlockNode, fromOff: usize, toOff: usize) {
    const f = if (fromOff > b.len) b.len else fromOff;
    const t = if (toOff > b.len) b.len else (if (toOff < f) f else toOff);
    let buf: [MAX_BLOCK_TEXT]u8 = [0; MAX_BLOCK_TEXT];
    let pos: usize = 0;
    let i: usize = 0;
    while (i < f) : (i += 1) { buf[pos] = b.text[i]; pos += 1; }
    i = t;
    while (i < b.len) : (i += 1) { buf[pos] = b.text[i]; pos += 1; }
    b.text = buf;
    b.len = pos;
}

pub struct BlockSelection {
    blockIdx: usize = 0,
    anchorOffset: usize = 0,
    headOffset: usize = 0,
    endBlockIdx: usize = 0,
    kind: SelectionKind = .Text,
    parentSelected: bool = false,
}

pub fn blockSelEmpty(sel: BlockSelection): bool {
    return sel.kind == .Text && sel.blockIdx == sel.endBlockIdx && sel.anchorOffset == sel.headOffset;
}

pub struct CommandState {
    blocks: [MAX_BLOCKS]BlockNode = [BlockNode {}; MAX_BLOCKS],
    blockCount: usize = 0,
    sel: BlockSelection = BlockSelection {},
    storedMarks: MarkSet = MarkSet {},
    hasStoredMarks: bool = false,
    scrolledIntoView: bool = false,
    editorState: EditorState = EditorState {},
}

pub fn createCommandState(blocks: []const BlockNode, sel: BlockSelection): CommandState {
    let st = CommandState { sel: sel };
    const n = if (blocks.len > MAX_BLOCKS) MAX_BLOCKS else blocks.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { st.blocks[i] = blocks[i]; }
    st.blockCount = n;
    syncEditorState(&st);
    return st;
}

pub fn syncEditorState(st: *CommandState) {
    let flat: [512]u8 = [0; 512];
    let pos: usize = 0;
    let i: usize = 0;
    while (i < st.blockCount) : (i += 1) {
        if (i > 0 && pos < 512) { flat[pos] = '\n'; pos += 1; }
        let j: usize = 0;
        while (j < st.blocks[i].len && pos < 512) : (j += 1) {
            flat[pos] = st.blocks[i].text[j];
            pos += 1;
        }
    }
    st.editorState.doc = docFromText(flat[0..pos]);
    const globalFrom = blockOffsetToGlobal(st, st.sel.blockIdx, st.sel.anchorOffset);
    const globalTo = blockOffsetToGlobal(st, st.sel.endBlockIdx, st.sel.headOffset);
    if (st.sel.kind == .All) {
        st.editorState.selection = allSelectionCreate(&st.editorState.doc);
    } else if (st.sel.kind == .Node) {
        st.editorState.selection = nodeSelectionCreate(&st.editorState.doc, globalFrom);
    } else {
        st.editorState.selection = textSelectionCreate(&st.editorState.doc, globalFrom, globalTo);
    }
}

pub fn blockOffsetToGlobal(st: *const CommandState, blockIdx: usize, off: usize): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < blockIdx && i < st.blockCount) : (i += 1) {
        total += st.blocks[i].len + 1;
    }
    if (blockIdx < st.blockCount) {
        total += if (off > st.blocks[blockIdx].len) st.blocks[blockIdx].len else off;
    }
    return total;
}

pub fn insertBlockAt(st: *CommandState, idx: usize, block: BlockNode): bool {
    if (st.blockCount >= MAX_BLOCKS || idx > st.blockCount) return false;
    let i = st.blockCount;
    while (i > idx) {
        st.blocks[i] = st.blocks[i - 1];
        i -= 1;
    }
    st.blocks[idx] = block;
    st.blockCount += 1;
    return true;
}

pub fn removeBlockAt(st: *CommandState, idx: usize): bool {
    if (idx >= st.blockCount || st.blockCount == 0) return false;
    let i = idx;
    while (i + 1 < st.blockCount) : (i += 1) {
        st.blocks[i] = st.blocks[i + 1];
    }
    st.blockCount -= 1;
    return true;
}

pub fn blocksCanJoin(a: *const BlockNode, b: *const BlockNode): bool {
    if (a.isAtom || b.isAtom || a.isIsolating || b.isIsolating) return false;
    return true;
}

pub fn joinTwoBlocks(st: *CommandState, leftIdx: usize): bool {
    if (leftIdx + 1 >= st.blockCount) return false;
    if (!blocksCanJoin(&st.blocks[leftIdx], &st.blocks[leftIdx + 1])) return false;
    const joinOff = st.blocks[leftIdx].len;
    const rightTxt = blockText(&st.blocks[leftIdx + 1]);
    blockAppendText(&st.blocks[leftIdx], rightTxt);
    * = removeBlockAt(st, leftIdx + 1);
    st.sel = BlockSelection {
        blockIdx: leftIdx,
        endBlockIdx: leftIdx,
        anchorOffset: joinOff,
        headOffset: joinOff,
        kind: .Text,
    };
    st.scrolledIntoView = true;
    syncEditorState(st);
    return true;
}

pub fn applyStateTransaction(st: *CommandState, text: string, deleteOnly: bool) {
    let tr = stateTr(&st.editorState, 0);
    if (deleteOnly) {
        trDeleteSelection(&tr);
    } else if (text.len > 0) {
        trInsertText(&tr, text, null, null);
    }
    trScrollIntoView(&tr);
    const next = applyState(&st.editorState, &tr) catch return;
    st.editorState = next;
    * = selectionFrom(next.selection);
    * = selectionTo(next.selection);
    * = selectionEmpty(next.selection);
    * = trSetSelection;
    * = markSetHas;
    * = markSetAdd;
    * = markSetRemove;
}

pub struct ToggleMarkOptions {
    removeWhenPresent: bool = true,
    enterInlineAtoms: bool = true,
}

pub type CommandFn = *const fn (state: *CommandState, dispatch: bool) bool;
