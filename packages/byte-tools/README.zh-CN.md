[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# byte-tools

> 版本：`0.3.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Bytes related utility functions (1:1 port of crates.io/byte-tools)

## 安装与导入

```bash
cap add byte-tools
```

```cp
import { copy } from "byte-tools";
```

## 核心导出 API

- `export fn copy(src: &[]u8, dst: []u8);`
- `export fn zero(dst: []u8);`
- `export fn set(dst: []u8, value: u8);`
- `export fn copyChecked(src: &[]u8, dst: []u8): bool;`
