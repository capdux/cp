[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# form-data-encoder

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Spec-compliant RFC 7578 multipart/form-data encoder (npm form-data-encoder 1:1 port in pure CP)

## Install & Import

```bash
cap add form-data-encoder
```

```cp
import { createBoundary } from "form-data-encoder";
```

## Core Exported API

- `export error FormDataEncoderError { InvalidBoundary, OutOfMemory }`
- `export class ChunkIterator`
- `export class FileLike`
- `export enum FormValueKind`
- `export class FormValue`
- `export class FormEntry`
- `export class FormData`
- `export class EncoderHeaders`
- `export class EncoderOptions`
- `export class FormDataEncoder`
- `export fn createBoundary(seed: u64): [16]u8;`
- `export fn createDefaultBoundary(allocator: std.mem.Allocator, seed: u64): ![]u8;`
- `export fn escapeName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn normalizeValue(allocator: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn chunk(value: &[]u8): ChunkIterator;`
- `export fn isFile(value: FormValue): bool;`
- `export fn isFormData(form: FormData?): bool;`
- `export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn freeChunks(allocator: std.mem.Allocator, chunks: [][]u8);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`form-data-encoder@4.1.0`) (https://github.com/octet-stream/form-data-encoder), License: MIT
