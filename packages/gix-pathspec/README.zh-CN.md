[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-pathspec

> 版本：`0.23.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parse git path specifications and match paths — 1:1 port of crates.io/gix-pathspec

## 安装与导入

```bash
cap add gix-pathspec
```

```cp
import { parse } from "gix-pathspec";
```

## 核心导出 API

- `export enum Case`
- `export enum SearchMode`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, default: Defaults): Pattern ! PathspecError;`
