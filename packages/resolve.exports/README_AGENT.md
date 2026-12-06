# resolve.exports@2.0.4 (Agent Quickref)

> Correct, general-purpose, and configurable package.json exports, imports, and legacy resolver without file-system reliance | License: MIT
> Import: `import { ... } from "resolve.exports";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum LegacyBrowserMode`
- `export enum LegacyKind`

## Functions
- `export fn formatResolveError(alloc: std.mem.Allocator, is_condition_err: bool, pkg_name: &[]u8, specifier: &[]u8): ![]u8;`
- `export fn toName(alloc: std.mem.Allocator, pkg_name: &[]u8, entry: &[]u8, is_legacy: bool): ![]u8;`
- `export fn exportsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn importsValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;`
- `export fn resolveValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn legacyValue(alloc: std.mem.Allocator, pkg_val: std.json.Value, opts: LegacyOptions): !LegacyResult;`
- `export fn exports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn imports(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: &[]u8, opts: ResolveOptions): !ResolveResult?;`
- `export fn resolve(alloc: std.mem.Allocator, pkg_json: &[]u8, entry: (&[]u8)?, opts: ResolveOptions): !ResolveResult?;`
- `export fn legacy(alloc: std.mem.Allocator, pkg_json: &[]u8, opts: LegacyOptions): !LegacyResult;`
