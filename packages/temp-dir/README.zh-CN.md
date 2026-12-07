[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# temp-dir

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the real path of the system temp directory

## 安装与导入

```bash
cap add temp-dir
```

```cp
import { realpath } from "temp-dir";
```

## 核心导出 API

- `export fn realpath(path: [*:0]&u8!, resolved_path: [*]u8!?): [*:0]u8!?;`
- `export fn free(ptr: (&mut anyopaque)?);`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn trimTrailingSlashes(path: &[]u8): &[]u8;`
- `export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;`
- `export fn resolveRealpath(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn temporaryDirectory(allocator: std.mem.Allocator): ![]u8;`
