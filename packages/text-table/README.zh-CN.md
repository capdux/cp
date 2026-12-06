[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# text-table

> 版本：`0.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate borderless aligned ASCII text tables with left, right, center, and decimal-point alignment and custom stringLength support (npm text-table 1:1 port in pure CP)

## 安装与导入

```bash
cap add text-table
```

```cp
import { defaultStringLength } from "text-table";
```

## 核心导出 API

- `export fn defaultStringLength(s: string): usize;`
- `export fn dotindex(c: string): usize;`
- `export fn containsDot(c: string): bool;`
- `export fn measureLen(s: string, custom_fn: StringLengthFn?): usize;`
- `export fn getAlign(align_spec: &[]u8, ix: usize): u8;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn appendSpaces(buf: &mut std.ArrayList(u8), allocator: std.mem.Allocator, count: usize): !void;`
- `export fn table(allocator: std.mem.Allocator, rows: &[]&[]string, opts: Options): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`text-table@0.2.0`)，许可证：MIT
