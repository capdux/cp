[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# malloc-buf

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Structs for handling malloc'd memory passed to CP — 1:1 port of crates.io/malloc_buf

## 安装与导入

```bash
cap add malloc-buf
```

```cp
import { validateUtf8 } from "malloc-buf";
```

## 核心导出 API

- `export fn validateUtf8(bytes: &[]u8): Utf8ErrorInfo?;`
- `export fn cStrLen(ptr: [*]&u8!): usize;`
