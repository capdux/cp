[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lodash.isfunction

> 版本：`3.0.9` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The lodash method _.isFunction exported as a module

## 安装与导入

```bash
cap add lodash.isfunction
```

```cp
import { intrinsicToStringTag } from "lodash.isfunction";
```

## 核心导出 API

- `export enum JsValueKind`
- `export fn intrinsicToStringTag(kind: JsValueKind): &[]u8;`
- `export fn objectToString(value: JsValue): &[]u8;`
- `export fn getRawTag(value: &mut JsValue): &[]u8;`
- `export fn baseGetTag(value: JsValue): &[]u8;`
- `export fn isObject(value: JsValue): bool;`
- `export fn isFunctionTag(tag: &[]u8): bool;`
- `export fn isFunction(value: JsValue): bool;`
- `export fn isFnType(comptime T: type): bool;`
