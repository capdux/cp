[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# supports-unicode

> 版本：`3.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detects whether a terminal supports unicode.

## 安装与导入

```bash
cap add supports-unicode
```

```cp
import { getEnv } from "supports-unicode";
```

## 核心导出 API

- `export enum Stream`
- `export fn getEnv(name: [*:0]&u8!): (&[]u8)?;`
- `export fn envEq(val: (&[]u8)?, expected: &[]u8): bool;`
- `export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;`
- `export fn isATty(stream: Stream): bool;`
- `export fn on(stream: Stream): bool;`
- `export fn supportsUnicodeFromEnv(is_windows: bool, has_ci: bool, has_wt: bool, conemu_task: (&[]u8)?, term_program: (&[]u8)?, term: (&[]u8)?, lc_all: (&[]u8)?, lc_ctype: (&[]u8)?, lang: (&[]u8)?): bool;`
- `export fn supportsUnicode(): bool;`
