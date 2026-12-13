[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# launch-editor

> Version: `2.14.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Open a file with line/column number in user's editor

## Install & Import

```bash
cap add launch-editor
```

```cp
import { getEnvSlice } from "launch-editor";
```

## Core Exported API

- `export error LaunchEditorError { UncPathNotSupported, LineBreakInArg, PercentSignInArg, EditorNotFound, EditorExitedWithError, SpawnFailed, OutOfMemory }`
- `export class EditorMapping`
- `export class ParsedFile`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn allDigits(s: &[]u8): bool;`
- `export fn parseFile(alloc: std.mem.Allocator, raw_input: &[]u8): ParsedFile ! LaunchEditorError;`
- `export fn isCmdSpecial(c: u8): bool;`
- `export fn escapeCmdArgs(alloc: std.mem.Allocator, cmd_arg: &[]u8): []u8 ! LaunchEditorError;`
- `export fn doubleQuoteIfNeeded(alloc: std.mem.Allocator, s: &[]u8): []u8 ! LaunchEditorError;`
- `export fn constructWindowsLaunchCommand(alloc: std.mem.Allocator, editor: &[]u8, args: &[]&[]u8): []u8 ! LaunchEditorError;`
- `export fn stripWindowsExeSuffix(name: &[]u8): &[]u8;`
- `export fn editorBasenameOf(editor: &[]u8): &[]u8;`
- `export fn isColonStyleEditor(name: &[]u8): bool;`
- `export fn isVscodeStyleEditor(name: &[]u8): bool;`
- `export fn isJetbrainsEditor(name: &[]u8): bool;`
- `export fn pushOwnedArg(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8), s: &[]u8): void ! LaunchEditorError;`
- `export fn freeStringSlice(alloc: std.mem.Allocator, items: [][]u8);`
- `export fn getArgumentsForFile(alloc: std.mem.Allocator, editor: &[]u8, raw_file_name: &[]u8, line_number: (&[]u8)?, column_number: (&[]u8)?): [][]u8 ! LaunchEditorError;`
- `export fn getEditorFromMacProcesses(output: &[]u8): (&[]u8)?;`
- `export fn getEditorFromWindowsProcesses(output: &[]u8): (&[]u8)?;`
- `export fn getEditorFromLinuxProcesses(output: &[]u8): (&[]u8)?;`
- `export fn shellQuoteParse(alloc: std.mem.Allocator, input: &[]u8): [][]u8 ! LaunchEditorError;`
- `export fn guessEditor(alloc: std.mem.Allocator, specified_editor: (&[]u8)?): [][]u8 ! LaunchEditorError;`
- `export fn isTerminalEditor(editor: &[]u8): bool;`
- `export fn launchEditor(alloc: std.mem.Allocator, file: &[]u8, specified_editor: (&[]u8)?): i32 ! LaunchEditorError;`
