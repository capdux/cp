[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-tempfile

> 版本：`27.0.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Git-style registered temporary files removed on drop or termination signals — pure CP port of crates.io/gix-tempfile

## 安装与导入

```bash
cap add gix-tempfile
```

```cp
import { new } from "gix-tempfile";
```

## 核心导出 API

- `export fn new(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn newWithPermissions(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn writableAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn writableAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn markAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !ClosedHandle;`
- `export fn markAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !ClosedHandle;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-tempfile@27.0.0`)，许可证：MIT OR Apache-2.0
