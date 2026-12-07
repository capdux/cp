[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# serde-fmt

> 版本：`1.1.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lightweight Debug/Display formatter for structured and serializable values — 1:1 port of crates.io/serde_fmt

## 安装与导入

```bash
cap add serde-fmt
```

```cp
import { ToDebug } from "serde-fmt";
```

## 核心导出 API

- `export enum FmtError`
- `export fn ToDebug(comptime T: type): type;`
- `export fn toDebug(v: auto): ToDebug(@TypeOf(v));`
- `export fn toWriter(v: auto, out: &mut FmtBuffer): !void;`
- `export fn toString(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn toStringPretty(allocator: std.mem.Allocator, v: auto): ![]u8;`
- `export fn shortTypeName(full: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`serde_fmt@1.1.0`)，许可证：Apache-2.0 OR MIT
