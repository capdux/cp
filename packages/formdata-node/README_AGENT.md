# formdata-node@6.0.3 (Agent Quickref)

> Spec-compliant FormData, Blob, File, and fileFromPath implementation for CP | License: MIT
> Import: `import { ... } from "formdata-node";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FormDataValueKind`

## Functions
- `export fn appendEscapedHeaderValue(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;`
- `export fn contentTypeHeader(alloc: std.mem.Allocator, boundary: string): ![]u8;`
- `export fn parseBoundary(content_type: string): string?;`
- `export fn computeMultipartLength(fd: FormData, boundary: string): usize;`
- `export fn escapedHeaderLen(s: string): usize;`
