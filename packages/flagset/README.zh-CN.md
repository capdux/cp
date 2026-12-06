[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# flagset

> 版本：`0.4.7` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Type-safe, zero-dependency bit-flag sets (FlagSet, FlagSet8/16/32/64, FlagSchema, FlagSetIter, InvalidBits) — 1:1 port of crates.io/flagset

## 安装与导入

```bash
cap add flagset
```

```cp
import { popcountU64 } from "flagset";
```

## 核心导出 API

- `export fn popcountU64(v: u64): u32;`
- `export fn popcountU32(v: u32): u32;`
- `export fn popcountU16(v: u16): u32;`
- `export fn popcountU8(v: u8): u32;`
- `export fn lowestBitU64(v: u64): u64;`
- `export fn appendStr(out: &mut []u8, s: string);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`flagset@0.4.7`)，许可证：Apache-2.0
