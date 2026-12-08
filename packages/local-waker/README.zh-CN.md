[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# local-waker

> 版本：`0.1.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Thread-local task wakeup synchronization primitive — pure CP port of crates.io/local-waker

## 安装与导入

```bash
cap add local-waker
```

```cp
import { noopWake } from "local-waker";
```

## 核心导出 API

- `export fn noopWake(_ctx: usize);`
