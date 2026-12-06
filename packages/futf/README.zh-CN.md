[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# futf

> 版本：`0.1.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Handling fragments of UTF-8: classify and decode complete, surrogate, prefix, and suffix UTF-8 codepoints at arbitrary byte offsets in pure CP (ported 1:1 from Rust futf 0.1.5)

## 安装与导入

```bash
cap add futf
```

```cp
import { allCont } from "futf";
```

## 核心导出 API

- `export enum MeaningKind`
- `export enum ByteKind`
- `export fn allCont(buf: &[]u8): bool;`
- `export fn isValidUnicodeScalar(n: u32): bool;`
- `export fn decode(buf: &[]u8): Meaning?;`
- `export fn classify(buf: &[]u8, idx: usize): Codepoint?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`futf@0.1.5`)，许可证：MIT OR Apache-2.0
