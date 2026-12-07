[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# utf8-byte-length

> 版本：`1.0.5` | 许可证：`(WTFPL OR MIT)` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get utf8 byte length of string

## 安装与导入

```bash
cap add utf8-byte-length
```

```cp
import { isHighSurrogate } from "utf8-byte-length";
```

## 核心导出 API

- `export fn isHighSurrogate(codeUnit: u16): bool;`
- `export fn isLowSurrogate(codeUnit: u16): bool;`
- `export fn utf8ByteLength(input: &[]u8): usize;`
- `export fn utf8ByteLengthOpt(input: (&[]u8)?): !usize;`
- `export fn validatedByteLength(input: &[]u8): !usize;`
- `export fn codepointByteLength(cp: u32): usize;`
- `export fn codepointsByteLength(cps: &[]u32): usize;`
- `export fn utf16ByteLength(units: &[]u16): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`utf8-byte-length@1.0.5`)，许可证：(WTFPL OR MIT)
