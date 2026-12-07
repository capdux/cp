[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-data-descriptor

> 版本：`2.1.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if a value has the characteristics of a valid JavaScript data descriptor

## 安装与导入

```bash
cap add is-data-descriptor
```

```cp
import { isObject } from "is-data-descriptor";
```

## 核心导出 API

- `export enum JsType`
- `export fn isObject(kind: JsType): bool;`
- `export fn isDataDescriptor(entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorProp(own_props: &[]NamedDescriptor, key: &[]u8): bool;`
