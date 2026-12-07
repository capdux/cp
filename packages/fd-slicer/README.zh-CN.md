[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fd-slicer

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safely create multiple ReadStream or WriteStream objects from the same file descriptor. (npm fd-slicer 1:1 port in pure CP)

## 安装与导入

```bash
cap add fd-slicer
```

```cp
import { createFromFd } from "fd-slicer";
```

## 核心导出 API

- `export fn createFromFd(fd: FD, options: SlicerOptions): FdSlicer;`
- `export fn createFromBuffer(buffer: []u8, options: SlicerOptions): BufferSlicer;`
