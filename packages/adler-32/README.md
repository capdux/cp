[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# adler-32

> Version: `1.3.1` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure CP Adler-32 checksum implementation modeled 1:1 after SheetJS adler-32

## Install & Import

```bash
cap add adler-32
```

```cp
import { toSignedI32 } from "adler-32";
```

## Core Exported API

- `export fn toSignedI32(u: u32): i32;`
- `export fn initWithSeed(seed: i32?): Adler32;`
- `export fn bstr(data: &[]u8, seed: i32?): i32;`
- `export fn buf(data: &[]u8, seed: i32?): i32;`
- `export fn str(data: &[]u8, seed: i32?): i32;`
- `export fn strUtf16(units: &[]u16, seed: i32?): i32;`
- `export fn bufUnsigned(data: &[]u8, seed: u32?): u32;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`adler-32@1.3.1`) (https://github.com/SheetJS/js-adler32), License: Apache-2.0
