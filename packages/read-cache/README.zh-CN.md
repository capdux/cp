[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# read-cache

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Reads and caches the entire contents of a file until it is modified (mtime-based cache invalidation).

## 安装与导入

```bash
cap add read-cache
```

```cp
import { getIo } from "read-cache";
```

## 核心导出 API

- `export fn getIo(): std.Io;`
- `export fn resolvePath(path: &[]u8, buf: []u8): &[]u8;`
- `export fn convert(alloc: std.mem.Allocator, content: &[]u8, encoding: (&[]u8)?): ![]u8;`
