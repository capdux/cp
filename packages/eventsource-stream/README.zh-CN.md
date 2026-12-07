[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# eventsource-stream

> 版本：`0.2.3` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A basic building block for building an Eventsource from a stream of bytes

## 安装与导入

```bash
cap add eventsource-stream
```

```cp
import { parseAsciiDigitsU64 } from "eventsource-stream";
```

## 核心导出 API

- `export fn parseAsciiDigitsU64(s: &[]u8): u64?;`
