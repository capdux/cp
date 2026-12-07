[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-what

> 版本：`5.5.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JS type check functions for runtime and JSON values (isString, isNumber, isPlainObject, isEmptyObject, etc.)

## 安装与导入

```bash
cap add is-what
```

```cp
import { getType } from "is-what";
```

## 核心导出 API

- `export enum JsTag`
- `export fn getType(payload: JsValue): &[]u8;`
- `export fn isUndefined(payload: JsValue): bool;`
- `export fn isNull(payload: JsValue): bool;`
- `export fn isNullOrUndefined(payload: JsValue): bool;`
- `export fn isBoolean(payload: JsValue): bool;`
- `export fn isNumber(payload: JsValue): bool;`
- `export fn isNaNValue(payload: JsValue): bool;`
- `export fn isInteger(payload: JsValue): bool;`
- `export fn isPositiveNumber(payload: JsValue): bool;`
- `export fn isNegativeNumber(payload: JsValue): bool;`
- `export fn isPositiveInteger(payload: JsValue): bool;`
- `export fn isNegativeInteger(payload: JsValue): bool;`
- `export fn isBigInt(payload: JsValue): bool;`
- `export fn isString(payload: JsValue): bool;`
- `export fn isEmptyString(payload: JsValue): bool;`
- `export fn isFullString(payload: JsValue): bool;`
- `export fn isHexDecimal(payload: JsValue): bool;`
- `export fn isSymbol(payload: JsValue): bool;`
- `export fn isPrimitive(payload: JsValue): bool;`
- `export fn isArray(payload: JsValue): bool;`
- `export fn isEmptyArray(payload: JsValue): bool;`
- `export fn isFullArray(payload: JsValue): bool;`
- `export fn isPlainObject(payload: JsValue): bool;`
- `export fn isObject(payload: JsValue): bool;`
- `export fn isAnyObject(payload: JsValue): bool;`
- `export fn isObjectLike(payload: JsValue): bool;`
- `export fn isEmptyObject(payload: JsValue): bool;`
- `export fn isFullObject(payload: JsValue): bool;`
- `export fn isFunction(payload: JsValue): bool;`
- `export fn isDate(payload: JsValue): bool;`
- `export fn isRegExp(payload: JsValue): bool;`
- `export fn isMap(payload: JsValue): bool;`
- `export fn isSet(payload: JsValue): bool;`
- `export fn isWeakMap(payload: JsValue): bool;`
- `export fn isWeakSet(payload: JsValue): bool;`
- `export fn isPromise(payload: JsValue): bool;`
- `export fn isError(payload: JsValue): bool;`
- `export fn isBlob(payload: JsValue): bool;`
- `export fn isFile(payload: JsValue): bool;`
- `export fn isIterable(payload: JsValue): bool;`
- 完整签名请参阅 [src/index.d.cp](./src/index.d.cp)

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`is-what@5.5.7`)，许可证：MIT
