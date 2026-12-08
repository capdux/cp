[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fast-json-stringify

> 版本：`7.4.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JSON Schema Draft-07 compiled fast JSON serializer with coercion, ISO date-time formatting, $ref resolver, combinators, validator, projection planner, and standalone codegen

## 安装与导入

```bash
cap add fast-json-stringify
```

```cp
import { fastJsonStringify } from "fast-json-stringify";
```

## 核心导出 API

- `export enum ObjectMechanism`
- `export fn fastJsonStringify(alloc: std.mem.Allocator, schema_json: &[]u8, value: JsonValue, opts: BuildOptions): ![]u8;`
