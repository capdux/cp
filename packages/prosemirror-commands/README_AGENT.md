# prosemirror-commands@1.7.2 (Agent Quickref)

> ProseMirror basic editing commands (delete, join, split, lift, wrap, setBlockType, toggleMark, chainCommands, base keymaps) | License: MIT
> Import: `import { ... } from "prosemirror-commands";` | Full types: `src/index.d.cp`

## Functions
- `export fn backspaceCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn delCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn enterCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn lookupKeymapCommand(keymap: &[]KeymapBinding, key: string): CommandFn?;`
- `export fn executeKeymapCommand(keymap: &[]KeymapBinding, key: string, state: &mut CommandState, dispatch: bool): bool;`
