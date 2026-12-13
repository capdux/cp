[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rust-embed-utils

> Version: `8.14.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utilities for rust-embed: embedded file metadata, SHA-256 hashing, MIME lookup, and glob path matching

## Install & Import

```bash
cap add rust-embed-utils
```

```cp
import { normalizeRelPath } from "rust-embed-utils";
```

## Core Exported API

- `export class FileEntry`
- `export enum CompressionMethod`
- `export class Metadata`
- `export class EmbeddedFile`
- `export class EmbeddedCompressedFile`
- `export class PathMatcher`
- `export fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;`
- `export fn parseSourceDateEpoch(raw: (&[]u8)?): u64?;`
- `export fn readFileFromFs(alloc: std.mem.Allocator, file_path: &[]u8, source_date_epoch: u64?): !EmbeddedFile;`
- `export fn compareFileEntry(_: void, a: FileEntry, b: FileEntry): bool;`
- `export fn getFiles(alloc: std.mem.Allocator, folder_path: &[]u8, matcher: PathMatcher): ![]FileEntry;`
- `export fn freeFileEntries(alloc: std.mem.Allocator, entries: []FileEntry);`
