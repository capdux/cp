[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# simple-get

> 版本：`4.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lightweight HTTP request option normalizer, redirect policy engine, and method helpers (migrated from npm/simple-get@4.0.1)

## 安装与导入

```bash
cap add simple-get
```

```cp
import { parseUrlParts } from "simple-get";
```

## 核心导出 API

- `export fn parseUrlParts(raw: &[]u8): struct { protocol: []const u8, host: []const u8, path: []const u8 };`
- `export fn normalizeRequest(allocator: std.mem.Allocator, opts: RequestOptions): !NormalizedRequest;`
- `export fn applyRedirect(allocator: std.mem.Allocator, req: &mut NormalizedRequest, status_code: u16, location: &[]u8): !void;`
