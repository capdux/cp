[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# obuf

> 版本：`1.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Offset buffer for fast multi-chunk binary parsing without eager concatenation.

## 安装与导入

```bash
cap add obuf
```

```cp
import { readU16LEAt } from "obuf";
```

## 核心导出 API

- `export fn readU16LEAt(buf: &[]u8, off: usize): u16;`
- `export fn readU32LEAt(buf: &[]u8, off: usize): u32;`
- `export fn signedInt8(num: u8): i8;`
- `export fn signedInt16(num: u16): i16;`
- `export fn signedInt24(num: u32): i32;`
- `export fn signedInt32(num: u32): i32;`
