[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# external-editor

> Version: `3.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Edit a string with the users preferred text editor using $VISUAL or $EDITOR

## Install & Import

```bash
cap add external-editor
```

```cp
import { getEnvSlice } from "external-editor";
```

## Core Exported API

- `export error ExternalEditorError { CreateFileError, LaunchEditorError, ReadFileError, RemoveFileError, OutOfMemory }`
- `export enum ErrorKind`
- `export class ErrorDetail`
- `export class FileOptions`
- `export class EditorCommand`
- `export class ExternalEditor`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn splitStringBySpace(alloc: std.mem.Allocator, input: &[]u8): [][]u8 ! ExternalEditorError;`
- `export fn unescapeSpaces(alloc: std.mem.Allocator, piece: &[]u8): []u8 ! ExternalEditorError;`
- `export fn parseEditorCommand(alloc: std.mem.Allocator, raw_editor: &[]u8): EditorCommand ! ExternalEditorError;`
- `export fn decodeFileBuffer(alloc: std.mem.Allocator, raw: &[]u8): []u8 ! ExternalEditorError;`
- `export fn edit(alloc: std.mem.Allocator, initial_text: &[]u8, file_options: FileOptions): []u8 ! ExternalEditorError;`
