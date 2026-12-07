[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# global-modules

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The directory used by npm for globally installed packages

## 安装与导入

```bash
cap add global-modules
```

```cp
import { isWinPlatform } from "global-modules";
```

## 核心导出 API

- `export fn isWinPlatform(env: PrefixEnv): bool;`
- `export fn resolveModulesFromPrefix(alloc: std.mem.Allocator, prefix: &[]u8, env: PrefixEnv): ![]u8;`
- `export fn getGlobalModules(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;`
- `export fn getPath(alloc: std.mem.Allocator): ![]u8;`
