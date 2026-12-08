// Source: npm/prosemirror-commands@1.7.2 (https://code.haverbeke.berlin/prosemirror/prosemirror-commands, MIT) | Upstream LOC: 786 -> CP LOC: 733 (93.3%)
const std = @import("std");

export {
    MAX_BLOCKS,
    MAX_BLOCK_TEXT,
    BlockNode,
    blockCreate,
    blockText,
    blockSetText,
    blockAppendText,
    blockInsertAt,
    blockDeleteRange,
    BlockSelection,
    blockSelEmpty,
    CommandState,
    createCommandState,
    syncEditorState,
    blockOffsetToGlobal,
    insertBlockAt,
    removeBlockAt,
    blocksCanJoin,
    joinTwoBlocks,
    applyStateTransaction,
    ToggleMarkOptions,
    CommandFn,
} from "./blocks";

export {
    deleteSelection,
    joinBackward,
    joinTextblockBackward,
    joinForward,
    joinTextblockForward,
    selectNodeBackward,
    selectNodeForward,
    joinUp,
    joinDown,
    lift,
    newlineInCode,
    exitCode,
    createParagraphNear,
    liftEmptyBlock,
    splitBlockAs,
    splitBlock,
    splitBlockKeepMarks,
    selectParentNode,
    selectAll,
    selectTextblockStart,
    selectTextblockEnd,
    wrapIn,
    setBlockType,
    toggleMark,
    autoJoin,
    chainCommands,
} from "./commands";

import { CommandState, CommandFn } from "./blocks";
import {
    deleteSelection,
    joinBackward,
    joinTextblockBackward,
    joinForward,
    joinTextblockForward,
    selectNodeBackward,
    selectNodeForward,
    newlineInCode,
    createParagraphNear,
    liftEmptyBlock,
    splitBlock,
    selectAll,
    chainCommands,
} from "./commands";

pub fn backspaceCommand(state: *CommandState, dispatch: bool): bool {
    const cmds: [3]CommandFn = [deleteSelection, joinTextblockBackward, selectNodeBackward];
    return chainCommands(state, dispatch, &cmds);
}

pub fn delCommand(state: *CommandState, dispatch: bool): bool {
    const cmds: [3]CommandFn = [deleteSelection, joinTextblockForward, selectNodeForward];
    return chainCommands(state, dispatch, &cmds);
}

pub fn enterCommand(state: *CommandState, dispatch: bool): bool {
    const cmds: [4]CommandFn = [newlineInCode, createParagraphNear, liftEmptyBlock, splitBlock];
    return chainCommands(state, dispatch, &cmds);
}

pub struct KeymapBinding {
    key: string = "",
    command: CommandFn = selectAll,
}

pub const pcBaseKeymap: [6]KeymapBinding = [
    KeymapBinding { key: "Enter", command: enterCommand },
    KeymapBinding { key: "Mod-Enter", command: newlineInCode },
    KeymapBinding { key: "Backspace", command: backspaceCommand },
    KeymapBinding { key: "Mod-Backspace", command: backspaceCommand },
    KeymapBinding { key: "Delete", command: delCommand },
    KeymapBinding { key: "Mod-a", command: selectAll },
];

pub const macBaseKeymap: [9]KeymapBinding = [
    KeymapBinding { key: "Enter", command: enterCommand },
    KeymapBinding { key: "Mod-Enter", command: newlineInCode },
    KeymapBinding { key: "Backspace", command: backspaceCommand },
    KeymapBinding { key: "Mod-Backspace", command: backspaceCommand },
    KeymapBinding { key: "Delete", command: delCommand },
    KeymapBinding { key: "Mod-a", command: selectAll },
    KeymapBinding { key: "Ctrl-h", command: backspaceCommand },
    KeymapBinding { key: "Ctrl-d", command: delCommand },
    KeymapBinding { key: "Ctrl-j", command: joinBackward },
];

pub fn lookupKeymapCommand(keymap: []const KeymapBinding, key: string): CommandFn? {
    let i: usize = 0;
    while (i < keymap.len) : (i += 1) {
        if (std.mem.eql(u8, keymap[i].key, key)) return keymap[i].command;
    }
    return null;
}

pub fn executeKeymapCommand(keymap: []const KeymapBinding, key: string, state: *CommandState, dispatch: bool): bool {
    const cmd = lookupKeymapCommand(keymap, key) orelse return false;
    return cmd(state, dispatch);
}
