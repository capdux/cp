[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# buffers

> 版本：`0.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Treat a collection of Buffers as a single contiguous partially mutable Buffer — 1:1 port of npm/buffers

## 安装与导入

```bash
cap add buffers
```

```cp
import { createBuffers } from "buffers";
```

## 核心导出 API

- `export fn createBuffers(allocator: std.mem.Allocator, bufs: &[]&[]u8): Buffers ! AnyErr;`
