[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# from-variant

> 版本：`4.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Derive From<T> implementations for single-field tuple enum variants with #[from_variant(ignore)] support (migrated from crates.io/from_variant)

## 安装与导入

```bash
cap add from-variant
```

```cp
import { isIgnoredAttr } from "from-variant";
```

## 核心导出 API

- `export fn isIgnoredAttr(attr_str: &[]u8): bool;`
- `export fn deriveFromVariant(allocator: std.mem.Allocator, spec: EnumSpec): ![]u8;`
