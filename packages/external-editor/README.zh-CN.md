[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# external-editor

> 版本：`3.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Edit a string with the users preferred text editor using $VISUAL or $EDITOR

## 安装与导入

```bash
cap add external-editor
```

```cp
import { getEnvSlice } from "external-editor";
```

## 核心导出 API

- `export enum ErrorKind`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn splitStringBySpace(alloc: std.mem.Allocator, input: &[]u8): [][]u8 ! ExternalEditorError;`
- `export fn unescapeSpaces(alloc: std.mem.Allocator, piece: &[]u8): []u8 ! ExternalEditorError;`
- `export fn parseEditorCommand(alloc: std.mem.Allocator, raw_editor: &[]u8): EditorCommand ! ExternalEditorError;`
- `export fn decodeFileBuffer(alloc: std.mem.Allocator, raw: &[]u8): []u8 ! ExternalEditorError;`
- `export fn edit(alloc: std.mem.Allocator, initial_text: &[]u8, file_options: FileOptions): []u8 ! ExternalEditorError;`
