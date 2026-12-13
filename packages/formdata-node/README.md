[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# formdata-node

> Version: `6.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Spec-compliant FormData, Blob, File, and fileFromPath implementation for CP

## Install & Import

```bash
cap add formdata-node
```

```cp
import { appendEscapedHeaderValue } from "formdata-node";
```

## Core Exported API

- `export enum FormDataValueKind`
- `export class FormDataValue`
- `export class FormDataEntryView`
- `export class FieldBucket`
- `export class FormData`
- `export fn appendEscapedHeaderValue(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;`
- `export fn contentTypeHeader(alloc: std.mem.Allocator, boundary: string): ![]u8;`
- `export fn parseBoundary(content_type: string): string?;`
- `export fn computeMultipartLength(fd: FormData, boundary: string): usize;`
- `export fn escapedHeaderLen(s: string): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`formdata-node@6.0.3`) (https://github.com/octet-stream/form-data), License: MIT
