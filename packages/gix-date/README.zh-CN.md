[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-date

> 版本：`0.19.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project parsing dates the way git does — 1:1 port of crates.io/gix-date

## 安装与导入

```bash
cap add gix-date
```

```cp
import { parse } from "gix-date";
```

## 核心导出 API

- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, now: ZonedDateTime?): ParseTimeResult;`
