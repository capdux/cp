[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-nan

> 版本：`1.3.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ES6-compliant shim for Number.isNaN - the global isNaN returns false positives

## 安装与导入

```bash
cap add is-nan
```

```cp
import { isNaN } from "is-nan";
```

## 核心导出 API

- `export fn isNaN(value: f64): bool;`
- `export fn isNaNF32(value: f32): bool;`
- `export fn isNaNValue(value: JsValue): bool;`
- `export fn isNaNJson(value: JsonValue): bool;`
- `export fn implementation(value: f64): bool;`
- `export fn getPolyfill(): IsNaNFn;`
- `export fn shim(): IsNaNFn;`
