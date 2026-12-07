[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# has-unicode

> 版本：`2.0.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Try to guess if your terminal supports unicode

## 安装与导入

```bash
cap add has-unicode
```

```cp
import { getEnv } from "has-unicode";
```

## 核心导出 API

- `export fn getEnv(name: [:0:const]u8): (&[]u8)?;`
- `export fn hasUnicodeWithEnv(is_win: bool, lc_all: (&[]u8)?, lc_ctype: (&[]u8)?, lang: (&[]u8)?): bool;`
- `export fn hasUnicode(): bool;`
