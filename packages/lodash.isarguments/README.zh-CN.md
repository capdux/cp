[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lodash.isarguments

> 版本：`3.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The lodash method _.isArguments exported as a module

## 安装与导入

```bash
cap add lodash.isarguments
```

```cp
import { objectToString } from "lodash.isarguments";
```

## 核心导出 API

- `export enum JsValueKind`
- `export fn objectToString(value: JsValue): &[]u8;`
- `export fn hasOwnCallee(value: JsValue): bool;`
- `export fn propertyIsEnumerableCallee(value: JsValue): bool;`
- `export fn isObject(value: JsValue): bool;`
- `export fn isObjectLike(value: JsValue): bool;`
- `export fn isFunction(value: JsValue): bool;`
- `export fn isLength(value: f64?): bool;`
- `export fn isLengthInt(value: i64): bool;`
- `export fn isArrayLike(value: JsValue): bool;`
- `export fn isArrayLikeObject(value: JsValue): bool;`
- `export fn isArguments(value: JsValue): bool;`
