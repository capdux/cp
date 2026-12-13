[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# destr

> Version: `2.0.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A faster, secure and convenient alternative for JSON.parse (npm destr 1:1 port in pure CP)

## Install & Import

```bash
cap add destr
```

```cp
import { isAsciiSpace } from "destr";
```

## Core Exported API

- `export error DestrError { InvalidJson, PossiblePrototypePollution, OutOfMemory }`
- `export class DestrOptions`
- `export enum DestrKind`
- `export class DestrValue`
- `export fn isAsciiSpace(c: u8): bool;`
- `export fn isAsciiDigit(c: u8): bool;`
- `export fn toLowerAscii(c: u8): u8;`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn matchKeyChar(s: &[]u8, pos: usize, expected: u8): usize?;`
- `export fn hexVal(c: u8): u8?;`
- `export fn containsSuspectKey(value: &[]u8, target: &[]u8): bool;`
- `export fn isSuspectProto(value: &[]u8): bool;`
- `export fn isSuspectConstructor(value: &[]u8): bool;`
- `export fn hasJsonSignature(value: &[]u8): bool;`
- `export fn shouldDropKey(key: &[]u8, value: std.json.Value): bool;`
- `export fn sanitizeJsonValue(val: &mut std.json.Value): usize;`
- `export fn destr(allocator: std.mem.Allocator, value: &[]u8, options: DestrOptions): DestrValue ! DestrError;`
- `export fn safeDestr(allocator: std.mem.Allocator, value: &[]u8, options: DestrOptions): DestrValue ! DestrError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`destr@2.0.5`) (https://github.com/unjs/destr), License: MIT
