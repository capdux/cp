[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cacheable-lookup

> 版本：`7.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A cacheable dns.lookup(...) that respects TTL.

## 安装与导入

```bash
cap add cacheable-lookup
```

```cp
import { map4to6 } from "cacheable-lookup";
```

## 核心导出 API

- `export enum LookupSource`
- `export fn map4to6(alloc: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(DnsEntry)): !void;`
- `export fn freeEntries(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(DnsEntry));`
