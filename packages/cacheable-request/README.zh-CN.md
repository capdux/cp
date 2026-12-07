[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cacheable-request

> 版本：`13.0.19` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Wrap native HTTP requests with RFC compliant cache support.

## 安装与导入

```bash
cap add cacheable-request
```

```cp
import { parseWithWhatwg } from "cacheable-request";
```

## 核心导出 API

- `export fn parseWithWhatwg(raw: &[]u8): !ParsedUrl;`
- `export fn normalizeUrlObject(u: ParsedUrl): ParsedUrl;`
- `export fn formatNormalizedUrl(alloc: std.mem.Allocator, u: ParsedUrl): ![]u8;`
