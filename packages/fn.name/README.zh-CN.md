[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fn.name

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Extract names from functions

## 安装与导入

```bash
cap add fn.name
```

```cp
import { defaultTypeName } from "fn.name";
```

## 核心导出 API

- `export enum ValueKind`
- `export fn defaultTypeName(kind: ValueKind): &[]u8;`
- `export fn extractTypeTag(raw_tag: &[]u8): &[]u8;`
- `export fn extractNameFromSource(source: &[]u8): &[]u8;`
- `export fn name(fn_meta: FnMeta): &[]u8;`
