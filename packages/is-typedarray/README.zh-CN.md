[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-typedarray

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect whether or not an object is a Typed Array (npm is-typedarray@1.0.0 1:1 port in pure CP)

## 安装与导入

```bash
cap add is-typedarray
```

```cp
import { isTypedArrayTag } from "is-typedarray";
```

## 核心导出 API

- `export enum TypedArrayKind`
- `export fn isTypedArrayTag(tag: &[]u8): bool;`
- `export fn isStrictTypedArray(arr: JsValue): bool;`
- `export fn isLooseTypedArray(arr: JsValue): bool;`
- `export fn isTypedArray(arr: JsValue): bool;`
- `export fn strict(arr: JsValue): bool;`
- `export fn loose(arr: JsValue): bool;`
