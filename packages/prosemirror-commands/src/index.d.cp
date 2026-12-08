// Type definitions for CP

import { CommandState, CommandFn } from "./blocks";
import { deleteSelection, joinBackward, joinTextblockBackward, joinForward, joinTextblockForward, selectNodeBackward, selectNodeForward, newlineInCode, createParagraphNear, liftEmptyBlock, splitBlock, selectAll, chainCommands } from "./commands";
export fn backspaceCommand(state: &mut CommandState, dispatch: bool): bool;
export fn delCommand(state: &mut CommandState, dispatch: bool): bool;
export fn enterCommand(state: &mut CommandState, dispatch: bool): bool;
export class KeymapBinding {
    key: string,
    command: CommandFn,
}

export fn lookupKeymapCommand(keymap: &[]KeymapBinding, key: string): CommandFn?;
export fn executeKeymapCommand(keymap: &[]KeymapBinding, key: string, state: &mut CommandState, dispatch: bool): bool;
