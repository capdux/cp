[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prosemirror-commands

> 版本：`1.7.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ProseMirror basic editing commands (delete, join, split, lift, wrap, setBlockType, toggleMark, chainCommands, base keymaps)

## 安装与导入

```bash
cap add prosemirror-commands
```

```cp
import { backspaceCommand } from "prosemirror-commands";
```

## 核心导出 API

- `export fn backspaceCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn delCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn enterCommand(state: &mut CommandState, dispatch: bool): bool;`
- `export fn lookupKeymapCommand(keymap: &[]KeymapBinding, key: string): CommandFn?;`
- `export fn executeKeymapCommand(keymap: &[]KeymapBinding, key: string, state: &mut CommandState, dispatch: bool): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`prosemirror-commands@1.7.2`)，许可证：MIT
