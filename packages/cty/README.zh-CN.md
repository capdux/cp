[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cty

> 版本：`0.2.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Portable type aliases to C ABI primitive types (c_char, c_int, c_long, size_t, c_void, etc.) for FFI/bindgen (migrated from crates.io/cty@0.2.2)

## 安装与导入

```bash
cap add cty
```

```cp
import { isCharUnsigned } from "cty";
```

## 核心导出 API

- `export fn isCharUnsigned(): bool;`
- `export fn pointerWidthBits(): u16;`
- `export fn cIntBits(): u16;`
- `export fn cLongBits(): u16;`
- `export fn cCharBits(): u16;`
- `export fn isCharSigned(): bool;`
- `export fn byteToCChar(b: u8): CChar;`
- `export fn cCharToByte(c: CChar): u8;`
