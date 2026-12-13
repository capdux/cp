[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# npm-normalize-package-bin

> Version: `6.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Turn any flavor of allowable package.json bin into a normalized object

## Install & Import

```bash
cap add npm-normalize-package-bin
```

```cp
import { posixBasename } from "npm-normalize-package-bin";
```

## Core Exported API

- `export class BinEntry`
- `export enum BinFieldKind`
- `export class PackageManifest`
- `export class CleanBinEntry`
- `export class NormalizedPackage`
- `export fn posixBasename(input: &[]u8): &[]u8;`
- `export fn posixJoinRootSlice(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: &[]u8): ![]u8;`
- `export fn sanitizeBinTarget(allocator: std.mem.Allocator, target: &[]u8): ![]u8;`
- `export fn removeBin(allocator: std.mem.Allocator, pkg: PackageManifest): NormalizedPackage;`
- `export fn normalizeObject(allocator: std.mem.Allocator, pkg_name: (&[]u8)?, orig: &[]BinEntry): !NormalizedPackage;`
- `export fn normalizeString(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalizeArray(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalize(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
