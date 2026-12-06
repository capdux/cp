[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-regexp

> 版本：`3.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if a value is a regular expression (npm is-regexp@3.1.0 1:1 port in pure CP)

## 安装与导入

```bash
cap add is-regexp
```

```cp
import { isRegexpTag } from "is-regexp";
```

## 核心导出 API

- `export enum ValueKind`
- `export fn isRegexpTag(tag: &[]u8): bool;`
- `export fn isRegexp(value: ValueTag): bool;`
- `export fn isRegexpLiteral(input: &[]u8): bool;`
