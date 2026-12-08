# openapi3-ts@4.6.2 (Agent Quickref)

> TypeScript/CP model and builder DSL for OpenAPI 3.0, 3.1, and 3.2 specifications | License: MIT
> Import: `import { ... } from "openapi3-ts";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum OasVersion`

## Functions
- `export fn getExtension(ext: SpecificationExtension, name: &[]u8): (&[]u8)?;`
- `export fn addExtension(ext: &mut SpecificationExtension, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;`
- `export fn isReferenceObject(obj: SchemaOrRef): bool;`
- `export fn isSchemaObject(obj: SchemaOrRef): bool;`
- `export fn getPath(paths: &[]PathEntry, path: &[]u8): PathItemObject?;`
- `export fn upsertEntry(list: &mut std.ArrayList(Entry), allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;`
- `export fn mergePathItem(dst: &mut PathItemObject, src: PathItemObject);`
- `export fn appendJsonEscaped(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, s: &[]u8): !void;`
- `export fn appendJsonEntryMap(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, entries: &[]Entry): !void;`
- `export fn appendOptField(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, first: &mut bool, key: &[]u8, val: (&[]u8)?, raw: bool): !void;`
- `export fn appendPathItemJson(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, item: PathItemObject): !void;`
