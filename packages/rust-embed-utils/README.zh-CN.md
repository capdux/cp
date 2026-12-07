[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rust-embed-utils

> 版本：`8.14.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utilities for rust-embed: embedded file metadata, SHA-256 hashing, MIME lookup, and glob path matching

## 安装与导入

```bash
cap add rust-embed-utils
```

```cp
import { normalizeRelPath } from "rust-embed-utils";
```

## 核心导出 API

- `export enum CompressionMethod`
- `export fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;`
- `export fn parseSourceDateEpoch(raw: (&[]u8)?): u64?;`
- `export fn readFileFromFs(alloc: std.mem.Allocator, file_path: &[]u8, source_date_epoch: u64?): !EmbeddedFile;`
- `export fn compareFileEntry(_: void, a: FileEntry, b: FileEntry): bool;`
- `export fn getFiles(alloc: std.mem.Allocator, folder_path: &[]u8, matcher: PathMatcher): ![]FileEntry;`
- `export fn freeFileEntries(alloc: std.mem.Allocator, entries: []FileEntry);`
