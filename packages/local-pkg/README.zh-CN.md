[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# local-pkg

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Resolve local installed package directories and package.json metadata

## 安装与导入

```bash
cap add local-pkg
```

```cp
import { parentDir } from "local-pkg";
```

## 核心导出 API

- `export enum Platform`
- `export fn parentDir(p: &[]u8): (&[]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn join3(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;`
- `export fn extractPkgName(spec: &[]u8): &[]u8;`
- `export fn normalizePlatform(p: []u8, platform: Platform): []u8;`
- `export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8, stopAt: (&[]u8)?): !([]u8)?;`
- `export fn searchPackageJSON(alloc: std.mem.Allocator, startPath: &[]u8): !([]u8)?;`
- `export fn tryResolveInDir(alloc: std.mem.Allocator, dir: &[]u8, name: &[]u8): !([]u8)?;`
- `export fn resolveModule(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;`
- `export fn getPackageJsonPath(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;`
- `export fn isPackageExists(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): bool;`
- `export fn getPackageInfoSync(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;`
- `export fn getPackageInfo(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;`
- `export fn loadPackageJSONSync(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;`
- `export fn loadPackageJSON(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;`
- `export fn isPackageListedSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;`
- `export fn isPackageListed(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;`
