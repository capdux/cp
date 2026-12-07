[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# global-dirs

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the directory of globally installed packages and binaries for npm and yarn

## 安装与导入

```bash
cap add global-dirs
```

```cp
import { getEnv } from "global-dirs";
```

## 核心导出 API

- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn pathExists(p: &[]u8): bool;`
- `export fn readRc(alloc: std.mem.Allocator, file_path: &[]u8): ([]u8)?;`
- `export fn getGlobalNpmrc(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;`
- `export fn getDefaultNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;`
- `export fn getNpmPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv): ![]u8;`
- `export fn getYarnWindowsDirectory(alloc: std.mem.Allocator, env: GlobalDirsEnv): !([]u8)?;`
- `export fn getYarnPrefix(alloc: std.mem.Allocator, env: GlobalDirsEnv, npm_prefix: &[]u8): ![]u8;`
- `export fn resolveGlobalDirs(alloc: std.mem.Allocator, env: GlobalDirsEnv): !GlobalDirs;`
