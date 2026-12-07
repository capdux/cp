[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# style-mod

> 版本：`4.1.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Scoped CSS rule generator with selector prefixing, & nesting expansion, @media/@keyframes handling, and stylesheet mount model

## 安装与导入

```bash
cap add style-mod
```

```cp
import { splitSelector } from "style-mod";
```

## 核心导出 API

- `export enum StyleEntryKind`
- `export fn splitSelector(alloc: std.mem.Allocator, selector: &[]u8): ![][]u8;`
- `export fn freeSlices(alloc: std.mem.Allocator, slices: [][]u8);`
- `export fn formatPropName(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn expandAmpersand(alloc: std.mem.Allocator, prop: &[]u8, parents: &[]&[]u8): ![][]u8;`
- `export fn renderRule(alloc: std.mem.Allocator, selectors: &[]&[]u8, entries: &[]StyleEntry, is_empty_at: bool, target: &mut std.ArrayList([]u8), is_keyframes: bool, opts: StyleOptions): !void;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`style-mod@4.1.5`)，许可证：MIT
