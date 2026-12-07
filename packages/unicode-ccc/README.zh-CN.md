[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unicode-ccc

> 版本：`0.4.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode Canonical Combining Class detection (Unicode 16.0.0) — 1:1 port of crates.io/unicode-ccc

## 安装与导入

```bash
cap add unicode-ccc
```

```cp
import { to_u8 } from "unicode-ccc";
```

## 核心导出 API

- `export enum CanonicalCombiningClass`
- `export fn to_u8(ccc: CanonicalCombiningClass): u8;`
- `export fn get_canonical_combining_class(c: u32): CanonicalCombiningClass;`
- `export fn getCanonicalCombiningClass(c: u32): CanonicalCombiningClass;`
