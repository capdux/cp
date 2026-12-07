[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# auto-bind

> 版本：`5.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Automatically bind methods to their class instance with include/exclude filtering

## 安装与导入

```bash
cap add auto-bind
```

```cp
import { matchesAny } from "auto-bind";
```

## 核心导出 API

- `export fn matchesAny(patterns: &[]Pattern, key: &[]u8): bool;`
- `export fn shouldBind(key: &[]u8, opts: Options): bool;`
- `export fn autoBind(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
- `export fn autoBindReact(alloc: std.mem.Allocator, props: &[]PropertyDesc, opts: Options): ![]&[]u8;`
