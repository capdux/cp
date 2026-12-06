[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# psl-types

> 版本：`2.0.11` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Common types for the public suffix implementation crates (List, Suffix, Domain, Type, Info) — 1:1 port of crates.io/psl-types

## 安装与导入

```bash
cap add psl-types
```

```cp
import { typeOptEq } from "psl-types";
```

## 核心导出 API

- `export enum Ordering`
- `export enum Type`
- `export fn typeOptEq(a: Type?, b: Type?): bool;`
- `export fn stripDot(bytes: &[]u8): &[]u8;`
- `export fn endsWithDot(bytes: &[]u8): bool;`
- `export fn bytesEq(a: &[]u8, b: &[]u8): bool;`
- `export fn bytesCmp(a: &[]u8, b: &[]u8): Ordering;`
- `export fn fnv1aHash(bytes: &[]u8): u64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`psl-types@2.0.11`)，许可证：MIT/Apache-2.0
