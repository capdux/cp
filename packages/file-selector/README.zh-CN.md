[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# file-selector

> 版本：`5.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HTML5 drag-and-drop, clipboard, input, and File System Access API file selector with MIME type resolution

## 安装与导入

```bash
cap add file-selector
```

```cp
import { isIgnoredFile } from "file-selector";
```

## 核心导出 API

- `export enum HandleKind`
- `export enum SelectorEventKind`
- `export fn isIgnoredFile(name: &[]u8): bool;`
- `export fn toFileWithPath(allocator: std.mem.Allocator, file: File, path_override: (&[]u8)?, handle: FileSystemHandle?): !FileWithPath;`
- `export fn withMimeType(file: FileWithPath, mime_types: &[]MimeEntry): FileWithPath;`
- `export fn collectFromDirHandle(allocator: std.mem.Allocator, handle: FileSystemHandle, dir_path: &[]u8, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn collectFromDirEntry(allocator: std.mem.Allocator, entry: FileSystemEntry, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn collectFromDataTransferItem(allocator: std.mem.Allocator, item: DataTransferItem, is_secure_context: bool, out: &mut std.ArrayList(FileWithPath)): !void;`
- `export fn filterIgnoredAndResolveMime(allocator: std.mem.Allocator, raw: &mut std.ArrayList(FileWithPath), mime_types: &[]MimeEntry): ![]FileWithPath;`
- `export fn fromEvent(allocator: std.mem.Allocator, evt: SelectorEvent, options: FromEventOptions): !FromEventResult;`
