[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# extract-zip

> 版本：`2.0.1` | 许可证：`BSD-2-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unzip written in pure CP with safe path extraction and mode handling

## 安装与导入

```bash
cap add extract-zip
```

```cp
import { parseCliArgs } from "extract-zip";
```

## 核心导出 API

- `export fn parseCliArgs(args: &[]&[]u8, default_cwd: &[]u8): CliArgs ! ExtractError;`
- `export fn isAbsoluteTarget(dir: &[]u8): bool;`
- `export fn isMacOsxMetadata(name: &[]u8): bool;`
- `export fn extractUnixMode(external_attr: u32): u32;`
- `export fn isSymlinkMode(mode: u32): bool;`
- `export fn isDirectoryEntry(name: &[]u8, version_made_by: u16, external_attr: u32): bool;`
- `export fn hasParentTraversal(rel_path: &[]u8): bool;`
- `export fn extractFromBytes(alloc: std.mem.Allocator, zip_bytes: &[]u8, opts: ExtractOptions): ExtractResult ! ExtractError;`
- `export fn extract(alloc: std.mem.Allocator, zip_path: &[]u8, opts: ExtractOptions): ExtractResult ! ExtractError;`
