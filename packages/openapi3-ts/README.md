[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# openapi3-ts

> Version: `4.6.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

TypeScript/CP model and builder DSL for OpenAPI 3.0, 3.1, and 3.2 specifications

## Install & Import

```bash
cap add openapi3-ts
```

```cp
import { getExtension } from "openapi3-ts";
```

## Core Exported API

- `export error OpenApiError { InvalidExtension, InvalidOpenApiVersion, OutOfMemory }`
- `export enum OasVersion`
- `export class Entry`
- `export class SpecificationExtension`
- `export class ServerVariable`
- `export class ServerVariableEntry`
- `export class Server`
- `export class ContactObject`
- `export class LicenseObject`
- `export class InfoObject`
- `export class ExternalDocumentationObject`
- `export class TagObject`
- `export class SchemaOrRef`
- `export class PathItemObject`
- `export class PathEntry`
- `export class ComponentsObject`
- `export class OpenAPIObject`
- `export class OpenApiBuilder`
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
