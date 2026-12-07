[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ignore-walk

> 版本：`9.0.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Walk a directory tree respecting hierarchical .gitignore/.npmignore/.ignore rules (port of npm/ignore-walk)

## 安装与导入

```bash
cap add ignore-walk
```

```cp
import { joinPath } from "ignore-walk";
```

## 核心导出 API

- `export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, name: &[]u8): ![]u8;`
- `export fn sliceRelative(root: &[]u8, abs_path: &[]u8): &[]u8;`
- `export fn readDirEntries(alloc: std.mem.Allocator, dir_path: &[]u8, follow: bool): !std.ArrayListUnmanaged(DirEntry);`
- `export fn lessThanString(_ctx: void, a: []u8, b: []u8): bool;`
- `export fn walkSync(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn walk(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;`
- `export fn freeResults(alloc: std.mem.Allocator, results: [][]u8);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`ignore-walk@9.0.1`)，许可证：ISC
