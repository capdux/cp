[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# resolve.exports

> 版本：`2.0.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Correct, general-purpose, and configurable package.json exports, imports, and legacy resolver without file-system reliance

## 安装与导入

```bash
cap add resolve.exports
```

```cp
import { formatResolveError } from "resolve.exports";
```

## 核心导出 API

- `export enum LegacyBrowserMode`
- `export enum LegacyKind`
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

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`resolve.exports@2.0.4`)（https://github.com/lukeed/resolve.exports），许可证：MIT
