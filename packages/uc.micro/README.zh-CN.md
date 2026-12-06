[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uc.micro

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Micro subset of Unicode character category matchers Any, Cc, Cf, P, S, Z (npm uc.micro 1:1 port in pure CP)

## 安装与导入

```bash
cap add uc.micro
```

```cp
import { inRanges } from "uc.micro";
```

## 核心导出 API

- `export enum Category`
- `export fn inRanges(ranges: &[]CodepointRange, cp: u21): bool;`
- `export fn isAny(cp: u21): bool;`
- `export fn isCc(cp: u21): bool;`
- `export fn isCf(cp: u21): bool;`
- `export fn isP(cp: u21): bool;`
- `export fn isS(cp: u21): bool;`
- `export fn isZ(cp: u21): bool;`
- `export fn classify(cp: u21): Category;`
- `export fn anyCodepointMatches(s: &[]u8, pred: (u21) => bool): bool;`
- `export fn testAny(s: &[]u8): bool;`
- `export fn testCc(s: &[]u8): bool;`
- `export fn testCf(s: &[]u8): bool;`
- `export fn testP(s: &[]u8): bool;`
- `export fn testS(s: &[]u8): bool;`
- `export fn testZ(s: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`uc.micro@3.0.0`)，许可证：MIT
