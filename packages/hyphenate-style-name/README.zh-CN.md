[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hyphenate-style-name

> 版本：`1.1.0` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Hyphenates a camelcased CSS property name

## 安装与导入

```bash
cap add hyphenate-style-name
```

```cp
import { hyphenateStyleName } from "hyphenate-style-name";
```

## 核心导出 API

- `export fn hyphenateStyleName(alloc: std.mem.Allocator, name: string): ![]u8;`
