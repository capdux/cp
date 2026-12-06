[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-ci

> 版本：`1.2.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Super lightweight CI environment checker. Just tells you if you're in CI or not without much fuss.

## 安装与导入

```bash
cap add is-ci
```

```cp
import { is_ci } from "is-ci";
```

## 核心导出 API

- `export fn is_ci(): bool;`
- `export fn isCi(): bool;`
- `export fn cached(): bool;`
- `export fn resetCache();`
- `export fn uncached(): bool;`
- `export fn uncachedFromEntries(entries: &[]EnvEntry): bool;`
- `export fn cliExitCode(): i32;`
- `export fn getEnv(name: [:0:const]u8): (&[]u8)?;`
- `export fn check(name: [:0:const]u8): bool;`
