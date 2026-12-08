import {
    BlockNode,
    BlockSelection,
    ToggleMarkOptions,
    CommandFn,
    blockCreate,
    blockText,
    createCommandState,
    deleteSelection,
    joinBackward,
    joinForward,
    selectNodeBackward,
    selectNodeForward,
    joinUp,
    joinDown,
    lift,
    newlineInCode,
    exitCode,
    liftEmptyBlock,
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
    pcBaseKeymap,
    macBaseKeymap,
    executeKeymapCommand,
} from "prosemirror-commands";
import { markSetHas } from "prosemirror-state";
const std = @import("std");

fn main(): !void {
    // 1. splitBlock & joinBackward & joinForward
    const b0 = blockCreate("paragraph", "hello world", false);
    const initBlocks: [1]BlockNode = [b0];
    let st = createCommandState(&initBlocks, BlockSelection { blockIdx: 0, endBlockIdx: 0, anchorOffset: 5, headOffset: 5 });

    if (!splitBlock(&st, true)) return error.SplitFailed;
    if (st.blockCount != 2) return error.ExpectedTwoBlocks;
    if (!std.mem.eql(u8, blockText(&st.blocks[0]), "hello")) return error.BadSplitLeft;
    if (!std.mem.eql(u8, blockText(&st.blocks[1]), " world")) return error.BadSplitRight;

    // Cursor is now at start of block 1 -> joinBackward merges them back
    if (!joinBackward(&st, true)) return error.JoinBackFailed;
    if (st.blockCount != 1 || !std.mem.eql(u8, blockText(&st.blocks[0]), "hello world")) return error.BadJoinBack;

    // 2. deleteSelection & selectTextblockStart/End
    st.sel = BlockSelection { blockIdx: 0, endBlockIdx: 0, anchorOffset: 5, headOffset: 11 };
    if (!deleteSelection(&st, true)) return error.DeleteSelFailed;
    if (!std.mem.eql(u8, blockText(&st.blocks[0]), "hello")) return error.BadDeleteText;

    if (!selectTextblockEnd(&st, true) || st.sel.headOffset != 5) return error.BadSelEnd;
    if (!selectTextblockStart(&st, true) || st.sel.headOffset != 0) return error.BadSelStart;

    // 3. wrapIn & lift & liftEmptyBlock
    if (!wrapIn(&st, true, "blockquote")) return error.WrapFailed;
    if (st.blocks[0].depth != 2 || !std.mem.eql(u8, st.blocks[0].wrapperType.?, "blockquote")) return error.BadWrap;
    if (!lift(&st, true) || st.blocks[0].depth != 1) return error.LiftFailed;

    // 4. setBlockType -> code_block, newlineInCode, exitCode
    if (!setBlockType(&st, true, "code_block", "lang=cp")) return error.SetBlockTypeFailed;
    if (!st.blocks[0].isCode) return error.ExpectedCodeBlock;
    st.sel.anchorOffset = 5;
    st.sel.headOffset = 5;
    if (!newlineInCode(&st, true)) return error.NewlineInCodeFailed;
    if (!std.mem.eql(u8, blockText(&st.blocks[0]), "hello\n")) return error.BadNewlineInCode;
    if (!exitCode(&st, true) || st.blockCount != 2) return error.ExitCodeFailed;
    if (!std.mem.eql(u8, st.blocks[1].nodeType, "paragraph")) return error.ExpectedParagraphAfterExitCode;

    // 5. toggleMark & splitBlockKeepMarks
    st.sel = BlockSelection { blockIdx: 1, endBlockIdx: 1, anchorOffset: 0, headOffset: 0 };
    if (!toggleMark(&st, true, "strong", "", ToggleMarkOptions {})) return error.ToggleMarkAddFailed;
    if (!st.hasStoredMarks || !markSetHas(st.storedMarks, "strong")) return error.ExpectedStoredStrong;
    if (!toggleMark(&st, true, "strong", "", ToggleMarkOptions {})) return error.ToggleMarkRemoveFailed;
    if (markSetHas(st.storedMarks, "strong")) return error.ExpectedStrongRemoved;

    // 6. selectNodeBackward / selectNodeForward on atom block
    let atomBlk = blockCreate("hr", "", false);
    atomBlk.isAtom = true;
    const atomBlocks: [3]BlockNode = [
        blockCreate("paragraph", "top", false),
        atomBlk,
        blockCreate("paragraph", "bot", false),
    ];
    let ast = createCommandState(&atomBlocks, BlockSelection { blockIdx: 2, endBlockIdx: 2, anchorOffset: 0, headOffset: 0 });
    if (!selectNodeBackward(&ast, true) || ast.sel.kind != .Node || ast.sel.blockIdx != 1) return error.BadSelNodeBack;
    ast.sel = BlockSelection { blockIdx: 0, endBlockIdx: 0, anchorOffset: 3, headOffset: 3 };
    if (!selectNodeForward(&ast, true) || ast.sel.kind != .Node || ast.sel.blockIdx != 1) return error.BadSelNodeFwd;

    // 7. selectParentNode, selectAll, joinUp, joinDown, autoJoin, keymaps
    if (!selectParentNode(&st, true) || !st.sel.parentSelected) return error.BadSelParent;
    if (!selectAll(&st, true) || st.sel.kind != .All) return error.BadSelAll;

    const twoP: [2]BlockNode = [blockCreate("paragraph", "aa", false), blockCreate("paragraph", "bb", false)];
    let jst = createCommandState(&twoP, BlockSelection { blockIdx: 0, endBlockIdx: 0, anchorOffset: 2, headOffset: 2 });
    if (!joinForward(&jst, true) || jst.blockCount != 1) return error.BadJoinFwd;

    let kst = createCommandState(&twoP, BlockSelection { blockIdx: 1, endBlockIdx: 1, anchorOffset: 0, headOffset: 0 });
    if (!executeKeymapCommand(&pcBaseKeymap, "Backspace", &kst, true)) return error.BadPcBackspace;
    if (kst.blockCount != 1 || !std.mem.eql(u8, blockText(&kst.blocks[0]), "aabb")) return error.BadPcKeymapResult;
    if (!executeKeymapCommand(&macBaseKeymap, "Mod-a", &kst, true) || kst.sel.kind != .All) return error.BadMacSelectAll;

    // autoJoin & chainCommands
    const joinTypes: [1]string = ["paragraph"];
    let ajst = createCommandState(&twoP, BlockSelection { blockIdx: 0, endBlockIdx: 0, anchorOffset: 1, headOffset: 1 });
    if (!autoJoin(&ajst, true, splitBlockKeepMarks, &joinTypes)) return error.BadAutoJoin;
    if (ajst.blockCount != 1) return error.ExpectedAutoJoined;

    const chain: [2]CommandFn = [liftEmptyBlock, joinDown];
    * = chainCommands(&ajst, false, &chain);
    * = joinUp(&ajst, false);
}
