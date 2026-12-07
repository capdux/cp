[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-wsl

> 版本：`0.4.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect if the process is running inside Windows Subsystem for Linux (WSL)

## 安装与导入

```bash
cap add is-wsl
```

```cp
import { containsMicrosoft } from "is-wsl";
```

## 核心导出 API

- `export fn containsMicrosoft(text: &[]u8): bool;`
- `export fn getOsRelease(alloc: std.mem.Allocator): ![]u8;`
- `export fn procVersionIncludesMicrosoft(): bool;`
- `export fn isWslFrom(is_linux: bool, os_release: (&[]u8)?, proc_version: (&[]u8)?, in_docker: bool): bool;`
- `export fn isWsl(): bool;`
- `export fn computeIsWsl(): bool;`
