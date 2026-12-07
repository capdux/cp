[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pvtsutils

> 版本：`1.3.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Typed-array, BufferSource, hex, base64, base64url, UTF-8 and UTF-16 converter utilities. (npm pvtsutils 1:1 port in pure CP)

## 安装与导入

```bash
cap add pvtsutils
```

```cp
import { assign } from "pvtsutils";
```

## 核心导出 API

- `export fn assign(alloc: std.mem.Allocator, target: &mut std.ArrayList(PropEntry), sources: &[]&[]PropEntry): !void;`
- `export fn combine(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;`
- `export fn isEqual(bytes1: &[]u8, bytes2: &[]u8): bool;`
