[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# local-channel

> 版本：`0.1.7` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Non-thread-safe multi-producer, single-consumer (MPSC) FIFO channel with local waker support

## 安装与导入

```bash
cap add local-channel
```

```cp
import { Mpsc } from "local-channel";
```

## 核心导出 API

- `export fn Mpsc(comptime T: type): type;`
