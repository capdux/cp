[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jiff-tzdb-platform

> 版本：`1.0.0` | 许可证：`Unlicense OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Platform-conditional bundled IANA Time Zone Database wrapper for Jiff (CP port of crates.io/jiff-tzdb-platform)

## 安装与导入

```bash
cap add jiff-tzdb-platform
```

```cp
import { usesBundledTzdbByDefault } from "jiff-tzdb-platform";
```

## 核心导出 API

- `export fn usesBundledTzdbByDefault(is_windows: bool, is_wasm: bool): bool;`
- `export fn hostUsesBundledTzdb(): bool;`
