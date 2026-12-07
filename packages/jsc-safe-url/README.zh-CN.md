[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jsc-safe-url

> 版本：`0.2.4` | 许可证：`0BSD` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert between normal URLs and JavaScriptCore-safe query-free URLs in pure CP (1:1 port of robhogan/jsc-safe-url)

## 安装与导入

```bash
cap add jsc-safe-url
```

```cp
import { rfc3986Parse } from "jsc-safe-url";
```

## 核心导出 API

- `export fn rfc3986Parse(url: &[]u8): ParsedUri;`
- `export fn isJscSafeUrl(url: &[]u8): bool;`
- `export fn toNormalUrl(alloc: std.mem.Allocator, url_to_normalize: &[]u8): ![]u8;`
- `export fn toJscSafeUrl(alloc: std.mem.Allocator, url_to_convert: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`jsc-safe-url@0.2.4`)，许可证：0BSD
