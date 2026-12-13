[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# resolve.exports

> Version: `2.0.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Correct, general-purpose, and configurable package.json exports, imports, and legacy resolver without file-system reliance

## Install & Import

```bash
cap add resolve.exports
```

```cp
import { formatResolveError } from "resolve.exports";
```

## Core Exported API

- `export error ResolveError { MissingSpecifier, NoKnownConditions, InvalidPackageJson, OutOfMemory }`
- `export class ResolveOptions`
- `export enum LegacyBrowserMode`
- `export class LegacyOptions`
- `export enum LegacyKind`
- `export class LegacyResult`
- `export class ResolveResult`
- `export fn formatResolveError(alloc: std.mem.Allocator, is_condition_err: bool, pkg_name: &[]u8, specifier: &[]u8): ![]u8;`
- `export fn toName(alloc: std.mem.Allocator, pkg_name: &[]u8, entry: &[]u8, is_legacy: bool): ![]u8;`
- `export fn buildConditionSet(alloc: std.mem.Allocator, opts: ResolveOptions): !std.StringHashMap(void);`
- `export fn appendUnique(alloc: std.mem.Allocator, out: &mut std.ArrayList([]u8), val: &[]u8): !void;`
- `export fn loopTarget(alloc: std.mem.Allocator, val: std.json.Value, conditions: &std.StringHashMap(void), out: &mut std.ArrayList([]u8)): !bool;`
- `export fn injectSubpath(alloc: std.mem.Allocator, items: [][]u8, sub: &[]u8): !void;`
- `export fn walkMap(alloc: std.mem.Allocator, pkg_name: &[]u8, mapping: std.json.ObjectMap, entry: &[]u8, opts: ResolveOptions): !ResolveResult;`
- `export fn getPkgName(pkg: std.json.ObjectMap): &[]u8;`
- `export fn exportsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn importsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;`
- `export fn resolveValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn normalizeLegacyPath(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn legacyValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, opts: LegacyOptions): !LegacyResult;`
- `export fn exports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn imports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;`
- `export fn resolve(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn legacy(alloc: std.mem.Allocator, pkg_json: &[]u8, opts: LegacyOptions): !LegacyResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`resolve.exports@2.0.4`) (https://github.com/lukeed/resolve.exports), License: MIT
