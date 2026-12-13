[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# delegate

> 版本：`0.13.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Method, field, trait UFCS, associated const, async, and enum match delegation macro engine (CP port of crates.io/delegate)

## 安装与导入

```bash
cap add delegate
```

```cp
import { validateSegmentKeyword } from "delegate";
```

## 核心导出 API

- `export fn validateSegmentKeyword(raw_header: &[]u8): !&[]u8;`
- `export fn delegate(allocator: std.mem.Allocator, segments: &[]DelegatedSegment): ![]u8;`
- `export fn totalDelegatedMethods(segments: &[]DelegatedSegment): usize;`
- `export fn extractOuterAttributes(allocator: std.mem.Allocator, src: &[]u8): !struct { attrs: [][]const u8, rest: []const u8 };`
