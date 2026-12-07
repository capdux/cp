[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-id

> 版本：`0.3.7` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Determine whether characters have the ID_Start or ID_Continue properties according to Unicode Standard Annex #31

## 安装与导入

```bash
cap add unicode-id
```

```cp
import { isIdStart } from "unicode-id";
```

## 核心导出 API

- `export fn isIdStart(c: u21): bool;`
- `export fn isIdContinue(c: u21): bool;`
- `export fn isAsciiIdStart(b: u8): bool;`
- `export fn isAsciiIdContinue(b: u8): bool;`
- `export fn isValidIdentifier(s: &[]u8): bool;`
