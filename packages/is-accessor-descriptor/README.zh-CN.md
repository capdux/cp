[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-accessor-descriptor

> 版本：`3.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if a value has the characteristics of a valid JavaScript accessor descriptor

## 安装与导入

```bash
cap add is-accessor-descriptor
```

```cp
import { isObject } from "is-accessor-descriptor";
```

## 核心导出 API

- `export enum JsType`
- `export fn isObject(kind: JsType): bool;`
- `export fn isAccessorDescriptor(entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorProp(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool): bool;`
