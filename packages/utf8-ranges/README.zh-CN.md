[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# utf8-ranges

> 版本：`1.0.5` | 许可证：`Unlicense/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert ranges of Unicode scalar values to equivalent ranges of UTF-8 bytes (Utf8Range, Utf8Sequence, Utf8Sequences) — 1:1 port of crates.io/utf8-ranges

## 安装与导入

```bash
cap add utf8-ranges
```

```cp
import { maxScalarValue } from "utf8-ranges";
```

## 核心导出 API

- `export enum Utf8SequenceKind`
- `export fn maxScalarValue(nbytes: usize): u32;`
- `export fn matchesAny(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`
- `export fn matchesAnyExact(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`utf8-ranges@1.0.5`)，许可证：Unlicense/MIT
