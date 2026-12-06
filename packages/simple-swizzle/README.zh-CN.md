[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# simple-swizzle

> 版本：`0.2.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simply swizzle your arguments (npm simple-swizzle 1:1 port in pure CP)

## 安装与导入

```bash
cap add simple-swizzle
```

```cp
import { isArrayish } from "simple-swizzle";
```

## 核心导出 API

- `export fn isArrayish(arg: SwizzleArg): bool;`
- `export fn swizzle(allocator: std.mem.Allocator, args: &[]SwizzleArg): ![]SwizzleValue;`
- `export fn Wrapped(comptime Ret: type): type;`
- `export fn wrap(comptime Ret: type, handler: &(&[]SwizzleValue) => Ret): Wrapped(Ret);`
