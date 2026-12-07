[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# duplexer2

> 版本：`0.1.4` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Like duplexer but using streams3/ChunkQueue (wraps separate writable and readable streams into one duplex stream).

## 安装与导入

```bash
cap add duplexer2
```

```cp
import { duplex2 } from "duplexer2";
```

## 核心导出 API

- `export fn duplex2(alloc: std.mem.Allocator, options: DuplexOptions?, writable: &mut StreamEndpoint, readable: &mut StreamEndpoint): DuplexWrapper;`
