[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unic-char-range

> 版本：`0.9.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UNIC — Unicode Character Tools — Character Range (CharRange, CharIter, surrogate-skipping step) — 1:1 port of crates.io/unic-char-range

## 安装与导入

```bash
cap add unic-char-range
```

```cp
import { isValidScalar } from "unic-char-range";
```

## 核心导出 API

- `export enum Ordering`
- `export enum BoundKind`
- `export fn isValidScalar(cp: u32): bool;`
- `export fn stepForward(ch: u32): u32;`
- `export fn stepBackward(ch: u32): u32;`
- `export fn charsClosed(start: u32, stop: u32): CharRange;`
- `export fn charsOpenRight(start: u32, stop: u32): CharRange;`
- `export fn charsAll(): CharRange;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unic-char-range@0.9.0`)，许可证：MIT/Apache-2.0
