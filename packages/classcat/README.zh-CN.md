[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# classcat

> 版本：`5.0.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Build a class attribute string quickly.

## 安装与导入

```bash
cap add classcat
```

```cp
import { appendClass } from "classcat";
```

## 核心导出 API

- `export fn appendClass(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), names: ClassValue): void ! std.mem.Allocator.Error;`
- `export fn cc(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn classcat(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn ccArray(allocator: std.mem.Allocator, items: &[]ClassValue): ![]u8;`
- `export fn ccObject(allocator: std.mem.Allocator, entries: &[]ClassEntry): ![]u8;`
