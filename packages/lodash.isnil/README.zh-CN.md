[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lodash.isnil

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Checks if a value is null or undefined (migrated from npm/lodash.isnil@4.0.0)

## 安装与导入

```bash
cap add lodash.isnil
```

```cp
import { Nullable } from "lodash.isnil";
```

## 核心导出 API

- `export enum NilKind`
- `export fn Nullable(comptime T: type): type;`
- `export fn isNil(comptime T: type, value: T?): bool;`
- `export fn isNilTagged(comptime T: type, value: Nullable(T)): bool;`
- `export fn isNilKind(kind: NilKind): bool;`
