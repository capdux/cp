[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ipconfig

> 版本：`0.3.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Network adapter IP/DNS/gateway/prefix inspection and computer DNS settings (CP port of crates.io/ipconfig)

## 安装与导入

```bash
cap add ipconfig
```

```cp
import { getAdapters } from "ipconfig";
```

## 核心导出 API

- `export fn getAdapters(allocator: std.mem.Allocator): ![]Adapter;`
- `export fn freeAdapters(allocator: std.mem.Allocator, adapters: []Adapter);`
