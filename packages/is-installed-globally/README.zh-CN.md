[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-installed-globally

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if a package directory is installed globally under npm, yarn, or nvm global paths.

## 安装与导入

```bash
cap add is-installed-globally
```

```cp
import { realpathOrSelf } from "is-installed-globally";
```

## 核心导出 API

- `export fn realpathOrSelf(alloc: std.mem.Allocator, dir: &[]u8): ![]u8;`
- `export fn isInsideDir(alloc: std.mem.Allocator, real_dir: &[]u8, parent: &[]u8): bool;`
- `export fn matchSemverPrefix(s: &[]u8): usize?;`
- `export fn isNvmGlobalPath(alloc: std.mem.Allocator, real_dir: &[]u8, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;`
- `export fn isInstalledGloballyForDir(alloc: std.mem.Allocator, dir: &[]u8, env: GlobalDirsEnv, nvm_dir: (&[]u8)?, nvm_home: (&[]u8)?): bool;`
