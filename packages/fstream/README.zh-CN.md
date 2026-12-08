[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fstream

> 版本：`1.0.12` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Advanced filesystem streaming readers, writers, directory walkers, link handlers, and proxy streams (npm/fstream@1.0.12)

## 安装与导入

```bash
cap add fstream
```

```cp
import { getType } from "fstream";
```

## 核心导出 API

- `export fn getType(path: &[]u8, follow: bool): !EntryType;`
- `export fn createReader(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader;`
- `export fn createWriter(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter;`
- `export fn collect(allocator: std.mem.Allocator, path: &[]u8, entry_type: EntryType): StreamCollector;`
