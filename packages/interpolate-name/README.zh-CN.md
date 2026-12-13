[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# interpolate-name

> 版本：`0.2.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Procedural macro expanders for #[interpolate_name] and #[interpolate_test] (CP port of crates.io/interpolate_name)

## 安装与导入

```bash
cap add interpolate-name
```

```cp
import { isIdentChar } from "interpolate-name";
```

## 核心导出 API

- `export class ParsedFnHeader`
- `export class PartitionedAttrs`
- `export fn isIdentChar(c: u8): bool;`
- `export fn parseFnAttrsAndName(item: &[]u8): !ParsedFnHeader;`
- `export fn fnName(item: &[]u8): !&[]u8;`
- `export fn partitionFnAttributes(allocator: std.mem.Allocator, item: &[]u8): !PartitionedAttrs;`
- `export fn interpolateName(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
- `export fn interpolateTest(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
