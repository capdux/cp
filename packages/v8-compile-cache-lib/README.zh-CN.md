[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# v8-compile-cache-lib

> 版本：`3.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

FileSystemBlobStore and NativeCompileCache for V8 bytecode caching (npm/v8-compile-cache-lib@3.0.1)

## 安装与导入

```bash
cap add v8-compile-cache-lib
```

```cp
import { appendJsonEntry } from "v8-compile-cache-lib";
```

## 核心导出 API

- `export fn appendJsonEntry(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), key: &[]u8, inv: &[]u8, start: usize, end: usize): !void;`
- `export fn appendJsonStr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn stripShebang(content: &[]u8): &[]u8;`
- `export fn mkdirpSync(p: &[]u8): !void;`
- `export fn slashEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn supportsCachedData(): bool;`
- `export fn getCacheDir(allocator: std.mem.Allocator): ![]u8;`
- `export fn getMainName(allocator: std.mem.Allocator): ![]u8;`
- `export fn install(allocator: std.mem.Allocator, opts: InstallOptions): !InstallHandle?;`
