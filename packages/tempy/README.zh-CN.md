[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tempy

> 版本：`3.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get a random temporary file or directory path

## 安装与导入

```bash
cap add tempy
```

```cp
import { assertSafePathComponent } from "tempy";
```

## 核心导出 API

- `export fn assertSafePathComponent(component: &[]u8): void ! TempyError;`
- `export fn uniqueString(allocator: std.mem.Allocator): ![]u8;`
- `export fn rootTemporaryDirectory(allocator: std.mem.Allocator): ![]u8;`
- `export fn ensureDirRecursive(dir_path: &[]u8);`
- `export fn joinTwo(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn resolveParentDirectory(allocator: std.mem.Allocator, parent_dir: &[]u8, root_dir: (&[]u8)?): ![]u8;`
- `export fn getPath(allocator: std.mem.Allocator, prefix: &[]u8, parent_dir: (&[]u8)?, root_dir: (&[]u8)?): ![]u8;`
- `export fn temporaryDirectory(allocator: std.mem.Allocator, opts: TempDirOptions): ![]u8;`
- `export fn temporaryFile(allocator: std.mem.Allocator, opts: TempFileOptions): ![]u8;`
- `export fn temporaryWriteSync(allocator: std.mem.Allocator, content: &[]u8, opts: TempFileOptions): ![]u8;`
