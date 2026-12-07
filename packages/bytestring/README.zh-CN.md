[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# bytestring

> 版本：`1.6.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UTF-8 encoded read-only string using Bytes as storage — 1:1 port of crates.io/bytestring

## 安装与导入

```bash
cap add bytestring
```

```cp
import { isAsciiSlice } from "bytestring";
```

## 核心导出 API

- `export fn isAsciiSlice(slice: &[]u8): bool;`
- `export fn validateUtf8Strict(bytes: &[]u8): Utf8Error?;`
- `export fn validateUtf8(bytes: &[]u8): Utf8Error?;`
- `export fn isCharBoundary(s: &[]u8, idx: usize): bool;`
- `export fn isUtf8CharBoundary(s: &[]u8, idx: usize): bool;`
