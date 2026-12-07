[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# batch

> 版本：`0.6.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple async/concurrent batch runner with configurable concurrency, progress tracking, and error collection

## 安装与导入

```bash
cap add batch
```

```cp
import { monotonicNs } from "batch";
```

## 核心导出 API

- `export fn monotonicNs(): i64;`
- `export fn ProgressEvent(comptime T: type): type;`
- `export fn BatchTask(comptime Ctx: type, comptime T: type): type;`
- `export fn BatchResult(comptime T: type): type;`
- `export fn Batch(comptime Ctx: type, comptime T: type): type;`
