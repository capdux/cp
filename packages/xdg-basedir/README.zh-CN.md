[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# xdg-basedir

> 版本：`5.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get XDG Base Directory paths (xdgData, xdgConfig, xdgState, xdgCache, xdgRuntime, xdgDataDirectories, xdgConfigDirectories)

## 安装与导入

```bash
cap add xdg-basedir
```

```cp
import { getEnvSlice } from "xdg-basedir";
```

## 核心导出 API

- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8);`
