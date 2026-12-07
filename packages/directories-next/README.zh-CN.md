[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# directories-next

> 版本：`2.0.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Platform-specific standard directory paths (BaseDirs, UserDirs, ProjectDirs) for Linux/XDG, macOS, Windows, and WASM — 1:1 port of crates.io/directories-next

## 安装与导入

```bash
cap add directories-next
```

```cp
import { isAbsolutePosixPath } from "directories-next";
```

## 核心导出 API

- `export enum Platform`
- `export fn isAbsolutePosixPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn isAbsoluteWindowsPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn getEnvVar(key: [*:0]&u8!): (&[]u8)?;`
- `export fn joinWithSep(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8, sep: u8): ![]u8;`
- `export fn popPosixParent(path: &[]u8): &[]u8;`
- `export fn freeOpt(allocator: std.mem.Allocator, p: ([]u8)?);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`directories-next@2.0.0`)，许可证：MIT OR Apache-2.0
