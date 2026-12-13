[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# utf8-byte-length

> Version: `1.0.5` | License: `(WTFPL OR MIT)` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get utf8 byte length of string

## Install & Import

```bash
cap add utf8-byte-length
```

```cp
import { isHighSurrogate } from "utf8-byte-length";
```

## Core Exported API

- `export error Utf8ByteLengthError { ExpectedString, InvalidUtf8 }`
- `export fn isHighSurrogate(codeUnit: u16): bool;`
- `export fn isLowSurrogate(codeUnit: u16): bool;`
- `export fn utf8ByteLength(input: &[]u8): usize;`
- `export fn utf8ByteLengthOpt(input: (&[]u8)?): !usize;`
- `export fn validatedByteLength(input: &[]u8): !usize;`
- `export fn codepointByteLength(cp: u32): usize;`
- `export fn codepointsByteLength(cps: &[]u32): usize;`
- `export fn utf16ByteLength(units: &[]u16): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`utf8-byte-length@1.0.5`) (https://github.com/parshap/utf8-byte-length), License: (WTFPL OR MIT)
