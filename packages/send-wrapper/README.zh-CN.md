[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# send-wrapper

> 版本：`0.6.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Thread-ID checked SendWrapper(T) for moving non-Send types across threads safely — 1:1 port of crates.io/send_wrapper

## 安装与导入

```bash
cap add send-wrapper
```

```cp
import { currentThreadId } from "send-wrapper";
```

## 核心导出 API

- `export fn currentThreadId(): ThreadId;`
- `export fn invalidDeref(): noreturn;`
- `export fn invalidPoll(): noreturn;`
- `export fn invalidDrop(): noreturn;`
- `export fn invalidTaken(): noreturn;`
- `export fn needsDrop(comptime T: type): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`send_wrapper@0.6.0`)，许可证：MIT/Apache-2.0
