[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# duplexer

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Creates a duplex stream from separate writable and readable streams.

## 安装与导入

```bash
cap add duplexer
```

```cp
import { duplex } from "duplexer";
```

## 核心导出 API

- `export enum DuplexEventKind`
- `export fn duplex(alloc: std.mem.Allocator, writer: &mut StreamEndpoint, reader: &mut StreamEndpoint): DuplexStream;`
