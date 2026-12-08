const std = @import("std");
import { Mark, MarkSet, markSetHas, markSetAdd, markSetRemove } from "prosemirror-state";
import {
    BlockNode,
    BlockSelection,
    CommandState,
    CommandFn,
    ToggleMarkOptions,
    blockCreate,
    blockText,
    blockInsertAt,
    blockDeleteRange,
    blockSelEmpty,
    insertBlockAt,
    removeBlockAt,
    blocksCanJoin,
    joinTwoBlocks,
    syncEditorState,
} from "./blocks";

pub fn deleteSelection(state: *CommandState, dispatch: bool): bool {
    if (blockSelEmpty(state.sel)) return false;
    if (!dispatch) return true;
    if (state.sel.kind == .All) {
        state.blockCount = 1;
        state.blocks[0] = blockCreate("paragraph", "", false);
        state.sel = BlockSelection {};
        state.scrolledIntoView = true;
        syncEditorState(state);
        return true;
    }
    if (state.sel.kind == .Node && state.sel.blockIdx < state.blockCount) {
        if (state.blockCount > 1) {
            * = removeBlockAt(state, state.sel.blockIdx);
            const nextIdx = if (state.sel.blockIdx >= state.blockCount) state.blockCount - 1 else state.sel.blockIdx;
            state.sel = BlockSelection { blockIdx: nextIdx, endBlockIdx: nextIdx };
        } else {
            state.blocks[0] = blockCreate("paragraph", "", false);
            state.sel = BlockSelection {};
        }
        state.scrolledIntoView = true;
        syncEditorState(state);
        return true;
    }
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount) return false;
    if (state.sel.blockIdx == state.sel.endBlockIdx) {
        const lo = if (state.sel.anchorOffset < state.sel.headOffset) state.sel.anchorOffset else state.sel.headOffset;
        const hi = if (state.sel.anchorOffset > state.sel.headOffset) state.sel.anchorOffset else state.sel.headOffset;
        blockDeleteRange(&state.blocks[idx], lo, hi);
        state.sel = BlockSelection { blockIdx: idx, endBlockIdx: idx, anchorOffset: lo, headOffset: lo };
    } else {
        const loBlk = if (state.sel.blockIdx < state.sel.endBlockIdx) state.sel.blockIdx else state.sel.endBlockIdx;
        const hiBlk = if (state.sel.blockIdx > state.sel.endBlockIdx) state.sel.blockIdx else state.sel.endBlockIdx;
        blockDeleteRange(&state.blocks[loBlk], state.sel.anchorOffset, state.blocks[loBlk].len);
        blockDeleteRange(&state.blocks[hiBlk], 0, state.sel.headOffset);
        let rem = hiBlk;
        while (rem > loBlk + 1) {
            rem -= 1;
            * = removeBlockAt(state, rem);
        }
        * = joinTwoBlocks(state, loBlk);
    }
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn joinBackward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel)) return false;
    const idx = state.sel.blockIdx;
    if (state.sel.headOffset > 0 || idx == 0 || idx >= state.blockCount) return false;
    if (state.blocks[idx].isIsolating || state.blocks[idx - 1].isIsolating) return false;
    if (state.blocks[idx - 1].isAtom) {
        if (!dispatch) return true;
        * = removeBlockAt(state, idx - 1);
        state.sel = BlockSelection { blockIdx: idx - 1, endBlockIdx: idx - 1 };
        state.scrolledIntoView = true;
        syncEditorState(state);
        return true;
    }
    if (!blocksCanJoin(&state.blocks[idx - 1], &state.blocks[idx])) return false;
    if (!dispatch) return true;
    return joinTwoBlocks(state, idx - 1);
}

pub fn joinTextblockBackward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel) || state.sel.headOffset > 0 || state.sel.blockIdx == 0) return false;
    if (state.blocks[state.sel.blockIdx - 1].isAtom) return false;
    return joinBackward(state, dispatch);
}

pub fn joinForward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel)) return false;
    const idx = state.sel.blockIdx;
    if (idx + 1 >= state.blockCount) return false;
    if (state.sel.headOffset < state.blocks[idx].len) return false;
    if (state.blocks[idx].isIsolating || state.blocks[idx + 1].isIsolating) return false;
    if (state.blocks[idx + 1].isAtom) {
        if (!dispatch) return true;
        * = removeBlockAt(state, idx + 1);
        state.scrolledIntoView = true;
        syncEditorState(state);
        return true;
    }
    if (!blocksCanJoin(&state.blocks[idx], &state.blocks[idx + 1])) return false;
    if (!dispatch) return true;
    return joinTwoBlocks(state, idx);
}

pub fn joinTextblockForward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel) || state.sel.blockIdx + 1 >= state.blockCount) return false;
    if (state.blocks[state.sel.blockIdx + 1].isAtom) return false;
    return joinForward(state, dispatch);
}

pub fn selectNodeBackward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel) || state.sel.headOffset > 0 || state.sel.blockIdx == 0) return false;
    const prevIdx = state.sel.blockIdx - 1;
    if (!state.blocks[prevIdx].isAtom) return false;
    if (!dispatch) return true;
    state.sel = BlockSelection { blockIdx: prevIdx, endBlockIdx: prevIdx, kind: .Node };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn selectNodeForward(state: *CommandState, dispatch: bool): bool {
    if (!blockSelEmpty(state.sel) || state.sel.blockIdx + 1 >= state.blockCount) return false;
    if (state.sel.headOffset < state.blocks[state.sel.blockIdx].len) return false;
    const nextIdx = state.sel.blockIdx + 1;
    if (!state.blocks[nextIdx].isAtom) return false;
    if (!dispatch) return true;
    state.sel = BlockSelection { blockIdx: nextIdx, endBlockIdx: nextIdx, kind: .Node };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn joinUp(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx == 0 || idx >= state.blockCount) return false;
    if (!blocksCanJoin(&state.blocks[idx - 1], &state.blocks[idx])) return false;
    if (!dispatch) return true;
    return joinTwoBlocks(state, idx - 1);
}

pub fn joinDown(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx + 1 >= state.blockCount) return false;
    if (!blocksCanJoin(&state.blocks[idx], &state.blocks[idx + 1])) return false;
    if (!dispatch) return true;
    return joinTwoBlocks(state, idx);
}

pub fn lift(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || state.blocks[idx].depth <= 1) return false;
    if (!dispatch) return true;
    state.blocks[idx].depth -= 1;
    if (state.blocks[idx].depth == 1) state.blocks[idx].wrapperType = null;
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn newlineInCode(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || !state.blocks[idx].isCode) return false;
    if (!dispatch) return true;
    if (!blockSelEmpty(state.sel)) * = deleteSelection(state, true);
    blockInsertAt(&state.blocks[idx], state.sel.headOffset, "\n");
    state.sel.anchorOffset += 1;
    state.sel.headOffset += 1;
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn exitCode(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || !state.blocks[idx].isCode) return false;
    if (!dispatch) return true;
    const p = blockCreate("paragraph", "", false);
    if (!insertBlockAt(state, idx + 1, p)) return false;
    state.sel = BlockSelection { blockIdx: idx + 1, endBlockIdx: idx + 1 };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn createParagraphNear(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount) return false;
    if (state.sel.kind != .Node && !state.blocks[idx].isAtom) return false;
    if (!dispatch) return true;
    const insertIdx = if (state.sel.headOffset == 0) idx else idx + 1;
    if (!insertBlockAt(state, insertIdx, blockCreate("paragraph", "", false))) return false;
    state.sel = BlockSelection { blockIdx: insertIdx, endBlockIdx: insertIdx };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn liftEmptyBlock(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (!blockSelEmpty(state.sel) || idx >= state.blockCount) return false;
    if (state.blocks[idx].len > 0 || state.blocks[idx].depth <= 1) return false;
    return lift(state, dispatch);
}

pub fn splitBlockAs(state: *CommandState, dispatch: bool, afterType: string?, keepMarks: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || state.blocks[idx].isAtom) return false;
    if (!dispatch) return true;
    if (!blockSelEmpty(state.sel)) * = deleteSelection(state, true);
    const off = state.sel.headOffset;
    const cur = state.blocks[idx];
    const tail = blockText(&cur)[off..cur.len];
    const nextType = afterType orelse (if (off == cur.len) "paragraph" else cur.nodeType);
    let rightBlk = blockCreate(nextType, tail, std.mem.eql(u8, nextType, "code_block"));
    rightBlk.depth = cur.depth;
    rightBlk.wrapperType = cur.wrapperType;
    if (keepMarks) rightBlk.marks = cur.marks;
    blockDeleteRange(&state.blocks[idx], off, cur.len);
    if (!insertBlockAt(state, idx + 1, rightBlk)) return false;
    state.sel = BlockSelection { blockIdx: idx + 1, endBlockIdx: idx + 1 };
    if (keepMarks) {
        state.storedMarks = cur.marks;
        state.hasStoredMarks = cur.marks.len > 0;
    }
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn splitBlock(state: *CommandState, dispatch: bool): bool {
    return splitBlockAs(state, dispatch, null, false);
}

pub fn splitBlockKeepMarks(state: *CommandState, dispatch: bool): bool {
    return splitBlockAs(state, dispatch, null, true);
}

pub fn selectParentNode(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || state.blocks[idx].depth == 0) return false;
    if (!dispatch) return true;
    state.sel = BlockSelection { blockIdx: idx, endBlockIdx: idx, kind: .Node, parentSelected: true };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn selectAll(state: *CommandState, dispatch: bool): bool {
    if (state.blockCount == 0) return false;
    if (!dispatch) return true;
    state.sel = BlockSelection {
        blockIdx: 0,
        endBlockIdx: state.blockCount - 1,
        anchorOffset: 0,
        headOffset: state.blocks[state.blockCount - 1].len,
        kind: .All,
    };
    syncEditorState(state);
    return true;
}

pub fn selectTextblockStart(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount) return false;
    if (!dispatch) return true;
    state.sel = BlockSelection { blockIdx: idx, endBlockIdx: idx, anchorOffset: 0, headOffset: 0 };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn selectTextblockEnd(state: *CommandState, dispatch: bool): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount) return false;
    if (!dispatch) return true;
    const endOff = state.blocks[idx].len;
    state.sel = BlockSelection { blockIdx: idx, endBlockIdx: idx, anchorOffset: endOff, headOffset: endOff };
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn wrapIn(state: *CommandState, dispatch: bool, wrapperType: string): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || wrapperType.len == 0) return false;
    if (!dispatch) return true;
    state.blocks[idx].wrapperType = wrapperType;
    state.blocks[idx].depth += 1;
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn setBlockType(state: *CommandState, dispatch: bool, nodeType: string, attrs: string): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || nodeType.len == 0) return false;
    const sameType = std.mem.eql(u8, state.blocks[idx].nodeType, nodeType) && std.mem.eql(u8, state.blocks[idx].attrs, attrs);
    if (sameType) return false;
    if (!dispatch) return true;
    state.blocks[idx].nodeType = nodeType;
    state.blocks[idx].attrs = attrs;
    state.blocks[idx].isCode = std.mem.eql(u8, nodeType, "code_block");
    state.scrolledIntoView = true;
    syncEditorState(state);
    return true;
}

pub fn toggleMark(state: *CommandState, dispatch: bool, markType: string, attrs: string, options: ToggleMarkOptions): bool {
    const idx = state.sel.blockIdx;
    if (idx >= state.blockCount || markType.len == 0) return false;
    if (!dispatch) return true;
    const m = Mark { kind: markType, attrs: attrs };
    if (blockSelEmpty(state.sel)) {
        const cur = if (state.hasStoredMarks) state.storedMarks else state.blocks[idx].marks;
        if (options.removeWhenPresent && markSetHas(cur, markType)) {
            state.storedMarks = markSetRemove(cur, markType);
        } else {
            state.storedMarks = markSetAdd(cur, m);
        }
        state.hasStoredMarks = true;
    } else {
        if (options.removeWhenPresent && markSetHas(state.blocks[idx].marks, markType)) {
            state.blocks[idx].marks = markSetRemove(state.blocks[idx].marks, markType);
        } else {
            state.blocks[idx].marks = markSetAdd(state.blocks[idx].marks, m);
        }
        state.scrolledIntoView = true;
    }
    syncEditorState(state);
    return true;
}

pub fn autoJoin(state: *CommandState, dispatch: bool, cmd: CommandFn, joinTypes: []const string): bool {
    if (!cmd(state, dispatch)) return false;
    if (!dispatch) return true;
    let i: usize = 0;
    while (i + 1 < state.blockCount) {
        const a = &state.blocks[i];
        const b = &state.blocks[i + 1];
        if (std.mem.eql(u8, a.nodeType, b.nodeType) && isJoinableType(a.nodeType, joinTypes)) {
            if (joinTwoBlocks(state, i)) continue;
        }
        i += 1;
    }
    return true;
}

fn isJoinableType(nodeType: string, joinTypes: []const string): bool {
    let i: usize = 0;
    while (i < joinTypes.len) : (i += 1) {
        if (std.mem.eql(u8, nodeType, joinTypes[i])) return true;
    }
    return false;
}

pub fn chainCommands(state: *CommandState, dispatch: bool, commands: []const CommandFn): bool {
    let i: usize = 0;
    while (i < commands.len) : (i += 1) {
        if (commands[i](state, dispatch)) return true;
    }
    return false;
}
