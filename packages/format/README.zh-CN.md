[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# format

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

printf-like string formatting (%s, %d, %i, %f, %j, %o, %b, %c, %x, %X, %%) with precision and extra args

## 安装与导入

```bash
cap add format
```

```cp
import { argAsInt } from "format";
```

## 核心导出 API

- `export fn argAsInt(arg: FormatArg): i64;`
- `export fn argAsFloat(arg: FormatArg): f64;`
- `export fn appendArgStr(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendArgJson(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendFixedFloat(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), raw: f64, prec: usize, leading_zero: bool): !void;`
- `export fn format(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
- `export fn vsprintf(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
