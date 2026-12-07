[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# text-hex

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate a hex color from the given text — 1:1 port of npm/text-hex

## 安装与导入

```bash
cap add text-hex
```

```cp
import { toInt32 } from "text-hex";
```

## 核心导出 API

- `export fn toInt32(x: f64): i32;`
- `export fn hashText(str: &[]u8): f64;`
- `export fn colorValue(str: &[]u8): u32;`
- `export fn hexBuf(str: &[]u8): [7]u8;`
- `export fn hex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn textHex(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
