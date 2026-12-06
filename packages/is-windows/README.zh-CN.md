[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-windows

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if the platform is windows (npm is-windows@1.0.2 1:1 port in pure CP)

## 安装与导入

```bash
cap add is-windows
```

```cp
import { hostPlatform } from "is-windows";
```

## 核心导出 API

- `export fn hostPlatform(): &[]u8;`
- `export fn isWindowsPlatform(platform: (&[]u8)?): bool;`
- `export fn isMsysOrCygwin(ostype: (&[]u8)?): bool;`
- `export fn isWindowsEnv(platform: (&[]u8)?, ostype: (&[]u8)?): bool;`
- `export fn isWindows(): bool;`
