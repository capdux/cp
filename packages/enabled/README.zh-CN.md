[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# enabled

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if a certain debug flag is enabled — 1:1 port of npm/enabled

## 安装与导入

```bash
cap add enabled
```

```cp
import { isDelimiter } from "enabled";
```

## 核心导出 API

- `export fn isDelimiter(ch: u8): bool;`
- `export fn matchPattern(pattern: &[]u8, text: &[]u8): bool;`
- `export fn enabled(name: &[]u8, variable: &[]u8): bool;`
