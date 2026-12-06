[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# object-is

> 版本：`1.1.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ES2015-compliant shim for Object.is - differentiates between -0 and +0 (npm object-is 1:1 port in pure CP)

## 安装与导入

```bash
cap add object-is
```

```cp
import { numberIsNaN } from "object-is";
```

## 核心导出 API

- `export fn numberIsNaN(value: f64): bool;`
- `export fn numberIsNaN32(value: f32): bool;`
- `export fn isF64(a: f64, b: f64): bool;`
- `export fn isF32(a: f32, b: f32): bool;`
- `export fn isI64(a: i64, b: i64): bool;`
- `export fn isBool(a: bool, b: bool): bool;`
- `export fn isString(a: &[]u8, b: &[]u8): bool;`
- `export fn implementation(a: JsValue, b: JsValue): bool;`
- `export fn is(a: JsValue, b: JsValue): bool;`
- `export fn getPolyfill(): ObjectIsFn;`
- `export fn shim(): ObjectIsFn;`
- `export fn autoShim(): ObjectIsFn;`
