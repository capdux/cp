[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# void-elements

> 版本：`3.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Array and lookup table of void elements defined by the HTML specification.

## 安装与导入

```bash
cap add void-elements
```

```cp
import { isVoidElement } from "void-elements";
```

## 核心导出 API

- `export fn isVoidElement(tag: &[]u8): bool;`
- `export fn isVoidElementIgnoreCase(tag: &[]u8): bool;`
- `export fn allVoidElements(): &[]&[]u8;`
- `export fn lookup(tag: &[]u8): bool?;`
