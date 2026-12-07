[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ansi-html-community

> 版本：`0.0.8` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

An elegant lib that converts ANSI escape coded text to HTML

## 安装与导入

```bash
cap add ansi-html-community
```

```cp
import { containsSeq } from "ansi-html-community";
```

## 核心导出 API

- `export fn containsSeq(items: &[]string, seq: string): bool;`
- `export fn isOpenSeq(seq: string): bool;`
- `export fn ansiHtml(alloc: std.mem.Allocator, text: string): ![]u8;`
