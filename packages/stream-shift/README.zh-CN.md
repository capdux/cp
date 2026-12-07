[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# stream-shift

> 版本：`1.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns the next buffer/object in a stream's readable queue (npm stream-shift 1:1 port in pure CP)

## 安装与导入

```bash
cap add stream-shift
```

```cp
import { getStateLength } from "stream-shift";
```

## 核心导出 API

- `export fn getStateLength(state: &ReadableState): usize;`
- `export fn shift(stream: &mut ReadableStream): (&[]u8)?;`
