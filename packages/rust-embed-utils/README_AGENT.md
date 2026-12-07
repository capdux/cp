# rust-embed-utils@8.14.0 (Agent Quickref)

> Utilities for rust-embed: embedded file metadata, SHA-256 hashing, MIME lookup, and glob path matching | License: MIT
> Import: `import { ... } from "rust-embed-utils";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CompressionMethod`

## Functions
- `export fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;`
- `export fn parseSourceDateEpoch(raw: (&[]u8)?): u64?;`
- `export fn readFileFromFs(alloc: std.mem.Allocator, file_path: &[]u8, source_date_epoch: u64?): !EmbeddedFile;`
- `export fn compareFileEntry(_: void, a: FileEntry, b: FileEntry): bool;`
- `export fn getFiles(alloc: std.mem.Allocator, folder_path: &[]u8, matcher: PathMatcher): ![]FileEntry;`
- `export fn freeFileEntries(alloc: std.mem.Allocator, entries: []FileEntry);`
