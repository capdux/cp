[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fs-monkey

> 版本：`1.1.0` | 许可证：`Unlicense` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Monkey-patches for filesystem and module resolution.

## 安装与导入

```bash
cap add fs-monkey
```

```cp
import { isSeparator } from "fs-monkey";
```

## 核心导出 API

- `export enum EntryKind`
- `export fn isSeparator(str: &[]u8, idx: usize, is_win: bool): bool;`
- `export fn removeTrailingSeparator(str: &[]u8, is_win: bool): &[]u8;`
- `export fn normalizePath(alloc: std.mem.Allocator, input: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn unixify(alloc: std.mem.Allocator, filepath: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;`
- `export fn correctPath(alloc: std.mem.Allocator, filepath: &[]u8, is_win: bool): ![]u8;`
- `export fn stripBom(content: &[]u8): &[]u8;`
- `export fn patchFs(alloc: std.mem.Allocator, vol: &mut VirtualVolume, target: &mut FsTarget): !FsPatchGuard;`
- `export fn patchRequire(alloc: std.mem.Allocator, vol: &mut VirtualVolume, unixify_paths: bool): ModuleResolver;`
