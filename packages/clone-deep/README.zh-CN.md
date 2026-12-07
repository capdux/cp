[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# clone-deep

> 版本：`4.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Recursively (deep) clone JSON and structured values

## 安装与导入

```bash
cap add clone-deep
```

```cp
import { cloneDeep } from "clone-deep";
```

## 核心导出 API

- `export fn cloneDeep(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn cloneDeepWith(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneObjectDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneArrayDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn freeDeepClone(alloc: std.mem.Allocator, val: JsonValue);`
