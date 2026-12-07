[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# adler-32

> 版本：`1.3.1` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pure CP Adler-32 checksum implementation modeled 1:1 after SheetJS adler-32

## 安装与导入

```bash
cap add adler-32
```

```cp
import { toSignedI32 } from "adler-32";
```

## 核心导出 API

- `export fn toSignedI32(u: u32): i32;`
- `export fn initWithSeed(seed: i32?): Adler32;`
- `export fn bstr(data: &[]u8, seed: i32?): i32;`
- `export fn buf(data: &[]u8, seed: i32?): i32;`
- `export fn str(data: &[]u8, seed: i32?): i32;`
- `export fn strUtf16(units: &[]u16, seed: i32?): i32;`
- `export fn bufUnsigned(data: &[]u8, seed: u32?): u32;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`adler-32@1.3.1`)，许可证：Apache-2.0
