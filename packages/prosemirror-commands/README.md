[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prosemirror-commands

> Version: `1.7.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ProseMirror basic editing commands (delete, join, split, lift, wrap, setBlockType, toggleMark, chainCommands, base keymaps)

## Install & Import

```bash
cap add prosemirror-commands
```

```cp
import { backspaceCommand } from "prosemirror-commands";
```

## Core Exported API

- `export class KeymapBinding`
- `export fn backspaceCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn delCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn enterCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn lookupKeymapCommand(keymap: &[]KeymapBinding, key: string): CommandFn?;`
- `export fn executeKeymapCommand(keymap: &[]KeymapBinding, key: string, state: &mut CommandState, dispatch: bool): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`prosemirror-commands@1.7.2`) (https://code.haverbeke.berlin/prosemirror/prosemirror-commands), License: MIT
