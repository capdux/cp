[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# wide-align

> 版本：`1.1.5` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode display-width aware left/center/right string alignment in pure CP (port of iarna/wide-align)

## 安装与导入

```bash
cap add wide-align
```

```cp
import { isSpace } from "wide-align";
```

## 核心导出 API

- `export fn isSpace(ch: u8): bool;`
- `export fn trimLeft(s: &[]u8): &[]u8;`
- `export fn trimRight(s: &[]u8): &[]u8;`
- `export fn trimBoth(s: &[]u8): &[]u8;`
- `export fn createPadding(alloc: std.mem.Allocator, width: usize): ![]u8;`
- `export fn buildAligned(alloc: std.mem.Allocator, pad_left: usize, body: &[]u8, pad_right: usize): ![]u8;`
- `export fn left(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn right(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn center(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`wide-align@1.1.5`)，许可证：ISC
