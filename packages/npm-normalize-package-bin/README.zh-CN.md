[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# npm-normalize-package-bin

> 版本：`6.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Turn any flavor of allowable package.json bin into a normalized object

## 安装与导入

```bash
cap add npm-normalize-package-bin
```

```cp
import { posixBasename } from "npm-normalize-package-bin";
```

## 核心导出 API

- `export enum BinFieldKind`
- `export fn posixBasename(input: &[]u8): &[]u8;`
- `export fn posixJoinRootSlice(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: &[]u8): ![]u8;`
- `export fn sanitizeBinTarget(allocator: std.mem.Allocator, target: &[]u8): ![]u8;`
- `export fn removeBin(allocator: std.mem.Allocator, pkg: PackageManifest): NormalizedPackage;`
- `export fn normalizeObject(allocator: std.mem.Allocator, pkg_name: (&[]u8)?, orig: &[]BinEntry): !NormalizedPackage;`
- `export fn normalizeString(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalizeArray(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalize(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
