[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# file-selector

> Version: `5.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

HTML5 drag-and-drop, clipboard, input, and File System Access API file selector with MIME type resolution

## Install & Import

```bash
cap add file-selector
```

```cp
import { isIgnoredFile } from "file-selector";
```

## Core Exported API

- `export error SelectorError { UnexpectedObject, OutOfMemory }`
- `export enum HandleKind`
- `export class FileSystemHandle`
- `export class File`
- `export class FileWithPath`
- `export class FileSystemEntry`
- `export class DataTransferItem`
- `export class DataTransfer`
- `export enum SelectorEventKind`
- `export class SelectorEvent`
- `export class FromEventOptions`
- `export class FromEventResult`
- `export fn isIgnoredFile(name: &[]u8): bool;`
- `export fn toFileWithPath(allocator: std.mem.Allocator, file: File, path_override: (&[]u8)?, handle: FileSystemHandle?): !FileWithPath;`
- `export fn withMimeType(file: FileWithPath, mime_types: &[]MimeEntry): FileWithPath;`
- `export fn collectFromDirHandle(allocator: std.mem.Allocator, handle: FileSystemHandle, dir_path: &[]u8, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn collectFromDirEntry(allocator: std.mem.Allocator, entry: FileSystemEntry, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn collectFromDataTransferItem(allocator: std.mem.Allocator, item: DataTransferItem, is_secure_context: bool, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn filterIgnoredAndResolveMime(allocator: std.mem.Allocator, raw: &mut std.ArrayList(FileWithPath), mime_types: &[]MimeEntry): ![]FileWithPath;`
- `export fn fromEvent(allocator: std.mem.Allocator, evt: SelectorEvent, options: FromEventOptions): !FromEventResult;`
